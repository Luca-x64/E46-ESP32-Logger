#include "ms42_trip_archive.h"
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>

using namespace Ms42Wifi;
static_assert(ecuRetryDelay(0) == 5000 && ecuRetryDelay(1) == 15000 &&
              ecuRetryDelay(2) == 60000 && ecuRetryDelay(200) == 60000);
static_assert(restartLimit == 3 && restartDelay(0) == 15000 &&
              restartDelay(1) == 45000 && restartDelay(2) == 120000);
int checks = 0;
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); std::exit(1); } ++checks; } while (0)

TripRecord sample(uint64_t elapsed = 0) {
    const std::string hex = "1226A002F10000000032628E6D5BB1027F08C65A3B8A78868C5990BEFEFE333310FF0507008E";
    TripRecord record;
    record.elapsed = elapsed;
    record.gear = 3;
    for (size_t i = 0; i < record.raw.size(); ++i)
        record.raw[i] = uint8_t(std::strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16));
    return record;
}

class MemoryStorage : public TripStorage {
    using Key = std::pair<uint64_t, uint32_t>;
    std::map<int, Key> handles;
    int next = 0;
public:
    std::map<Key, std::vector<uint8_t>> files;
    std::vector<Key> removed;
    bool shortWrite = false, badSync = false;
    unsigned syncs = 0;

    int open(PartKey key, bool create) override {
        Key path{key.trip, key.part};
        if (create) {
            if (!files.emplace(path, std::vector<uint8_t>{}).second) return -1;
        } else if (!files.count(path)) return -1;
        handles[++next] = path;
        return next;
    }
    int read(int file, uint32_t offset, void* data, size_t size) override {
        const auto& bytes = files.at(handles.at(file));
        if (offset >= bytes.size()) return 0;
        size = std::min(size, bytes.size() - offset);
        std::memcpy(data, bytes.data() + offset, size);
        return int(size);
    }
    bool write(int file, const void* data, size_t size) override {
        auto& bytes = files.at(handles.at(file));
        const auto* start = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), start, start + (shortWrite ? size / 2 : size));
        return !shortWrite;
    }
    bool sync(int) override { ++syncs; return !badSync; }
    bool close(int file) override { return handles.erase(file) == 1; }
    bool remove(PartKey key) override {
        removed.emplace_back(key.trip, key.part);
        return files.erase(removed.back()) == 1;
    }
    void recover(TripArchive& archive) {
        for (auto it = files.rbegin(); it != files.rend(); ++it)
            archive.recover({it->first.first, it->first.second}, uint32_t(it->second.size()));
        archive.sortRecovered();
    }
};

struct Host {
    struct { uint32_t lineErrors = 0, malformed = 0; } stats;
    uint32_t dropped = 0, txBytes = 0, writes = 0;
    bool attached = true;
    std::deque<uint8_t> bytes;
    bool ready() const { return attached; }
    int read() {
        if (bytes.empty()) return -1;
        auto value = bytes.front();
        bytes.pop_front();
        return value;
    }
    size_t write(const uint8_t*, size_t length) { ++writes; return length; }
};

struct Sink {
    History history;
    unsigned starts = 0, samples = 0, finishes = 0;
    bool complete = false;
    uint64_t duration = 0;
    void start() { ++starts; }
    void sample(Sample value, uint64_t elapsed) {
        CHECK(elapsed == 20);
        ++samples;
        history.push(value);
    }
    void finish(uint64_t elapsed, bool clean) {
        ++finishes;
        complete = clean;
        duration = elapsed;
    }
};

void captureTest() {
    Ms42::Monitor monitor;
    using Ms42::Command;
    Capture capture;
    Host host;
    Sink sink;
    monitor.poll(host, 0, 1);
    monitor.schedule(host, 300);
    CHECK(host.writes == 0 && !capture.active());
    CHECK(capture.command(monitor, Command::Live, 300, 300, sink));
    monitor.schedule(host, 300);
    CHECK(monitor.waiting() && host.writes == 1);
    CHECK(capture.command(monitor, Command::Stop, 301, 301, sink));
    capture.settle(monitor, 301, sink);
    CHECK(sink.starts == 1 && sink.finishes == 0 && capture.active());
    for (auto b : sample().raw) host.bytes.push_back(b);
    host.txBytes += sizeof(Ms42::request);
    monitor.poll(host, 320, 1);
    monitor.poll(host, 420, 1);
    CHECK(monitor.samples() == 1);
    capture.publish(monitor, 320, 3, sink);
    capture.settle(monitor, 420, sink);
    CHECK(sink.samples == 1 && sink.finishes == 1 && sink.complete && sink.duration == 120);
    CHECK(sink.history.latest().gear == 3 && sink.history.latest().raw == sample().raw);
    monitor.schedule(host, 1300);
    CHECK(host.writes == 1 && !capture.active());
    CHECK(capture.command(monitor, Command::Live, 1300, 1300, sink));
    monitor.schedule(host, 1300);
    host.attached = false;
    monitor.poll(host, 1301, 2);
    capture.settle(monitor, 1301, sink);
    CHECK(sink.finishes == 2 && !sink.complete);
    host.attached = true;
    monitor.poll(host, 1400, 3);
    monitor.schedule(host, 10000);
    CHECK(host.writes == 2 && !monitor.running() && !capture.active());
}

