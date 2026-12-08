#pragma once

#include <cstddef>
#include <cstdint>
#include <array>

#include "chunk_distributor.h"
#include "horizontal_fluidity.h"
#include "profile_database.h"
#include "random_stream.h"

namespace proxy {

struct AutoRecoilConfig {
  double vertical_strength_multiplier = 1.0;
  double horizontal_strength_multiplier = 1.0;
  std::uint32_t base_delay_ms = 7;
  std::uint32_t random_seed = 0x51A7E82U;
};

struct AutoRecoilSnapshot {
  bool active = false;
  std::size_t locked_profile_index = 0;
  double expected_vertical = 0.0;
  double actual_vertical = 0.0;
  double vertical_carry = 0.0;
  std::int32_t horizontal_fluidity_offset = 0;
  std::uint32_t timing_random_state = 0;
  std::uint32_t vertical_random_state = 0;
  std::uint32_t compensation_random_state = 0;
  std::uint32_t fluidity_random_state = 0;
};

class AutoRecoilEngine {
 public:
  explicit AutoRecoilEngine(AutoRecoilConfig config = {});

  MovementDelta start(const Profile& profile, std::size_t profile_index,
                      std::uint32_t now_ms);
  MovementDelta tick();
  void reset();

  bool active() const { return active_; }
  std::size_t lockedProfileIndex() const { return locked_profile_index_; }
  AutoRecoilSnapshot snapshot() const;

 private:
  static double clamp(double value, double minimum, double maximum);
  static std::int32_t roundSigned(double value);
  std::uint32_t nextDelay();
  std::int32_t planVertical(std::uint32_t sleep_ms);
  std::int32_t planHorizontalCompensation(std::uint32_t sleep_ms);
  void updateTrajectoryRebase();

  AutoRecoilConfig config_;
  bool active_ = false;
  std::size_t locked_profile_index_ = 0;
  std::uint32_t sequence_ = 0;
  double locked_strength_ = 0.0;

  double target_velocity_ = 0.0;
  double current_velocity_ = 0.0;
  double velocity_blend_ = 0.0;
  std::array<double, 7> vertical_blends_{};
  std::array<double, 7> horizontal_blends_{};
  double pixel_noise_scale_ = 0.0;
  std::int32_t previous_movement_ = 0;
  double movement_carry_ = 0.0;
  double expected_vertical_ = 0.0;
  double actual_vertical_ = 0.0;
  std::uint32_t vertical_elapsed_ms_ = 0;

  bool horizontal_enabled_ = false;
  double horizontal_target_velocity_ = 0.0;
  double horizontal_current_velocity_ = 0.0;
  double horizontal_velocity_blend_ = 0.0;
  double horizontal_pixel_noise_scale_ = 0.0;
  double horizontal_movement_carry_ = 0.0;
  double expected_horizontal_ = 0.0;
  double actual_horizontal_ = 0.0;

  RandomStream timing_random_;
  RandomStream vertical_random_;
  RandomStream compensation_random_;
  HorizontalFluidity fluidity_;
  ChunkDistributor distributor_;
};

}  // namespace proxy
