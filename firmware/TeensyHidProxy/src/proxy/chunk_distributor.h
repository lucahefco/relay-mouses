#pragma once

#include <cstdint>

#include "mouse_report.h"

namespace proxy {

// Spreads an integer Lua movement chunk over its virtual sleep interval using
// a signed Bresenham-style schedule. Every tick is integral and the exact
// planned total is delivered by the final tick.
class ChunkDistributor {
 public:
  void start(std::int32_t x, std::int32_t y, std::uint32_t ticks);
  MovementDelta tick();
  void reset();

  bool active() const { return elapsed_ < duration_; }
  std::uint32_t remainingTicks() const {
    return active() ? duration_ - elapsed_ : 0U;
  }

 private:
  static std::int32_t cumulativeAt(std::int32_t total,
                                   std::uint32_t elapsed,
                                   std::uint32_t duration);

  std::int32_t total_x_ = 0;
  std::int32_t total_y_ = 0;
  std::uint32_t duration_ = 0;
  std::uint32_t elapsed_ = 0;
};

}  // namespace proxy
