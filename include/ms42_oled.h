#pragma once
#include <Wire.h>
#include "ssd1309.h"

class Ms42Oled final : public DisplayUi::Renderer {
    Ssd1309::Panel panel_{DisplayConfig::oledAddress};
    OledLayout::Frame frame_{};
    const bool simulated_;
    bool seenData_ = false;
    bool busReady_ = false;
    uint8_t wireError_ = 0;

    bool send(uint8_t address, uint8_t control, const uint8_t* data, std::size_t size) {
        if (!busReady_) {
            busReady_ = Wire.begin(DisplayConfig::oledSda, DisplayConfig::oledScl, 100000);
            if (!busReady_) return false;
            Wire.setTimeOut(10);
        }
        Wire.beginTransmission(address);
        if (size) {
            Wire.write(control);
            Wire.write(data, size);
        }
        wireError_ = Wire.endTransmission();
        return wireError_ == 0;
    }
public:
    explicit Ms42Oled(bool simulated = false) : simulated_(simulated) {}

    const char* status() const {
        switch (panel_.state()) {
        case Ssd1309::State::NoResponse: return busReady_ ? "no_response" : "bus_init_failed";
        case Ssd1309::State::Initializing: return "initializing";
        case Ssd1309::State::TransferFailed: return "transfer_failed";
        case Ssd1309::State::Ready: return "ready";
        case Ssd1309::State::Testing: return "testing";
        default: return "probing";
        }
    }

    uint8_t address() const { return panel_.address(); }
    uint8_t wireError() const { return wireError_; }

    void startTest(uint32_t now) {
        panel_.startTest(now,
            [this](auto addr, auto control, auto data, auto size) { return send(addr, control, data, size); });
    }

    void present(const DisplayUi::PageView& view) override {
        seenData_ |= view.fresh;
        frame_ = OledLayout::rasterize(OledLayout::compose(view, seenData_, simulated_));
    }

    void poll(uint32_t now) {
        const auto result = panel_.poll(now, frame_,
            [this](auto addr, auto control, auto data, auto size) { return send(addr, control, data, size); });
        if (result == Ssd1309::Event::Ready)
            Serial.printf("OLED_READY driver=SSD1309 address=0x%02X scl=%d sda=%d\n",
                          unsigned(panel_.address()), DisplayConfig::oledScl, DisplayConfig::oledSda);
        else if (result == Ssd1309::Event::Unavailable) {
            if constexpr (DisplayConfig::oledAddress)
                Serial.printf("OLED_UNAVAILABLE address=0x%02X retry_ms=3000\n", DisplayConfig::oledAddress);
            else
                Serial.println("OLED_UNAVAILABLE addresses=0x3C,0x3D retry_ms=3000");
        }
    }
};
