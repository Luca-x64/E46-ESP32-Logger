#pragma once
#include "ms42_monitor.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace Ms42Wifi {
constexpr uint64_t historyMs = 600000;
constexpr size_t frameSize = 38;
constexpr size_t samplePageSize = 32;
constexpr unsigned restartLimit = 3;
constexpr uint32_t stableAcquisitionMs = 60000;

constexpr uint32_t ecuRetryDelay(unsigned completed) {
    return completed == 0 ? 5000 : completed == 1 ? 15000 : 60000;
}

constexpr uint32_t restartDelay(unsigned completed) {
    return completed == 0 ? 15000 : completed == 1 ? 45000 : 120000;
}

struct Sample {
    uint64_t sequence = 0;
    uint64_t at = 0;
    uint32_t run = 0;
    uint8_t gear = 0;
    std::array<uint8_t, frameSize> raw{};
};

class History {
    // Include requests sent before the history window whose replies landed inside it.
    std::array<Sample, (historyMs + Ms42::timeoutMs) / Ms42::requestIntervalMs + 1> samples_{};
    uint64_t latest_ = 0;
public:
    Sample push(Sample sample) {
        sample.sequence = ++latest_;
        samples_[(latest_ - 1) % samples_.size()] = sample;
        return sample;
    }

    Sample latest() const {
        return latest_ ? samples_[(latest_ - 1) % samples_.size()] : Sample{};
    }

    size_t read(uint64_t after, uint64_t now, Sample* out, bool& more) const {
        uint64_t first = latest_ > samples_.size() ? latest_ - samples_.size() + 1 : 1;
        if (after < latest_) first = std::max(first, after + 1);
        else if (after) first = latest_ + 1;
        size_t count = 0;
        more = false;
        for (uint64_t i = first; i <= latest_; ++i) {
            const auto& sample = samples_[(i - 1) % samples_.size()];
            if (now - sample.at > historyMs) continue;
            if (count == samplePageSize) { more = true; break; }
            out[count++] = sample;
        }
        return count;
    }
};

// Owned by the same loop as Monitor. The sink never performs I/O in that loop.
class Capture {
    uint64_t started_ = 0;
    uint32_t run_ = 0;
    bool active_ = false;
public:
    template<class Sink>
    bool command(Ms42::Monitor& monitor, Ms42::Command request, uint32_t now,
                 uint64_t bootMs, Sink& sink) {
        if (!monitor.command(request, now)) return false;
        if (request != Ms42::Command::Stop) {
            started_ = bootMs;
            ++run_;
            active_ = true;
            sink.start();
        }
        return true;
    }

    template<class Sink>
    void publish(const Ms42::Monitor& monitor, uint64_t at, unsigned gear, Sink& sink) {
        Sample sample;
        sample.at = at;
        sample.run = run_;
        sample.gear = uint8_t(gear);
        std::memcpy(sample.raw.data(), monitor.exchange().frame(), sample.raw.size());
        sink.sample(sample, at >= started_ ? at - started_ : 0);
    }

    template<class Sink>
    void settle(const Ms42::Monitor& monitor, uint64_t now, Sink& sink) {
        if (active_ && !monitor.running() && !monitor.waiting()) {
            active_ = false;
            sink.finish(now - started_, !monitor.locked() && monitor.linkValid());
        }
    }
};
} // namespace Ms42Wifi
