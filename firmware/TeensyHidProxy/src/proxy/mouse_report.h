#pragma once

#include <cstdint>

namespace proxy {

// USB HID mouse button bit order. This is also the order used by
// USBHost_t36::MouseController and Teensy 4.x's built-in mouse descriptor.
enum MouseButton : std::uint8_t {
  kButtonLeft = 1U << 0,
  kButtonRight = 1U << 1,
  kButtonMiddle = 1U << 2,
  kButtonBack = 1U << 3,
  kButtonForward = 1U << 4,
  kSupportedButtons = kButtonLeft | kButtonRight | kButtonMiddle |
                      kButtonBack | kButtonForward,
};

struct MouseReport {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t wheel = 0;
  std::uint8_t buttons = 0;
};

// Stock Teensy mouse modes use signed 8-bit relative axes. The optional
// USB_GENERIC_MOUSE16 core overlay uses signed 16-bit relative axes. Keeping
// this choice compile-time guarantees that the descriptor and transmitted
// bytes cannot silently disagree.
#if defined(USB_GENERIC_MOUSE16)
using OutputMouseAxis = std::int16_t;
constexpr std::int32_t kOutputMouseAxisLimit = 32767;
#else
using OutputMouseAxis = std::int8_t;
constexpr std::int32_t kOutputMouseAxisLimit = 127;
#endif

struct OutputMouseReport {
  OutputMouseAxis x = 0;
  OutputMouseAxis y = 0;
  std::int8_t wheel = 0;
  std::uint8_t buttons = 0;
};

struct MovementDelta {
  double x = 0.0;
  double y = 0.0;
};

}  // namespace proxy
