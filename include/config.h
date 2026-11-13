#pragma once
#include <cstdint>
#include "display_config_generated.h"
// Copy local_config.example.h to local_config.h for your wiring/profile.
#if __has_include("local_config.h")
#include "local_config.h"
#endif
#ifndef CAR_CAN_RX
#define CAR_CAN_RX -1
#endif
#ifndef CAR_CAN_TX
#define CAR_CAN_TX -1
#endif
#ifndef CAR_K_RX
#define CAR_K_RX -1
#endif
#ifndef CAR_K_TX
#define CAR_K_TX -1
#endif
#ifndef CAR_IBUS_RX
#define CAR_IBUS_RX -1
#endif
#ifndef CAR_BUTTON
#define CAR_BUTTON DisplayConfig::buttonPin
#endif
#ifndef CAR_ENABLE_CAN
#define CAR_ENABLE_CAN false
#endif
#ifndef CAR_ENABLE_KLINE
#define CAR_ENABLE_KLINE false
#endif
#ifndef CAR_ENABLE_IBUS
#define CAR_ENABLE_IBUS false
#endif
#ifndef CAR_ENABLE_USB_MS42
#define CAR_ENABLE_USB_MS42 0
#endif
#if CAR_ENABLE_USB_MS42 != 0 && CAR_ENABLE_USB_MS42 != 1
#error "CAR_ENABLE_USB_MS42 must be 0 or 1"
#endif
namespace cfg {
// PC console: UART0 through the board's QinHeng USB-UART bridge (/dev/ttyACM0).
// Native USB CDC is deliberately disabled in platformio.ini so it cannot steal Serial.
constexpr int canRx=CAR_CAN_RX, canTx=CAR_CAN_TX;
constexpr int kRx=CAR_K_RX, kTx=CAR_K_TX, ibusRx=CAR_IBUS_RX, button=CAR_BUTTON;
constexpr bool enableCan=CAR_ENABLE_CAN, enableK=CAR_ENABLE_KLINE, enableIbus=CAR_ENABLE_IBUS;
constexpr uint32_t canBitrate=500000; // hypothesis; verify at the actual bus
constexpr uint32_t kBaud=10400, ibusBaud=9600;
constexpr uint8_t slowAddress=0x33, tester=0xF1;
constexpr uint8_t responseHeader1=0x48, responseHeader2=0x6B;
constexpr int ecuSource=-1; // -1 locks onto the first valid PID 00 response per session
constexpr bool kEcho=true; // transceiver RX observes our own TX
constexpr uint32_t kIdleMs=3000, kRetryMs=10000, kResponseMs=400;
constexpr uint32_t kInterByteMs=5, kGapMs=25, pollMs=150;
constexpr uint32_t staleMs=CAR_ENABLE_USB_MS42?3000:10000, cruiseFreshMs=500, wheelReleaseMs=250;
constexpr uint32_t debounceMs=DisplayConfig::debounceMs, renderMs=1000;
constexpr bool rawLog=false; // bounded serial capture, may drop frames under load
}
