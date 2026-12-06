#pragma once
#ifdef CAR_ENABLE_MS42_WIFI
#include "ms42_wifi_capture.h"

namespace Ms42Wifi {
struct RecoveryStatus {
    const char* phase = "waiting_usb";
    uint32_t attempt = 0, waitMs = 0, fault = 0, restartWaitMs = 0;
};
using CommandHandler = bool (*)(Ms42::Monitor&, Ms42::Command, uint32_t);
void begin();
void processUpdate(const Ms42::Monitor& monitor, bool restartPending);
bool updating();
uint64_t bootMs();
void publish(const Ms42::Monitor& monitor, uint32_t now, unsigned gear);
void settle(const Ms42::Monitor& monitor);
bool command(Ms42::Monitor& monitor, Ms42::Command request, uint32_t now);
void processCommand(Ms42::Monitor& monitor, uint32_t now, CommandHandler handler);
bool takeOledTestRequest();
void updateOled(const char* state, uint8_t address, uint8_t wireError, const char* pattern = nullptr);
void update(const Ms42::Monitor& monitor, bool ready, uint32_t ftdiRx,
            uint32_t ftdiTx, uint32_t errors, uint32_t malformed, uint32_t dropped,
            RecoveryStatus recovery);
} // namespace Ms42Wifi
#endif

