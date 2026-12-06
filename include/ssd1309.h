#pragma once
#include "oled_layout.h"

namespace Ssd1309 {
enum class Event { None, Ready, Unavailable };
enum class State { Probing, NoResponse, Initializing, TransferFailed, Ready, Testing };

class Panel {
    static constexpr uint8_t command = 0x00, pixels = 0x40;
    static constexpr uint32_t probeIntervalMs = 3000;
    static constexpr uint32_t testDurationMs = 1500;
    static constexpr unsigned chunkSize = 32;
    static constexpr unsigned chunks = OledLayout::width * OledLayout::rows / chunkSize;
    static_assert(chunks == 32 && OledLayout::width % chunkSize == 0);
    OledLayout::Frame sent_{};
    uint32_t known_ = 0, lastProbe_ = 0, testStarted_ = 0;
    unsigned cursor_ = 0;
    const uint8_t preferredAddress_;
    uint8_t address_ = 0;
    State state_ = State::Probing;
    bool lit_ = false;
    bool attempted_ = false;
    bool reportedMissing_ = false;

    Event failed(uint32_t now, State state) {
        state_ = state;
        address_ = 0;
        lastProbe_ = now;
        if (reportedMissing_) return Event::None;
        reportedMissing_ = true;
        return Event::Unavailable;
    }
public:
    explicit Panel(uint8_t preferredAddress = 0) : preferredAddress_(preferredAddress) {}

    uint8_t address() const { return address_; }
    State state() const { return state_; }

    template<class Send>
    bool startTest(uint32_t now, Send send) {
        if (state_ != State::Ready) return false;
        // A5 bypasses display RAM and switches on every pixel.
        const uint8_t test[] = {0xa5, 0xaf};
        if (!send(address_, command, test, sizeof(test))) {
            failed(now, State::TransferFailed);
            return false;
        }
        testStarted_ = now;
        state_ = State::Testing;
        return true;
    }

    // send(address, control, bytes, size) emits one transaction. Empty payload probes the address.
    template<class Send>
    Event poll(uint32_t now, const OledLayout::Frame& frame, Send send) {
        if (!address_) {
            if ((!attempted_ && now < 100) || (attempted_ && uint32_t(now - lastProbe_) < probeIntervalMs))
                return Event::None;
            attempted_ = true;
            for (const uint8_t candidate : {uint8_t(0x3c), uint8_t(0x3d)}) {
                if (preferredAddress_ && preferredAddress_ != candidate) continue;
                if (send(candidate, command, nullptr, 0)) { address_ = candidate; break; }
            }
            // Solomon Systech SSD1309 command table, 1/64 duty, page addressing, normal image.
            static constexpr uint8_t setup[] = {
                0xfd, 0x12, 0xae, 0xd5, 0xa0, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
                0x20, 0x02, 0xa1, 0xc8, 0xda, 0x12, 0x81, 0x6f,
                0xd9, 0xd3, 0xdb, 0x20, 0x2e, 0xa4, 0xa6
            };
            if (!address_) return failed(now, State::NoResponse);
            if (!send(address_, command, setup, sizeof(setup))) return failed(now, State::TransferFailed);
            state_ = State::Initializing;
            known_ = 0;
            cursor_ = 0;
            lit_ = false;
            return Event::None;
        }

        if (state_ == State::Testing) {
            if (uint32_t(now - testStarted_) < testDurationMs) return Event::None;
            const uint8_t restore = 0xa4;
            if (!send(address_, command, &restore, 1)) return failed(now, State::TransferFailed);
            state_ = State::Ready;
            lastProbe_ = now;
            return Event::None;
        }

        for (unsigned i = 0; i < chunks; ++i) {
            const unsigned chunk = (cursor_ + i) % chunks;
            const unsigned offset = chunk * chunkSize;
            const auto mask = uint32_t{1} << chunk;
            const auto* data = frame.data() + offset;
            if ((known_ & mask) && !std::memcmp(sent_.data() + offset, data, chunkSize)) continue;
            const unsigned x = offset % OledLayout::width;
            const uint8_t position[] = {
                uint8_t(0xb0 | (offset / OledLayout::width)), uint8_t(x & 0x0f), uint8_t(0x10 | (x >> 4))
            };
            if (!send(address_, command, position, sizeof(position)) || !send(address_, pixels, data, chunkSize))
                return failed(now, State::TransferFailed);
            std::copy_n(data, chunkSize, sent_.data() + offset);
            known_ |= mask;
            cursor_ = (chunk + 1) % chunks;
            return Event::None;
        }
        if (lit_) {
            if (uint32_t(now - lastProbe_) >= probeIntervalMs) {
                lastProbe_ = now;
                if (!send(address_, command, nullptr, 0)) return failed(now, State::NoResponse);
            }
            return Event::None;
        }
        const uint8_t on = 0xaf;
        if (!send(address_, command, &on, 1)) return failed(now, State::TransferFailed);
        state_ = State::Ready;
        lit_ = true;
        lastProbe_ = now;
        reportedMissing_ = false;
        return Event::Ready;
    }
};
} // namespace Ssd1309
