#include "horizontal_fluidity.h"

#include <algorithm>
#include <cmath>

namespace proxy {

void HorizontalFluidity::reset(std::uint32_t seed) {
  random_.seed(seed);
  offset_ = 0;
  velocity_ = 0.0;
  target_velocity_ = nextTargetVelocity();
  carry_ = 0.0;
  path_elapsed_ms_ = 0U;
  recenter_time_ms_ = nextRecenterTime();
  target_elapsed_ms_ = 0U;
  target_duration_ms_ = nextTargetDuration();
  recenter_active_ = false;
  recenter_transition_pending_ = false;
}

std::int32_t HorizontalFluidity::plan(std::uint32_t sleep_ms) {
  path_elapsed_ms_ += sleep_ms;
  target_elapsed_ms_ += sleep_ms;

  if (!recenter_active_ && path_elapsed_ms_ >= recenter_time_ms_) {
    recenter_active_ = true;
    recenter_transition_pending_ = true;
  }

  std::int32_t movement = 0;
  if (recenter_active_) {
    if (offset_ == 0) {
      finishRecenter();
      return 0;
    }
    const std::int32_t center_direction = offset_ > 0 ? -1 : 1;
    const double return_speed =
        clamp(0.18 + std::abs(offset_) * 0.015, 0.18, 0.28);
    const double desired_velocity = center_direction * return_speed;
    velocity_ += (desired_velocity - velocity_) * 0.50;
    carry_ += velocity_ * sleep_ms;

    if (recenter_transition_pending_) {
      carry_ = 0.0;
      recenter_transition_pending_ = false;
    } else {
      if (carry_ >= 1.0) {
        movement = static_cast<std::int32_t>(std::floor(carry_));
      } else if (carry_ <= -1.0) {
        movement = static_cast<std::int32_t>(std::ceil(carry_));
      }
      movement = std::max<std::int32_t>(
          -1, std::min<std::int32_t>(1, movement));
      if (movement * center_direction <= 0) {
        movement = center_direction;
      }
    }
  } else {
    if (target_elapsed_ms_ >= target_duration_ms_) {
      target_velocity_ = nextTargetVelocity();
      target_elapsed_ms_ = 0U;
      target_duration_ms_ = nextTargetDuration();
    }
    const double center_force = -offset_ * 0.012;
    const double desired_velocity =
        clamp(target_velocity_ + center_force, -0.22, 0.22);
    velocity_ += (desired_velocity - velocity_) * 0.28;
    const double path_noise = random_.uniform(-100, 100) * 0.02 / 100.0;
    carry_ += (velocity_ + path_noise) * sleep_ms;
    if (carry_ >= 1.0) {
      movement = 1;
    } else if (carry_ <= -1.0) {
      movement = -1;
    }
  }

  constexpr std::int32_t kMaximumOffset = 7;
  if (offset_ + movement > kMaximumOffset) {
    movement = 0;
    velocity_ = std::min(0.0, velocity_);
    carry_ = 0.0;
  } else if (offset_ + movement < -kMaximumOffset) {
    movement = 0;
    velocity_ = std::max(0.0, velocity_);
    carry_ = 0.0;
  }

  offset_ += movement;
  carry_ = clamp(carry_ - movement, -1.5, 1.5);
  if (recenter_active_ && offset_ == 0) {
    finishRecenter();
  }
  return movement;
}

HorizontalFluiditySnapshot HorizontalFluidity::snapshot() const {
  return {offset_, velocity_, recenter_active_, recenter_time_ms_,
          random_.state()};
}

double HorizontalFluidity::clamp(double value, double minimum,
                                  double maximum) {
  return std::max(minimum, std::min(maximum, value));
}

void HorizontalFluidity::finishRecenter() {
  velocity_ *= 0.25;
  carry_ = 0.0;
  path_elapsed_ms_ = 0U;
  recenter_time_ms_ = nextRecenterTime();
  target_elapsed_ms_ = 0U;
  target_duration_ms_ = nextTargetDuration();
  target_velocity_ = nextTargetVelocity();
  recenter_active_ = false;
  recenter_transition_pending_ = false;
}

double HorizontalFluidity::nextTargetVelocity() {
  const double magnitude = random_.uniform(6, 14) / 100.0;
  return random_.uniform(0, 1) == 0 ? -magnitude : magnitude;
}

std::uint32_t HorizontalFluidity::nextTargetDuration() {
  return static_cast<std::uint32_t>(random_.uniform(15, 30));
}

std::uint32_t HorizontalFluidity::nextRecenterTime() {
  return static_cast<std::uint32_t>(random_.uniform(40, 49));
}

}  // namespace proxy
