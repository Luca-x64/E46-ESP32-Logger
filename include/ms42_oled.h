#pragma once
#include <Wire.h>
#include "ssd1309.h"

class Ms42Oled final : public DisplayUi::Renderer {
    Ssd1309::Panel panel_{DisplayConfig::oledAddress};
    OledLayout::Frame frame_{};
    const bool simulated_;
    bool seenData_ = false;
    bool busReady_ = false;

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
        return Wire.endTransmission() == 0;
    }
public:
    explicit Ms42Oled(bool simulated = false) : simulated_(simulated) {}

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
