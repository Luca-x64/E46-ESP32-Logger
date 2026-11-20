#pragma once
#include "ms42_wifi_capture.h"
#include <vector>

namespace Ms42Wifi {
constexpr uint32_t archiveLimit = 275 * 1024 * 1024 / 100;
constexpr uint32_t archiveBlock = 4096;
constexpr uint64_t partMs = 4 * 60 * 60 * uint64_t(1000);
constexpr uint64_t syncMs = 5000;
constexpr size_t tripPageSize = 12;

struct PartKey {
    uint64_t trip = 0;
    uint32_t part = 0;
};

struct TripRecord {
    uint64_t elapsed = 0;
    uint8_t gear = 0;
    std::array<uint8_t, frameSize> raw{};
};

struct TripInfo {
    uint64_t id = 0, duration = 0;
    uint32_t count = 0, parts = 0;
    bool complete = false;
};

class TripStorage {
public:
    virtual ~TripStorage() = default;
    virtual int open(PartKey key, bool create) = 0;
    virtual int read(int file, uint32_t offset, void* data, size_t size) = 0;
    virtual bool write(int file, const void* data, size_t size) = 0;
    virtual bool sync(int file) = 0;
    virtual bool close(int file) = 0;
    virtual bool remove(PartKey key) = 0;
};

namespace TripFormat {
using Header = std::array<uint8_t, 24>;
using Record = std::array<uint8_t, 52>;
enum Type : uint8_t { SampleRecord = 1, PartEnd, TripEnd, Interrupted };

inline void put(uint8_t* out, uint64_t value, size_t size) {
    for (size_t i = 0; i < size; ++i) { out[i] = uint8_t(value); value >>= 8; }
}
inline uint64_t get(const uint8_t* in, size_t size) {
    uint64_t value = 0;
    while (size) value = (value << 8) | in[--size];
    return value;
}
inline uint32_t crc(const uint8_t* bytes, size_t size) {
    uint32_t result = UINT32_MAX;
    while (size--) {
        result ^= *bytes++;
        for (int bit = 0; bit < 8; ++bit)
            result = (result >> 1) ^ (0xedb88320u & (0u - (result & 1u)));
    }
    return ~result;
}
inline Header header(PartKey key) {
    Header out{{'E','4','6','T',1}};
    put(out.data() + 8, key.trip, 8);
    put(out.data() + 16, key.part, 4);
    put(out.data() + 20, crc(out.data(), 20), 4);
    return out;
}
inline Record encode(Type type, const TripRecord& value) {
    Record out{};
    out[0] = type;
    out[1] = value.gear;
    put(out.data() + 2, value.elapsed, 8);
    std::copy(value.raw.begin(), value.raw.end(), out.begin() + 10);
    put(out.data() + 48, crc(out.data(), 48), 4);
    return out;
}
inline bool decode(const Record& bytes, TripRecord& out) {
    if (get(bytes.data() + 48, 4) != crc(bytes.data(), 48)) return false;
    out.elapsed = get(bytes.data() + 2, 8);
    out.gear = bytes[1];
    std::copy_n(bytes.begin() + 10, out.raw.size(), out.raw.begin());
    if (bytes[0] != SampleRecord) return bytes[0] >= PartEnd && bytes[0] <= Interrupted;
    Ms42::AnalogSnapshot decoded;
    return out.gear <= 5 && Ms42::decodeAnalog(out.raw.data(), out.raw.size(), decoded) == Ms42::AnalogResult::Ok;
}
} // namespace TripFormat

// All archive calls are serialized by the caller. Only one trip can be open.
class TripArchive {
    struct Part {
        PartKey key;
        uint64_t duration = 0;
        uint32_t bytes = 0, count = 0, allocated = 0;
        bool complete = false, protectedVersion = false;
    };

    TripStorage& storage_;
    const uint32_t limit_;
    std::vector<Part> parts_;
    uint64_t lastTrip_ = 0, active_ = 0, lastSync_ = 0;
    uint32_t used_ = 0;
    int file_ = -1;
    const char* error_ = nullptr;

    static uint32_t charge(uint32_t bytes) {
        return std::max(archiveBlock, (bytes + archiveBlock - 1) / archiveBlock * archiveBlock);
    }

