#ifdef E46_OLED_BENCH
#include <Arduino.h>
#include <Wire.h>
#include "display_config_generated.h"
#include "ms42_wifi.h"

namespace {
static_assert(DisplayConfig::oledEnabled, "Enable the OLED and configure its GPIOs for the bench test");
constexpr unsigned width = 128, pages = 8, chunkSize = 16;
constexpr uint32_t patternMs = 4000, retryMs = 3000;
constexpr const char* patterns[] = {"all_pixels", "stripes", "checkerboard"};
constexpr uint8_t setupCommands[] = {
    0xfd, 0x12, // Command unlock
    0xae, 0xd5, 0x70, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
    0x20, 0x00, // Horizontal addressing
    0xa1, 0xc8, 0xda, 0x12, 0x81, 0x6f,
    0xd9, 0x22, 0xdb, 0x34, // SSD1309 reset values for pre-charge and VCOMH
    0x2e, 0xa4, 0xa6, 0xaf
};
constexpr uint8_t wholeFrame[] = {0xa4, 0x21, 0, width - 1, 0x22, 0, pages - 1};
constexpr uint8_t allPixels[] = {0xa5};

Ms42::Monitor idle;
uint32_t nextChange = 0;
uint8_t address = 0, wireError = 0;
unsigned pattern = 0;
bool busReady = false, panelReady = false;

bool transmit(uint8_t target, uint8_t control, const uint8_t* bytes, unsigned count) {
    Wire.beginTransmission(target);
    if (count) {
        Wire.write(control);
        Wire.write(bytes, count);
    }
    wireError = Wire.endTransmission();
    return wireError == 0;
}

template<unsigned N>
bool commands(const uint8_t (&bytes)[N]) {
    // Separate control byte and STOP for each command byte, including parameters.
    for (const auto& byte : bytes)
        if (!transmit(address, 0x00, &byte, 1)) return false;
    return true;
}

bool initialize() {
    if (!busReady) {
        busReady = Wire.begin(DisplayConfig::oledSda, DisplayConfig::oledScl, 50000);
        if (!busReady) return false;
        Wire.setTimeOut(10);
    }

    for (const uint8_t candidate : {uint8_t(0x3c), uint8_t(0x3d)}) {
        if (DisplayConfig::oledAddress && DisplayConfig::oledAddress != candidate) continue;
        if (transmit(candidate, 0, nullptr, 0)) { address = candidate; break; }
    }
    return address && commands(setupCommands);
}

bool drawPattern() {
    if (!pattern) return commands(allPixels);
    if (!commands(wholeFrame)) return false;
    for (unsigned page = 0; page < pages; ++page) {
        for (unsigned column = 0; column < width; column += chunkSize) {
            const bool lit = ((column / chunkSize) + (pattern == 2 ? page : 0)) % 2 == 0;
            uint8_t block[chunkSize];
            std::fill_n(block, chunkSize, lit ? 0xff : 0x00);
            if (!transmit(address, 0x40, block, sizeof(block))) return false;
        }
    }
    return true;
}

void advance(uint32_t now) {
    const bool ready = panelReady || initialize();
    if (ready && drawPattern()) {
        panelReady = true;
        Ms42Wifi::updateOled("ready", address, 0, patterns[pattern]);
        Serial.printf("OLED_BENCH pattern=%s address=0x%02X\n", patterns[pattern], unsigned(address));
        pattern = (pattern + 1) % std::size(patterns);
        nextChange = now + patternMs;
        return;
    }

    Ms42Wifi::updateOled(!busReady ? "bus_init_failed" : address ? "transfer_failed" : "no_response",
                         address, wireError);
    Serial.printf("OLED_BENCH error wire=%u address=0x%02X\n", unsigned(wireError), unsigned(address));
    panelReady = false;
    address = 0;
    pattern = 0;
    nextChange = now + retryMs;
}

bool rejectAcquisition(Ms42::Monitor&, Ms42::Command, uint32_t) { return false; }
}

void setup() {
    Serial.begin(115200);
    Serial.printf("OLED_BENCH boot config=%s scl=%d sda=%d\n",
                  DisplayConfig::id, DisplayConfig::oledScl, DisplayConfig::oledSda);
    Ms42Wifi::begin();
    nextChange = millis() + 600;
}

void loop() {
    const auto now = millis();
    Ms42Wifi::processUpdate(idle, false);
    Ms42Wifi::processCommand(idle, now, rejectAcquisition);
    if (!Ms42Wifi::updating()) {
        if (Ms42Wifi::takeOledTestRequest()) { pattern = 0; nextChange = now; }
        if (int32_t(now - nextChange) >= 0) advance(now);
    }
    delay(1);
}
#endif
