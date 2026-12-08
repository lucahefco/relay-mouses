#include "auto_recoil_engine.h"
#include "duration_blend.h"

#include <algorithm>
#include <cmath>

namespace proxy {
namespace {

constexpr std::uint32_t kTimingStream = 1U;
constexpr std::uint32_t kVerticalStream = 2U;
constexpr std::uint32_t kCompensationStream = 3U;
constexpr std::uint32_t kFluidityStream = 4U;

}  // namespace

AutoRecoilEngine::AutoRecoilEngine(AutoRecoilConfig config)
    : config_(config) {
  if (config_.base_delay_ms == 0U) {
    config_.base_delay_ms = 1U;
  }
  config_.vertical_strength_multiplier =
      std::max(0.0, config_.vertical_strength_multiplier);
  config_.horizontal_strength_multiplier =
      std::max(0.0, config_.horizontal_strength_multiplier);
}

MovementDelta AutoRecoilEngine::start(const Profile& profile,
                                      std::size_t profile_index,
                                      std::uint32_t now_ms) {
  reset();
  active_ = true;
  locked_profile_index_ = profile_index;
  locked_strength_ = profile.strength;
  ++sequence_;

  const double requested_strength =
      std::max(0.0, profile.strength) * config_.vertical_strength_multiplier;
  const double tuning_strength = clamp(requested_strength, 2.0, 15.0);
  const double high_strength_blend =
      clamp((tuning_strength - 8.0) / 7.0, 0.0, 1.0);
  const auto initial_movement =
      static_cast<std::int32_t>(std::floor(requested_strength + 0.5));
  target_velocity_ = requested_strength / config_.base_delay_ms;
  velocity_blend_ = 0.24 + high_strength_blend * 0.10;
  pixel_noise_scale_ = 0.38 - high_strength_blend * 0.12;
  current_velocity_ = target_velocity_ * 0.72;
  previous_movement_ = initial_movement;
  movement_carry_ = 0.0;
  expected_vertical_ = requested_strength;
  actual_vertical_ = initial_movement;
  vertical_elapsed_ms_ = 0U;

  std::int32_t initial_horizontal = 0;
  horizontal_enabled_ = profile.horizontal_enabled && !profile.dmr_mode &&
                        profile.horizontal_strength > 0.0;
  if (horizontal_enabled_) {
    const double requested_horizontal =
        std::max(0.0, profile.horizontal_strength) *
        config_.horizontal_strength_multiplier;
    const double horizontal_tuning = clamp(requested_horizontal, 2.0, 15.0);
    const double horizontal_high_blend =
        clamp((horizontal_tuning - 8.0) / 7.0, 0.0, 1.0);
    const double direction =
        static_cast<std::int8_t>(profile.horizontal_direction);
    const double signed_strength = requested_horizontal * direction;
    initial_horizontal = roundSigned(signed_strength);
    horizontal_target_velocity_ =
        signed_strength / config_.base_delay_ms;
    horizontal_velocity_blend_ = 0.24 + horizontal_high_blend * 0.10;
    horizontal_pixel_noise_scale_ = 0.38 - horizontal_high_blend * 0.12;
    horizontal_current_velocity_ = horizontal_target_velocity_ * 0.72;
    horizontal_movement_carry_ = 0.0;
    expected_horizontal_ = signed_strength;
    actual_horizontal_ = initial_horizontal;
  }

  // nextDelay() produces only 3..6 ms. Compute elapsed-time blends once per
  // sequence; the 1 kHz tick does no transcendental math or extra random draws.
  for (std::uint32_t ms = 3U; ms <= 6U; ++ms) {
    vertical_blends_[ms] = durationAdjustedBlend(
        velocity_blend_, ms, config_.base_delay_ms);
    horizontal_blends_[ms] = durationAdjustedBlend(
        horizontal_velocity_blend_, ms, config_.base_delay_ms);
  }

  const auto seed_profile_index =
      static_cast<std::uint32_t>(profile_index);
  timing_random_.seed(deriveRandomSeed(config_.random_seed, kTimingStream,
                                       seed_profile_index, sequence_, now_ms));
  vertical_random_.seed(deriveRandomSeed(
      config_.random_seed, kVerticalStream, seed_profile_index, sequence_,
      now_ms));
  compensation_random_.seed(deriveRandomSeed(
      config_.random_seed, kCompensationStream, seed_profile_index,
      sequence_, now_ms));
  fluidity_.reset(deriveRandomSeed(config_.random_seed, kFluidityStream,
                                   seed_profile_index, sequence_, now_ms));

  return {static_cast<double>(initial_horizontal),
          static_cast<double>(initial_movement)};
}

MovementDelta AutoRecoilEngine::tick() {
  if (!active_) {
    return {};
  }
  if (!distributor_.active()) {
    const auto delay = nextDelay();
    const auto vertical = planVertical(delay);
    const auto horizontal =
        fluidity_.plan(delay) + planHorizontalCompensation(delay);
    updateTrajectoryRebase();
    distributor_.start(horizontal, vertical, delay);
  }
  return distributor_.tick();
}

void AutoRecoilEngine::reset() {
  active_ = false;
  distributor_.reset();
  locked_strength_ = 0.0;
  target_velocity_ = 0.0;
  current_velocity_ = 0.0;
  previous_movement_ = 0;
  movement_carry_ = 0.0;
  expected_vertical_ = 0.0;
  actual_vertical_ = 0.0;
  vertical_elapsed_ms_ = 0U;
  horizontal_enabled_ = false;
  horizontal_target_velocity_ = 0.0;
  horizontal_current_velocity_ = 0.0;
  horizontal_movement_carry_ = 0.0;
  expected_horizontal_ = 0.0;
  actual_horizontal_ = 0.0;
}

AutoRecoilSnapshot AutoRecoilEngine::snapshot() const {
  const auto horizontal = fluidity_.snapshot();
  return {active_,
          locked_profile_index_,
          expected_vertical_,
          actual_vertical_,
          movement_carry_,
          horizontal.offset,
          timing_random_.state(),
          vertical_random_.state(),
          compensation_random_.state(),
          horizontal.random_state};
}

double AutoRecoilEngine::clamp(double value, double minimum, double maximum) {
  return std::max(minimum, std::min(maximum, value));
}

std::int32_t AutoRecoilEngine::roundSigned(double value) {
  return value >= 0.0 ? static_cast<std::int32_t>(std::floor(value + 0.5))
                      : static_cast<std::int32_t>(std::ceil(value - 0.5));
}

std::uint32_t AutoRecoilEngine::nextDelay() {
  const auto roll = timing_random_.uniform(1, 100);
  if (locked_strength_ >= 8.0) {
    return roll <= 5 ? 3U : (roll <= 30 ? 4U : 5U);
  }
  return roll <= 4 ? 3U : (roll <= 22 ? 4U : (roll <= 94 ? 5U : 6U));
}

std::int32_t AutoRecoilEngine::planVertical(std::uint32_t sleep_ms) {
  expected_vertical_ += target_velocity_ * sleep_ms;
  current_velocity_ +=
      (target_velocity_ - current_velocity_) * vertical_blends_[sleep_ms];
  const double trajectory = current_velocity_ * sleep_ms;
  const double error = expected_vertical_ - actual_vertical_;
  const double correction = clamp(error * 0.22, -0.80, 0.80);
  const double noise =
      vertical_random_.uniform(-100, 100) * pixel_noise_scale_ / 100.0;
  std::int32_t movement = static_cast<std::int32_t>(
      std::floor(trajectory + correction + movement_carry_ + noise + 0.5));
  const auto maximum_step =
      static_cast<std::int32_t>(std::ceil(target_velocity_ * 6.0)) + 1;
  const auto minimum_smooth =
      std::max<std::int32_t>(0, previous_movement_ - 1);
  const auto maximum_smooth =
      std::max(minimum_smooth,
               std::min(maximum_step, previous_movement_ + 1));
  movement = std::max(minimum_smooth, std::min(maximum_smooth, movement));
  movement_carry_ =
      clamp(trajectory + correction + movement_carry_ - movement, -2.0, 2.0);
  previous_movement_ = movement;
  actual_vertical_ += movement;
  vertical_elapsed_ms_ += sleep_ms;
  return movement;
}

std::int32_t AutoRecoilEngine::planHorizontalCompensation(
    std::uint32_t sleep_ms) {
  if (!horizontal_enabled_) {
    return 0;
  }
  expected_horizontal_ += horizontal_target_velocity_ * sleep_ms;
  horizontal_current_velocity_ +=
      (horizontal_target_velocity_ - horizontal_current_velocity_) *
      horizontal_blends_[sleep_ms];
  const double trajectory = horizontal_current_velocity_ * sleep_ms;
  const double error = expected_horizontal_ - (actual_horizontal_ + trajectory);
  const double correction = clamp(error * 0.50, -1.50, 1.50);
  const double noise = compensation_random_.uniform(-100, 100) *
                       horizontal_pixel_noise_scale_ / 100.0;
  auto movement =
      roundSigned(trajectory + correction + horizontal_movement_carry_ + noise);
  const auto maximum_step = static_cast<std::int32_t>(
                                std::ceil(std::abs(horizontal_target_velocity_) *
                                          6.0)) +
                            2;
  movement = std::max(-maximum_step, std::min(maximum_step, movement));
  horizontal_movement_carry_ = clamp(
      trajectory + correction + horizontal_movement_carry_ - movement, -2.0,
      2.0);
  actual_horizontal_ += movement;
  return movement;
}

void AutoRecoilEngine::updateTrajectoryRebase() {
  if (vertical_elapsed_ms_ < 250U) {
    return;
  }
  expected_vertical_ -= actual_vertical_;
  actual_vertical_ = 0.0;
  if (horizontal_enabled_) {
    expected_horizontal_ -= actual_horizontal_;
    actual_horizontal_ = 0.0;
  }
  vertical_elapsed_ms_ = 0U;
}

}  // namespace proxy
