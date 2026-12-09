#pragma once
#include <Arduino.h>
#include <iterator>
#include "display_config_generated.h"

namespace DisplayGpio {
class Digit {
    // Bit order a,b,c,d,e,f,g. Index zero is the dash for unavailable gear.
    static constexpr uint8_t masks[] = {0x40, 0x06, 0x5b, 0x4f, 0x66, 0x6d};
    uint8_t last_ = 0;
public:
    void begin() {
        if constexpr (DisplayConfig::digitEnabled) {
            for (const int pin : DisplayConfig::segmentPins) {
                digitalWrite(pin, DisplayConfig::commonAnode ? HIGH : LOW);
                pinMode(pin, OUTPUT);
            }
            last_ = 0;
        }
    }

    void showGear(unsigned gear) {
        if constexpr (!DisplayConfig::digitEnabled) return;
        const auto mask = masks[gear < std::size(masks) ? gear : 0];
        if (last_ == mask) return;
        for (const int pin : DisplayConfig::segmentPins)
            digitalWrite(pin, DisplayConfig::commonAnode ? HIGH : LOW);
        for (unsigned segment = 0; segment < std::size(DisplayConfig::segmentPins); ++segment) {
            if (mask & (1u << segment))
                digitalWrite(DisplayConfig::segmentPins[segment], DisplayConfig::commonAnode ? LOW : HIGH);
        }
        last_ = mask;
    }
};
} // namespace DisplayGpio