    Part inspect(PartKey key, uint32_t size) {
        using namespace TripFormat;
        Part part{key};
        part.bytes = size;
        part.allocated = charge(size);
        int file = storage_.open(key, false);
        if (file < 0) { part.protectedVersion = true; return part; }
        Header found{};
        int count = storage_.read(file, 0, found.data(), found.size());
        if (count < 0 || (count >= 5 && found[0] == 'E' && found[1] == '4' &&
                          found[2] == '6' && found[3] == 'T' && found[4] != 1))
            part.protectedVersion = true;
        if (count == int(found.size()) && found == header(key)) {
            for (uint32_t offset = uint32_t(found.size()); offset + sizeof(Record) <= size; offset += sizeof(Record)) {
                Record bytes;
                TripRecord record;
                if (storage_.read(file, offset, bytes.data(), bytes.size()) != int(bytes.size()) ||
                    !decode(bytes, record) || record.elapsed < part.duration) break;
                part.duration = record.elapsed;
                if (bytes[0] == SampleRecord) {
                    ++part.count;
                } else {
                    part.complete = bytes[0] == TripEnd && offset + bytes.size() == size;
                    break;
                }
            }
        }
        storage_.close(file);
        return part;
    }

    bool fail(const char* reason) {
        error_ = reason;
        if (file_ >= 0) {
            storage_.close(file_);
            file_ = -1;
            // Retain the readable prefix and keep this trip marked interrupted.
            auto& part = parts_.back();
            const uint32_t charged = part.allocated;
            part = inspect(part.key, part.bytes);
            part.allocated = charged;
            part.complete = false;
        }
        return false;
    }

    bool reserve(uint32_t extra) {
        if (extra == 0) return true;
        while (uint64_t(used_) + extra > limit_) {
            auto first = parts_.end(), last = parts_.end();
            for (auto begin = parts_.begin(); begin != parts_.end();) {
                const auto id = begin->key.trip;
                auto end = std::find_if(begin, parts_.end(), [id](const Part& p) { return p.key.trip != id; });
                if (id != active_ && std::none_of(begin, end, [](const Part& p) { return p.protectedVersion; })) {
                    if (first == parts_.end() || (end - 1)->complete) {
                        first = begin;
                        last = end;
                    }
                    if ((end - 1)->complete) break;
                }
                begin = end;
            }
            if (first == parts_.end()) return fail("archive_full");
            // Remove highest part first, so interruption leaves a readable prefix.
            const auto count = last - first;
            for (auto i = count; i > 0; --i) {
                auto part = first + (i - 1);
                if (!storage_.remove(part->key)) return fail("rotation_failed");
                used_ -= part->allocated;
                parts_.erase(part);
            }
        }
        return true;
    }

    bool create(uint32_t number, uint64_t now) {
        if (!reserve(archiveBlock)) return false;
        const PartKey key{active_, number};
        file_ = storage_.open(key, true);
        if (file_ < 0) return fail("open_failed");
        parts_.push_back({key});
        parts_.back().allocated = archiveBlock;
        used_ += archiveBlock;
        auto bytes = TripFormat::header(key);
        if (!storage_.write(file_, bytes.data(), bytes.size())) return fail("write_failed");
        parts_.back().bytes = uint32_t(bytes.size());
        lastSync_ = now;
        return true;
    }

    bool add(TripFormat::Type type, const TripRecord& record) {
        auto& part = parts_.back();
        const uint32_t bytes = part.bytes + sizeof(TripFormat::Record);
        const uint32_t reserved = bytes + (type == TripFormat::SampleRecord ? sizeof(TripFormat::Record) : 0);
        // Even a full active trip has room for an end marker.
        const uint32_t previous = part.allocated;
        const uint32_t next = charge(reserved);
        if (next > previous && !reserve(next - previous)) return false;
        used_ = used_ - previous + next;
        auto& current = parts_.back(); // Rotation may move vector elements.
        current.allocated = next;
        current.bytes = bytes; // Include a possible torn write in recovery.
        auto encoded = TripFormat::encode(type, record);
        if (!storage_.write(file_, encoded.data(), encoded.size())) return fail("write_failed");
        current.duration = record.elapsed;
        if (type == TripFormat::SampleRecord) ++current.count;
        return true;
    }

