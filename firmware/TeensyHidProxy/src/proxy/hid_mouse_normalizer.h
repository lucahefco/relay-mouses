#pragma once

#include <cstdint>

#include "mouse_report.h"

namespace proxy {

// Boundary between USBHost_t36's descriptor-aware HID parser and the portable
// proxy core. Unknown/extra usages never reach this object; the host library
// ignores or exposes them separately. Values are widened and supported button
// bits are selected without assuming a Logitech-specific report layout.
class HidMouseNormalizer {
 public:
  static MouseReport fromDecoded(int x, int y, int vertical_wheel,
                                 std::uint32_t buttons);
};

}  // namespace proxy
