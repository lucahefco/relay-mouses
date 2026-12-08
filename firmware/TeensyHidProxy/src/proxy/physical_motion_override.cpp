#include "physical_motion_override.h"

#include <algorithm>
#include <cmath>

namespace proxy {

PhysicalMotionOverride::PhysicalMotionOverride(
    PhysicalMotionOverrideConfig config)
    : config_(config) {
  config_.window_ms = std::max<std::uint32_t>(1U, config_.window_ms);
  config_.suppress_distance = std::max(0.0, config_.suppress_distance);
  config_.release_distance =
      std::max(0.0, std::min(config_.release_distance,
                             config_.suppress_distance));
  config_.release_quiet_ms =
      std::max<std::uint32_t>(1U, config_.release_quiet_ms);
}

void PhysicalMotionOverride::observe(std::int32_t dx, std::int32_t dy,
                                     std::uint32_t now_ms) {
  prune(now_ms);
  const double distance = std::hypot(static_cast<double>(dx),
                                     static_cast<double>(dy));
  if (size_ == kCapacity) {
    window_distance_ -= samples_[head_].distance;
    window_dx_ -= samples_[head_].dx;
    window_dy_ -= samples_[head_].dy;
    head_ = (head_ + 1U) % kCapacity;
    --size_;
  }
  const std::size_t tail = (head_ + size_) % kCapacity;
  samples_[tail] = {now_ms, static_cast<double>(dx),
                    static_cast<double>(dy), distance};
  ++size_;
  window_distance_ += distance;
  window_dx_ += dx;
  window_dy_ += dy;
  if (window_distance_ >= config_.suppress_distance) {
    suppressed_ = true;
    quiet_timer_active_ = false;
  }
}

void PhysicalMotionOverride::update(std::uint32_t now_ms) {
  prune(now_ms);
  if (!suppressed_) {
    return;
  }
  if (window_distance_ > config_.release_distance) {
    quiet_timer_active_ = false;
    return;
  }
  if (!quiet_timer_active_) {
    quiet_timer_active_ = true;
    quiet_since_ms_ = now_ms;
  } else if (static_cast<std::uint32_t>(now_ms - quiet_since_ms_) >=
             config_.release_quiet_ms) {
    suppressed_ = false;
    quiet_timer_active_ = false;
  }
}

void PhysicalMotionOverride::reset() {
  samples_.fill({});
  head_ = 0U;
  size_ = 0U;
  window_distance_ = 0.0;
  window_dx_ = 0.0;
  window_dy_ = 0.0;
  quiet_since_ms_ = 0U;
  quiet_timer_active_ = false;
  suppressed_ = false;
}

void PhysicalMotionOverride::prune(std::uint32_t now_ms) {
  while (size_ != 0U &&
         static_cast<std::uint32_t>(now_ms - samples_[head_].at_ms) >=
             config_.window_ms) {
    window_distance_ -= samples_[head_].distance;
    window_dx_ -= samples_[head_].dx;
    window_dy_ -= samples_[head_].dy;
    head_ = (head_ + 1U) % kCapacity;
    --size_;
  }
  if (window_distance_ < 0.0) {
    window_distance_ = 0.0;
  }
}

}  // namespace proxy
