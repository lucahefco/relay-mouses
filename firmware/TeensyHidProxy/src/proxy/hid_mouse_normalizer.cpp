#include "hid_mouse_normalizer.h"

namespace proxy {

MouseReport HidMouseNormalizer::fromDecoded(int x, int y, int vertical_wheel,
                                            std::uint32_t buttons) {
  MouseReport report;
  report.x = static_cast<std::int32_t>(x);
  report.y = static_cast<std::int32_t>(y);
  report.wheel = static_cast<std::int32_t>(vertical_wheel);
  report.buttons =
      static_cast<std::uint8_t>(buttons & static_cast<std::uint32_t>(
                                              kSupportedButtons));
  return report;
}

}  // namespace proxy
