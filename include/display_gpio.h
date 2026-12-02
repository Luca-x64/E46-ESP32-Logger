#pragma once
#include <Arduino.h>
#include "display_ui.h"

namespace DisplayGpio {
class Button {
    DisplayUi::ForwardButton debounce_;
    const int pin_;
public:
    explicit Button(int pin = DisplayConfig::buttonPin) : pin_(pin) {}

    void begin() {
        if (pin_ >= 0)
            pinMode(pin_, DisplayConfig::buttonActiveLow ? INPUT_PULLUP : INPUT_PULLDOWN);
    }

    bool pressed(uint32_t now) {
        return pin_ >= 0 &&
            debounce_.update(digitalRead(pin_) == (DisplayConfig::buttonActiveLow ? LOW : HIGH),
                             now, DisplayConfig::debounceMs);
    }
};

class Digit {
    char last_ = ' ';
public:
    void begin() {
        if constexpr (DisplayConfig::digitEnabled) {
            for (const int pin : DisplayConfig::segmentPins) {
                digitalWrite(pin, DisplayConfig::commonAnode ? HIGH : LOW);
                pinMode(pin, OUTPUT);
            }
            last_ = ' ';
        }
    }

    void show(char symbol) {
        if (!DisplayConfig::digitEnabled || last_ == symbol) return;
        for (const int pin : DisplayConfig::segmentPins)
            digitalWrite(pin, DisplayConfig::commonAnode ? HIGH : LOW);
        for (unsigned segment = 0; segment < std::size(DisplayConfig::segmentPins); ++segment)
            digitalWrite(DisplayConfig::segmentPins[segment],
                         DisplayUi::digitSegmentLevel(symbol, segment, DisplayConfig::commonAnode) ? HIGH : LOW);
        last_ = symbol;
    }

    void showGear(unsigned gear) { show(DisplayUi::gearSymbol(gear)); }
};
} // namespace DisplayGpio