    bool seal(TripFormat::Type type, uint64_t elapsed) {
        TripRecord footer;
        footer.elapsed = elapsed;
        if (!add(type, footer)) return false;
        if (!storage_.sync(file_)) return fail("sync_failed");
        const int file = file_;
        file_ = -1;
        if (!storage_.close(file)) return fail("close_failed");
        parts_.back().complete = type == TripFormat::TripEnd;
        return true;
    }
public:
    explicit TripArchive(TripStorage& storage, uint32_t limit = archiveLimit) : storage_(storage), limit_(limit) {}

    void recover(PartKey key, uint32_t size) {
        lastTrip_ = std::max(lastTrip_, key.trip);
        auto part = inspect(key, size);
        parts_.push_back(part);
        used_ += charge(size);
    }
    void sortRecovered() {
        std::sort(parts_.begin(), parts_.end(), [](const Part& a, const Part& b) {
            return a.key.trip == b.key.trip ? a.key.part < b.key.part : a.key.trip < b.key.trip;
        });
    }

    uint32_t used() const { return used_; }
    const char* error() const { return error_; }
    void start() {
        error_ = nullptr;
        active_ = ++lastTrip_;
    }
    bool append(const TripRecord& record, uint64_t now) {
        if (error_ || !active_) return false;
        if (file_ < 0 && !create(0, now)) return false;
        if (record.elapsed / partMs > parts_.back().duration / partMs) {
            uint32_t number = parts_.back().key.part + 1;
            const uint64_t boundary = record.elapsed / partMs * partMs;
            if (!seal(TripFormat::PartEnd, boundary) || !create(number, now)) return false;
        }
        return add(TripFormat::SampleRecord, record);
    }
    uint64_t untilSync(uint64_t now) const {
        if (file_ < 0) return syncMs;
        return syncMs - std::min(syncMs, now - lastSync_);
    }
    bool tick(uint64_t now) {
        if (file_ >= 0 && now - lastSync_ >= syncMs) {
            if (!storage_.sync(file_)) return fail("sync_failed");
            lastSync_ = now;
        }
        return !error_;
    }
    bool finish(uint64_t elapsed, bool complete) {
        if (file_ >= 0 && complete && elapsed / partMs > parts_.back().duration / partMs) {
            const uint32_t next = parts_.back().key.part + 1;
            if (seal(TripFormat::PartEnd, elapsed / partMs * partMs)) create(next, lastSync_);
        }
        if (file_ >= 0) seal(complete ? TripFormat::TripEnd : TripFormat::Interrupted, elapsed);
        active_ = 0;
        return !error_;
    }

    size_t list(uint64_t before, TripInfo* out, bool& more) const {
        size_t count = 0;
        more = false;
        for (size_t i = parts_.size(); i;) {
            const auto& last = parts_[--i];
            TripInfo trip{last.key.trip, last.duration, last.count, 1, last.complete};
            while (i && parts_[i - 1].key.trip == trip.id) {
                trip.count += parts_[--i].count;
                ++trip.parts;
            }
            if (trip.id == active_ || (before && trip.id >= before)) continue;
            if (count == tripPageSize) { more = true; break; }
            out[count++] = trip;
        }
        return count;
    }

    enum class ReadResult { Ok, Missing, IoError };
    ReadResult read(uint64_t trip, uint32_t offset, TripRecord* out, size_t& count, uint32_t& total) {
        total = 0;
        count = 0;
        bool exists = false;
        for (const auto& part : parts_) {
            if (part.key.trip != trip || trip == active_) continue;
            exists = true;
            total += part.count;
            if (offset >= part.count) { offset -= part.count; continue; }
            if (count == samplePageSize) continue;
            int file = storage_.open(part.key, false);
            if (file < 0) return ReadResult::IoError;
            bool ok = true;
            for (uint32_t i = offset; i < part.count && count < samplePageSize; ++i) {
                TripFormat::Record bytes;
                const auto position = uint32_t(sizeof(TripFormat::Header) + sizeof(bytes) * i);
                if (storage_.read(file, position, bytes.data(), bytes.size()) != int(bytes.size()) ||
                    bytes[0] != TripFormat::SampleRecord || !TripFormat::decode(bytes, out[count])) {
                    ok = false;
                    break;
                }
                ++count;
            }
            if (!storage_.close(file) || !ok) return ReadResult::IoError;
            offset = 0;
        }
        return exists ? ReadResult::Ok : ReadResult::Missing;
    }
};
} // namespace Ms42Wifi
