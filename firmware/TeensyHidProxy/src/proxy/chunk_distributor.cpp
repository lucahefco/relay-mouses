#include "chunk_distributor.h"

#include <algorithm>

namespace proxy {

void ChunkDistributor::start(std::int32_t x, std::int32_t y,
                             std::uint32_t ticks) {
  total_x_ = x;
  total_y_ = y;
  duration_ = std::max<std::uint32_t>(1U, ticks);
  elapsed_ = 0U;
}

MovementDelta ChunkDistributor::tick() {
  if (!active()) {
    return {};
  }
  const auto old_x = cumulativeAt(total_x_, elapsed_, duration_);
  const auto old_y = cumulativeAt(total_y_, elapsed_, duration_);
  ++elapsed_;
  const auto new_x = cumulativeAt(total_x_, elapsed_, duration_);
  const auto new_y = cumulativeAt(total_y_, elapsed_, duration_);
  return {static_cast<double>(new_x - old_x),
          static_cast<double>(new_y - old_y)};
}

void ChunkDistributor::reset() {
  total_x_ = 0;
  total_y_ = 0;
  duration_ = 0U;
  elapsed_ = 0U;
}

std::int32_t ChunkDistributor::cumulativeAt(std::int32_t total,
                                            std::uint32_t elapsed,
                                            std::uint32_t duration) {
  if (duration == 0U || elapsed == 0U || total == 0) {
    return 0;
  }
  if (elapsed >= duration) {
    return total;
  }
  const auto numerator = static_cast<std::int64_t>(total) * elapsed;
  const auto half = static_cast<std::int64_t>(duration / 2U);
  if (numerator >= 0) {
    return static_cast<std::int32_t>((numerator + half) / duration);
  }
  return static_cast<std::int32_t>((numerator - half) /
                                   static_cast<std::int64_t>(duration));
}

}  // namespace proxy
