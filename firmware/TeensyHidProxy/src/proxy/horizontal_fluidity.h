#pragma once

#include <cstdint>

#include "random_stream.h"

namespace proxy {

struct HorizontalFluiditySnapshot {
  std::int32_t offset = 0;
  double velocity = 0.0;
  bool recenter_active = false;
  std::uint32_t recenter_time_ms = 0;
  std::uint32_t random_state = 0;
};

class HorizontalFluidity {
 public:
  void reset(std::uint32_t seed);
  std::int32_t plan(std::uint32_t sleep_ms);

  HorizontalFluiditySnapshot snapshot() const;

 private:
  static double clamp(double value, double minimum, double maximum);
  void finishRecenter();
  double nextTargetVelocity();
  std::uint32_t nextTargetDuration();
  std::uint32_t nextRecenterTime();

  RandomStream random_;
  std::int32_t offset_ = 0;
  double velocity_ = 0.0;
  double target_velocity_ = 0.0;
  double carry_ = 0.0;
  std::uint32_t path_elapsed_ms_ = 0;
  std::uint32_t recenter_time_ms_ = 40;
  std::uint32_t target_elapsed_ms_ = 0;
  std::uint32_t target_duration_ms_ = 15;
  bool recenter_active_ = false;
  bool recenter_transition_pending_ = false;
};

}  // namespace proxy
