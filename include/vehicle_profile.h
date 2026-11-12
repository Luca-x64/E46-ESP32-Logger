#pragma once
#include <CarCore.h>
namespace profile {
// No BMW IDs have been verified for this particular vehicle.
// Match I-bus id = (source << 8) | destination; offsets include header.
// CAN offsets refer to CAN payload. All rules disabled until verified by capture.
inline constexpr car::Match cruiseOff{};
inline constexpr car::Match cruiseOn{};
inline constexpr car::Match wheelUp{};
inline constexpr car::Match wheelDown{};
inline constexpr car::Match wheelRelease{};
inline constexpr std::array<car::CanSignal,0> canSignals{};
}
