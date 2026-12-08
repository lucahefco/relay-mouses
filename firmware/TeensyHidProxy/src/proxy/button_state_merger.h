#pragma once

#include <cstdint>

#include "mouse_report.h"

namespace proxy {

inline std::uint8_t mergeMouseButtons(std::uint8_t physical_buttons,
                                      std::uint8_t synthetic_buttons) {
  return static_cast<std::uint8_t>((physical_buttons | synthetic_buttons) &
                                   kSupportedButtons);
}

}  // namespace proxy
