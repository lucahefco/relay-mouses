#pragma once

#include <array>
#include <cstdint>

#include "mouse_report.h"

namespace proxy {

// Pure byte encoder for the optional USB_GENERIC_MOUSE16 descriptor. Keeping
// it outside the Teensy USB adapter makes the signed values, byte order and
// button mask independently testable on a desktop compiler.
inline std::array<std::uint8_t, 6> packGenericMouse16Report(
    std::uint8_t buttons, std::int16_t x, std::int16_t y,
    std::int8_t wheel) {
  const auto encoded_x = static_cast<std::uint16_t>(x);
  const auto encoded_y = static_cast<std::uint16_t>(y);
  return {{
      static_cast<std::uint8_t>(buttons & kSupportedButtons),
      static_cast<std::uint8_t>(encoded_x & 0xFFU),
      static_cast<std::uint8_t>(encoded_x >> 8U),
      static_cast<std::uint8_t>(encoded_y & 0xFFU),
      static_cast<std::uint8_t>(encoded_y >> 8U),
      static_cast<std::uint8_t>(wheel),
  }};
}

}  // namespace proxy