void historyTest() {
    History history;
    std::array<Sample, samplePageSize> page;
    bool more;
    for (uint64_t i = 1; i <= 800; ++i) history.push({0, i * 1000});
    CHECK(history.read(0, 800000, page.data(), more) == samplePageSize && more);
    CHECK(page.front().sequence == 200 && page.back().sequence == 231);
    const uint64_t slow = page.back().sequence;
    CHECK(history.read(799, 800000, page.data(), more) == 1 && !more && page.front().sequence == 800);
    for (uint64_t i = 801; i <= 850; ++i) history.push({0, i * 1000});
    CHECK(history.read(slow, 850000, page.data(), more) == samplePageSize && page.front().sequence == 250);
    CHECK(history.read(800, 850000, page.data(), more) == samplePageSize && page.front().sequence == 801);
    CHECK(history.read(0, 1450001, page.data(), more) == 0 && !more);
}

void recoveryTest() {
    MemoryStorage flash;
    TripArchive live(flash);
    live.start();
    CHECK(live.append(sample(1000), 1000));
    CHECK(live.tick(5999) && flash.syncs == 0);
    CHECK(live.tick(6000) && flash.syncs == 1);
    CHECK(live.append(sample(6001), 6001));
    flash.shortWrite = true;
    CHECK(!live.append(sample(7000), 7000));
    CHECK(std::string(live.error()) == "write_failed");
    CHECK(!live.finish(7100, true));
    flash.shortWrite = false;
    TripArchive recovered(flash);
    flash.recover(recovered);
    std::array<TripInfo, tripPageSize> trips;
    std::array<TripRecord, samplePageSize> records;
    bool more;
    size_t count;
    uint32_t total;
    CHECK(recovered.list(0, trips.data(), more) == 1 && !more);
    CHECK(!trips[0].complete && trips[0].count == 2 && trips[0].duration == 6001);
    CHECK(recovered.read(1, 0, records.data(), count, total) == TripArchive::ReadResult::Ok);
    CHECK(count == 2 && total == 2 && records[1].gear == 3 && records[1].raw == sample().raw);

    recovered.start();
    CHECK(recovered.append(sample(900), 9000));
    flash.badSync = true;
    CHECK(!recovered.tick(14000));
    CHECK(std::string(recovered.error()) == "sync_failed");
    CHECK(!recovered.finish(5100, true));
    CHECK(recovered.list(0, trips.data(), more) == 2 && !trips[0].complete);

    // Lose the final open part without invoking Finish.
    flash.badSync = false;
    recovered.start();
    CHECK(recovered.append(sample(300), 15000));
    CHECK(recovered.tick(20000));
    TripArchive rebooted(flash);
    flash.recover(rebooted);
    CHECK(rebooted.list(0, trips.data(), more) == 3 && !trips[0].complete && trips[0].duration == 300);
}

void rotationTest() {
    MemoryStorage flash;
    TripArchive archive(flash, 3 * archiveBlock);
    archive.start();
    CHECK(archive.append(sample(partMs - 1), 100));
    CHECK(archive.append(sample(partMs), 110));
    CHECK(archive.finish(partMs + 20, true));
    archive.start();
    CHECK(archive.append(sample(), 120));
    CHECK(archive.finish(1000, true));

    std::array<TripInfo, tripPageSize> trips;
    std::array<TripRecord, samplePageSize> records;
    bool more;
    size_t count;
    uint32_t total;
    CHECK(archive.list(0, trips.data(), more) == 2 && trips[1].parts == 2 && trips[1].complete);
    CHECK(archive.read(1, 0, records.data(), count, total) == TripArchive::ReadResult::Ok);
    CHECK(count == 2 && total == 2 && records[0].elapsed == partMs - 1 && records[1].elapsed == partMs);
    CHECK(archive.read(1, 1, records.data(), count, total) == TripArchive::ReadResult::Ok);
    CHECK(count == 1 && total == 2 && records[0].elapsed == partMs);
    CHECK(archive.used() == 3 * archiveBlock);
    archive.start();
    CHECK(archive.append(sample(), 130));
    CHECK(archive.finish(1200, true));
    CHECK(flash.removed.size() == 2 && flash.removed[0].first == 1 && flash.removed[0].second == 1 &&
          flash.removed[1].first == 1 && flash.removed[1].second == 0);
    CHECK(archive.list(0, trips.data(), more) == 2 && trips[0].id == 3 && trips[1].id == 2);
    CHECK(archive.list(3, trips.data(), more) == 1 && trips[0].id == 2);
    CHECK(archive.read(1, 0, records.data(), count, total) == TripArchive::ReadResult::Missing);

    MemoryStorage tight;
    TripArchive small(tight, archiveBlock);
    small.start();
    unsigned i = 0;
    while (i < 100 && small.append(sample(i * 1000), i * 1000)) ++i;
    CHECK(i == (archiveBlock - sizeof(TripFormat::Header)) / sizeof(TripFormat::Record) - 1);
    CHECK(std::string(small.error()) == "archive_full" && small.used() == archiveBlock);
    CHECK(!small.finish(i * 1000, true) && tight.removed.empty());
    CHECK(small.list(0, trips.data(), more) == 1 && !trips[0].complete && trips[0].count == i);
    small.start();
    CHECK(small.append(sample(), 200000) && tight.removed.size() == 1);
    CHECK(small.finish(1000, true));

    MemoryStorage failures;
    TripArchive mixed(failures, 2 * archiveBlock);
    mixed.start();
    CHECK(mixed.append(sample(), 0) && mixed.finish(800, false));
    mixed.start();
    CHECK(mixed.append(sample(), 1000) && mixed.finish(800, true));
    mixed.start();
    CHECK(mixed.append(sample(), 2000) && mixed.finish(800, true));
    CHECK(failures.removed.size() == 1 && failures.removed.front().first == 2);
    CHECK(mixed.list(0, trips.data(), more) == 2 && trips[1].id == 1 && !trips[1].complete);
}

int main() {
    captureTest();
    historyTest();
    recoveryTest();
    rotationTest();
    std::printf("%d Wi-Fi capture/archive checks passed\n", checks);
}
