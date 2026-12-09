#pragma once
#include "esp32_board.h"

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
#ifndef CAR_ENABLE_CAN
#define CAR_ENABLE_CAN false
#endif
#ifndef CAR_ENABLE_KLINE
#define CAR_ENABLE_KLINE false
#endif
#ifndef CAR_ENABLE_IBUS
#define CAR_ENABLE_IBUS false
#endif
namespace cfg {
constexpr int canRx=CAR_CAN_RX, canTx=CAR_CAN_TX;
constexpr int kRx=CAR_K_RX, kTx=CAR_K_TX, ibusRx=CAR_IBUS_RX;
constexpr bool enableCan=CAR_ENABLE_CAN, enableK=CAR_ENABLE_KLINE, enableIbus=CAR_ENABLE_IBUS;
constexpr uint32_t canBitrate=500000; // hypothesis; verify at the actual bus
constexpr uint32_t ibusBaud=9600;
constexpr uint32_t staleMs=10000, cruiseFreshMs=500, wheelReleaseMs=250;
constexpr bool rawLog=false; // bounded serial capture, may drop frames under load
}
