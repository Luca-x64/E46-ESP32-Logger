#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
#include "display_config_generated.h"

#if __has_include("local_config.h")
#include "local_config.h"
#endif

namespace Board {
#ifdef CAR_BUTTON
constexpr int buttonPin = CAR_BUTTON;
#else
constexpr int buttonPin = DisplayConfig::buttonPin;
#endif

struct Pin {
    int number;
    bool output;
    bool displayJtagPin = false;
};

inline bool validPins(const Pin* pins, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const auto& pin = pins[i];
        const int n = pin.number;
        if (n < 0 || !GPIO_IS_VALID_GPIO(n) || (pin.output && !GPIO_IS_VALID_OUTPUT_GPIO(n))) return false;
        // USB, strapping, flash/PSRAM, console and onboard RGB LED.
        if (n == 19 || n == 20 || n == 0 || (n == 3 && !pin.displayJtagPin) ||
            n == 43 || n == 44 || n == 45 || n == 46 || n == 48 || (n >= 26 && n <= 37)) return false;
        for (size_t j = 0; j < i; ++j) {
            if (pins[j].number == n) return false;
        }
    }
    return true;
}

inline void beginConsole() {
    Serial.begin(115200);
    Serial.printf("BOOT build=%s %s sdk=%s flash=%lu psram=%s total=%lu free=%lu\n",
        __DATE__, __TIME__, ESP.getSdkVersion(), (unsigned long)ESP.getFlashChipSize(),
        psramFound() ? "present" : "absent", (unsigned long)ESP.getPsramSize(),
        (unsigned long)ESP.getFreePsram());
}

class Button {
    bool raw_ = false, stable_ = false, armed_ = false;
    uint32_t changed_ = 0;
public:
    void begin() {
        if constexpr (buttonPin >= 0)
            pinMode(buttonPin, DisplayConfig::buttonActiveLow ? INPUT_PULLUP : INPUT_PULLDOWN);
    }

    bool pressed(uint32_t now) {
        if constexpr (buttonPin < 0) return false;
        const bool pressed = digitalRead(buttonPin) == (DisplayConfig::buttonActiveLow ? LOW : HIGH);
        if (pressed != raw_) {
            raw_ = pressed;
            changed_ = now;
        }
        if (now - changed_ < DisplayConfig::debounceMs) return false;
        if (!raw_) armed_ = true; // Require a release if the button was held at boot.
        if (raw_ == stable_) return false;
        stable_ = raw_;
        if (!stable_ || !armed_) return false;
        armed_ = false;
        return true;
    }
};
} // namespace Board
