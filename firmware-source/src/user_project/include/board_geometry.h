#pragma once
#include <cstdint>

namespace BoardGeometry {
constexpr int16_t nativeWidth = 240, nativeHeight = 320;
constexpr int16_t width = 320, height = 240;
// Switch 1 to 3 for the opposite landscape mounting, without mirroring text.
constexpr uint8_t rotation = 3;
static_assert(rotation == 1 || rotation == 3, "Landscape mounting required");
struct Point { int16_t x, y; };
constexpr int16_t clamp(int value, int maximum) { return value < 0 ? 0 : value > maximum ? maximum : value; }
constexpr Point fromRaw(int rawX, int rawY, uint8_t mounting = rotation) {
  // The touch sensor remains in its native portrait coordinates.
  const int16_t x = clamp(rawX, nativeWidth - 1), y = clamp(rawY, nativeHeight - 1);
  return mounting == 1 ? Point{static_cast<int16_t>(nativeHeight - 1 - y), x}
                       : Point{y, static_cast<int16_t>(nativeWidth - 1 - x)};
}
}
