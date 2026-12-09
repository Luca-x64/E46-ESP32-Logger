#pragma once
// GPIO numbers on YOUR board, NOT OBD/radio connector pin numbers.
// This N16R8 board profile has no verified external-vehicle GPIO wiring yet.
// -1 means unassigned. Direct vehicle buses are built only by the esp32s3 target.
// The MS42 targets use the BMW FT232R cable on USB-OTG.
// Enable an interface only after setting pins verified from the board schematic
// and connecting a suitable 3.3 V automotive transceiver.
#define CAR_CAN_RX -1
#define CAR_CAN_TX -1
#define CAR_K_RX -1
#define CAR_K_TX -1
#define CAR_IBUS_RX -1
// Button, OLED and digit wiring live in config/display.json.
#define CAR_ENABLE_CAN false
#define CAR_ENABLE_KLINE false
#define CAR_ENABLE_IBUS false
