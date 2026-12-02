#include <Arduino.h>
#include "display_gpio.h"
#include "ms42_oled.h"

namespace {
constexpr uint32_t pageMs = 4000;
constexpr uint32_t sampleMs = 1000;
DisplayUi::Model display;
DisplayGpio::Button button;
DisplayGpio::Digit digit;
Ms42Oled oled(/*simulated=*/true);
OledLayout::PageCycle pages(pageMs);
uint32_t lastSampleAt = 0, sampleId = 0;

void sample(uint32_t now) {
    const unsigned phase = sampleId % 24;
    const unsigned variation = phase <= 12 ? phase : 24 - phase;
    Ms42::AnalogSnapshot data{};
    // Change simulated gear two samples before the next page, so the real estimator
    // can confirm it before the OLED and digit receive the same view.
    const unsigned gearIndex = ((sampleId + 2) / 4) % 6;
    static constexpr unsigned speeds[] = {12, 25, 42, 55, 68};
    const double speedPerRpm = 60 * DisplayConfig::circumferenceMm / (DisplayConfig::finalDrive * 1e6);
    data.rpm = 900;
    if (gearIndex < std::size(speeds)) {
        data.speedKph = uint8_t(speeds[gearIndex] + variation / 3);
        data.rpm = uint16_t(data.speedKph * DisplayConfig::ratios[gearIndex] / speedPerRpm);
    }
    data.oilCandidateC = 87.5f + variation * 0.8f;
    data.coolantC = 91.0f + variation * 0.25f;
    data.radiatorCandidateC = 73.0f + variation * 0.5f;
    data.intakeC = 24.0f + variation * 0.25f;
    data.batteryV = 13.75f + variation * 0.02f;
    data.mafKgH = 42.0f + variation * 1.5f;
    data.stftPercent[0] = -2.5f + variation * 0.25f;
    data.stftPercent[1] = 1.25f - variation * 0.15f;
    display.update(data, true, ++sampleId, now, 1);
    lastSampleAt = now;
}

void present() {
    const auto view = display.view();
    if constexpr (DisplayConfig::oledEnabled) oled.present(view);
    digit.showGear(view.gear);
    Serial.printf("OLED_DEMO page=%s index=%u count=%u gear=%u\n",
                  view.page->id, unsigned(view.index + 1), unsigned(view.count), view.gear);
}
} // namespace

void setup() {
    Serial.begin(115200);
    button.begin();
    digit.begin();
    if constexpr (!DisplayConfig::oledEnabled && !DisplayConfig::digitEnabled && DisplayConfig::buttonPin < 0)
        Serial.println("DISPLAY_DEMO no GPIO assigned; configure config/display.json");
    Serial.printf("OLED_DEMO boot synthetic=1 period_ms=%lu\n", (unsigned long)pageMs);
    const uint32_t now = millis();
    sample(now);
    pages.advance(now, true);
    present();
}

void loop() {
    const uint32_t now = millis();
    if (uint32_t(now - lastSampleAt) >= sampleMs) sample(now);
    const bool manual = button.pressed(now);
    if (manual || pages.advance(now, true)) {
        if (manual) pages.reset(now);
        display.next();
        Serial.printf("DISPLAY_DEMO navigation=%s\n", manual ? "button" : "timer");
        present();
    }
    if constexpr (DisplayConfig::oledEnabled) oled.poll(now);
    delay(1);
}
