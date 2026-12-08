#include "movement_engine.h"

#include <algorithm>
#include <cmath>

namespace proxy {
namespace {

double bounded(double value, double low, double high) {
  return std::max(low, std::min(high, value));
}

double smoothstep5(double value) {
  const double x = bounded(value, 0.0, 1.0);
  return x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
}

bool finiteIn(double value, double low, double high) {
  return std::isfinite(value) && value >= low && value <= high;
}

}  // namespace

bool validateDeveloperEngineTuning(const DeveloperEngineTuning& tuning) {
  return finiteIn(tuning.observation_ms, 0.0, 5.0) &&
         finiteIn(tuning.prediction_minimum_ms, 2.0, 30.0) &&
         finiteIn(tuning.prediction_maximum_ms, 4.0, 50.0) &&
         tuning.prediction_maximum_ms >= tuning.prediction_minimum_ms &&
         finiteIn(tuning.fitts_index_gain_ms, 0.0, 10.0) &&
         finiteIn(tuning.safe_deceleration_counts_per_ms2, 0.20, 6.0) &&
         finiteIn(tuning.maximum_acceleration_counts_per_ms2, 0.20, 6.0) &&
         finiteIn(tuning.maximum_jerk_counts_per_ms3, 0.05, 4.0) &&
         finiteIn(tuning.minimum_organic_authority, 0.0, 1.0) &&
         finiteIn(tuning.maximum_vision_authority, 0.0, 1.5) &&
         finiteIn(tuning.risk_brake_start, 0.10, 0.95) &&
         finiteIn(tuning.risk_brake_full, 0.60, 2.0) &&
         tuning.risk_brake_full > tuning.risk_brake_start &&
         finiteIn(tuning.uncertainty_margin_counts, 0.0, 12.0) &&
         finiteIn(tuning.magnet_spring_per_second, 0.0, 80.0) &&
         finiteIn(tuning.magnet_outward_damping, 0.0, 1.5) &&
         finiteIn(tuning.magnet_center_pocket_fraction, 0.05, 0.45) &&
         finiteIn(tuning.prediction_parameter_limit, 0.0, 0.20) &&
         finiteIn(tuning.escape_release_authority, 0.5, 1.0);
}

bool setDeveloperEngineSetting(DeveloperEngineTuning* tuning,
                               std::uint8_t setting_id, double value) {
  if (tuning == nullptr || !std::isfinite(value)) return false;
  DeveloperEngineTuning candidate = *tuning;
  switch (static_cast<DeveloperEngineSetting>(setting_id)) {
    case DeveloperEngineSetting::kObservationMs:
      candidate.observation_ms = value; break;
    case DeveloperEngineSetting::kPredictionMinimumMs:
      candidate.prediction_minimum_ms = value;
      if (candidate.prediction_maximum_ms < value) {
        candidate.prediction_maximum_ms = value;
      }
      break;
    case DeveloperEngineSetting::kPredictionMaximumMs:
      candidate.prediction_maximum_ms = value;
      if (candidate.prediction_minimum_ms > value) {
        candidate.prediction_minimum_ms = value;
      }
      break;
    case DeveloperEngineSetting::kFittsIndexGainMs:
      candidate.fitts_index_gain_ms = value; break;
    case DeveloperEngineSetting::kSafeDeceleration:
      candidate.safe_deceleration_counts_per_ms2 = value; break;
    case DeveloperEngineSetting::kMaximumAcceleration:
      candidate.maximum_acceleration_counts_per_ms2 = value; break;
    case DeveloperEngineSetting::kMaximumJerk:
      candidate.maximum_jerk_counts_per_ms3 = value; break;
    case DeveloperEngineSetting::kMinimumOrganicAuthority:
      candidate.minimum_organic_authority = value; break;
    case DeveloperEngineSetting::kMaximumVisionAuthority:
      candidate.maximum_vision_authority = value; break;
    case DeveloperEngineSetting::kRiskBrakeStart:
      candidate.risk_brake_start = value;
      if (candidate.risk_brake_full <= value) {
        candidate.risk_brake_full = std::min(2.0, value + 0.05);
      }
      break;
    case DeveloperEngineSetting::kRiskBrakeFull:
      candidate.risk_brake_full = value;
      if (candidate.risk_brake_start >= value) {
        candidate.risk_brake_start = std::max(0.10, value - 0.05);
      }
      break;
    case DeveloperEngineSetting::kUncertaintyMarginCounts:
      candidate.uncertainty_margin_counts = value; break;
    case DeveloperEngineSetting::kMagnetSpringPerSecond:
      candidate.magnet_spring_per_second = value; break;
    case DeveloperEngineSetting::kMagnetOutwardDamping:
      candidate.magnet_outward_damping = value; break;
    case DeveloperEngineSetting::kMagnetCenterPocketFraction:
      candidate.magnet_center_pocket_fraction = value; break;
    case DeveloperEngineSetting::kPredictionParameterLimit:
      candidate.prediction_parameter_limit = value; break;
    case DeveloperEngineSetting::kEscapeReleaseAuthority:
      candidate.escape_release_authority = value; break;
    default: return false;
  }
  if (!validateDeveloperEngineTuning(candidate)) return false;
  *tuning = candidate;
  return true;
}

double developerEngineSettingValue(const DeveloperEngineTuning& tuning,
                                   std::uint8_t setting_id) {
  switch (static_cast<DeveloperEngineSetting>(setting_id)) {
    case DeveloperEngineSetting::kObservationMs: return tuning.observation_ms;
    case DeveloperEngineSetting::kPredictionMinimumMs: return tuning.prediction_minimum_ms;
    case DeveloperEngineSetting::kPredictionMaximumMs: return tuning.prediction_maximum_ms;
    case DeveloperEngineSetting::kFittsIndexGainMs: return tuning.fitts_index_gain_ms;
    case DeveloperEngineSetting::kSafeDeceleration: return tuning.safe_deceleration_counts_per_ms2;
    case DeveloperEngineSetting::kMaximumAcceleration: return tuning.maximum_acceleration_counts_per_ms2;
    case DeveloperEngineSetting::kMaximumJerk: return tuning.maximum_jerk_counts_per_ms3;
    case DeveloperEngineSetting::kMinimumOrganicAuthority: return tuning.minimum_organic_authority;
    case DeveloperEngineSetting::kMaximumVisionAuthority: return tuning.maximum_vision_authority;
    case DeveloperEngineSetting::kRiskBrakeStart: return tuning.risk_brake_start;
    case DeveloperEngineSetting::kRiskBrakeFull: return tuning.risk_brake_full;
    case DeveloperEngineSetting::kUncertaintyMarginCounts: return tuning.uncertainty_margin_counts;
    case DeveloperEngineSetting::kMagnetSpringPerSecond: return tuning.magnet_spring_per_second;
    case DeveloperEngineSetting::kMagnetOutwardDamping: return tuning.magnet_outward_damping;
    case DeveloperEngineSetting::kMagnetCenterPocketFraction: return tuning.magnet_center_pocket_fraction;
    case DeveloperEngineSetting::kPredictionParameterLimit: return tuning.prediction_parameter_limit;
    case DeveloperEngineSetting::kEscapeReleaseAuthority: return tuning.escape_release_authority;
  }
  return 0.0;
}

MovementEngine::MovementEngine(MovementConfig config)
    : config_(config),
      auto_engine_({config.vertical_strength_multiplier,
                    config.horizontal_strength_multiplier,
                    config.base_delay_ms,
                    config.random_seed ^ 0xA1705EEDU}),
      dmr_engine_({config.dmr_strength_multiplier,
                   config.dmr_hold_to_repeat ? 24U : 50U,
                   config.dmr_hold_to_repeat ? 10U : 25U,
                   config.dmr_hold_to_repeat ? 40U : 75U,
                   config.dmr_hold_to_repeat ? 12U : 14U,
                   125U,
                   100U,
                   125U,
                   5U,
                   10U,
                   config.random_seed ^ 0xD4A5EEDU,
                   config.dmr_hold_to_repeat}),
      visual_fusion_(config.visual_assist) {
  if (!validateDeveloperEngineTuning(config_.developer)) {
    config_.developer = {};
  }
  config_.maximum_catchup_ms =
      std::max<std::uint32_t>(1U, config_.maximum_catchup_ms);
  config_.budget_soft_brake_fraction = std::max(
      0.01, std::min(0.50, config_.budget_soft_brake_fraction));
  config_.budget_tail_fraction = std::max(
      0.0, std::min(0.50, config_.budget_tail_fraction));
  config_.budget_tail_power = std::max(
      0.0, std::min(1.0, config_.budget_tail_power));
  config_.reaction_maximum_ms = std::max(
      config_.reaction_minimum_ms, config_.reaction_maximum_ms);
  config_.intent_confirmation_ms =
      std::max<std::uint32_t>(1U, config_.intent_confirmation_ms);
  config_.intent_onset_velocity_per_ms =
      std::max(0.0, config_.intent_onset_velocity_per_ms);
  config_.outer_natural_additive_fraction = std::max(
      0.0, std::min(0.80, config_.outer_natural_additive_fraction));
  config_.arrival_prediction_ms =
      std::max<std::uint32_t>(1U, config_.arrival_prediction_ms);
  config_.magnet_spring_per_second =
      std::max(0.0, config_.magnet_spring_per_second);
  config_.magnet_maximum_counts_per_tick =
      std::max(0.0, config_.magnet_maximum_counts_per_tick);
  config_.magnet_outward_damping = std::max(
      0.0, std::min(1.0, config_.magnet_outward_damping));
  config_.magnet_center_pocket_fraction = std::max(
      0.05, std::min(0.45, config_.magnet_center_pocket_fraction));
  config_.magnet_center_exit_multiplier = std::max(
      1.05, std::min(3.0, config_.magnet_center_exit_multiplier));
  config_.magnet_uart_overlap_fraction = std::max(
      0.01, std::min(0.35, config_.magnet_uart_overlap_fraction));
  config_.magnet_measurement_deadband_fraction = std::max(
      0.0, std::min(0.35,
                    config_.magnet_measurement_deadband_fraction));
  config_.magnet_closing_velocity_scale = std::max(
      0.05, config_.magnet_closing_velocity_scale);
  config_.magnet_center_hold_fraction = bounded(
      config_.magnet_center_hold_fraction, 0.0, 0.50);
  config_.magnet_center_damping_floor = bounded(
      config_.magnet_center_damping_floor, 0.0, 0.98);
  config_.magnet_center_deadzone_fraction = bounded(
      config_.magnet_center_deadzone_fraction, 0.05, 0.75);
  config_.magnet_tangential_damping = bounded(
      config_.magnet_tangential_damping, 0.0, 0.95);
  config_.magnet_maximum_tangential_correction = bounded(
      config_.magnet_maximum_tangential_correction, 0.0, 2.0);
  config_.magnet_spring_per_second =
      config_.developer.magnet_spring_per_second;
  config_.magnet_outward_damping =
      config_.developer.magnet_outward_damping;
  config_.magnet_center_pocket_fraction =
      config_.developer.magnet_center_pocket_fraction;
}

MovementDelta MovementEngine::update(std::uint32_t now_us,
                                     std::uint8_t physical_buttons,
                                     const ProfileState& state) {
  if (!time_initialized_) {
    time_initialized_ = true;
    last_update_us_ = now_us;
    logical_now_ms_ = now_us / 1000U;
    return processTick(logical_now_ms_, physical_buttons, state);
  }

  const std::uint32_t elapsed_us = now_us - last_update_us_;
  const std::uint32_t elapsed_ms = elapsed_us / 1000U;
  if (elapsed_ms == 0U) {
    return {};
  }
  last_update_us_ += elapsed_ms * 1000U;
  if (elapsed_ms > config_.maximum_catchup_ms) {
    auto_engine_.reset();
    dmr_engine_.reset();
    visual_fusion_.reset();
    last_update_us_ = now_us;
    logical_now_ms_ += elapsed_ms;
    catchup_blocked_until_rearm_ = true;
    return {};
  }

  MovementDelta total;
  for (std::uint32_t tick = 0U; tick < elapsed_ms; ++tick) {
    ++logical_now_ms_;
    const auto movement =
        processTick(logical_now_ms_, physical_buttons, state);
    total.x += movement.x;
    total.y += movement.y;
  }
  return total;
}

void MovementEngine::reset() {
  auto_engine_.reset();
  dmr_engine_.reset();
  visual_fusion_.reset();
  last_update_us_ = 0U;
  logical_now_ms_ = 0U;
  time_initialized_ = false;
  catchup_blocked_until_rearm_ = false;
  visual_suppressed_ = false;
  visual_magnet_requested_ = false;
  visual_magnet_active_ = false;
  physical_velocity_x_per_ms_ = 0.0;
  physical_velocity_y_per_ms_ = 0.0;
  pending_physical_x_ = 0.0;
  pending_physical_y_ = 0.0;
  visual_measurement_us_ = 0U;
  visual_track_id_ = 0U;
  target_acquired_ms_ = 0U;
  intent_aligned_since_ms_ = 0U;
  intent_timer_active_ = false;
  baseline_velocity_x_ = 0.0;
  baseline_velocity_y_ = 0.0;
  estimated_error_x_counts_ = 0.0;
  estimated_error_y_counts_ = 0.0;
  initial_budget_x_counts_ = 0.0;
  initial_budget_y_counts_ = 0.0;
  main_budget_x_counts_ = 0.0;
  main_budget_y_counts_ = 0.0;
  tail_budget_x_counts_ = 0.0;
  tail_budget_y_counts_ = 0.0;
  capture_radius_counts_ = 0.0;
  latest_measurement_age_ms_ = 0.0;
  latest_processing_latency_ms_ = 0.0;
  packet_supports_geometry_ = false;
  magnet_capture_packet_ = false;
  magnet_center_pocket_active_ = false;
  previous_generated_x_ = 0.0;
  previous_generated_y_ = 0.0;
  previous_acceleration_x_ = 0.0;
  previous_acceleration_y_ = 0.0;
  last_overshoot_risk_ = 0.0;
}

bool MovementEngine::applyDeveloperSetting(std::uint8_t setting_id,
                                           double value) {
  DeveloperEngineTuning candidate = config_.developer;
  if (!setDeveloperEngineSetting(&candidate, setting_id, value)) return false;
  return applyDeveloperTuning(candidate);
}

bool MovementEngine::applyDeveloperTuning(
    const DeveloperEngineTuning& tuning) {
  if (!validateDeveloperEngineTuning(tuning)) return false;
  config_.developer = tuning;
  config_.magnet_spring_per_second = tuning.magnet_spring_per_second;
  config_.magnet_outward_damping = tuning.magnet_outward_damping;
  config_.magnet_center_pocket_fraction =
      tuning.magnet_center_pocket_fraction;
  return true;
}

bool MovementEngine::active() const {
  return auto_engine_.active() ||
         (time_initialized_ && dmr_engine_.active(logical_now_ms_));
}

std::size_t MovementEngine::lockedProfileIndex() const {
  return auto_engine_.active() ? auto_engine_.lockedProfileIndex()
                               : dmr_engine_.profileIndex();
}

void MovementEngine::observePhysicalButtons(std::uint32_t now_us,
    std::uint8_t buttons, const ProfileState& state) {
  if (!config_.dmr_hold_to_repeat) return;
  // Ingress precedes the timed update in the firmware loop. A stalled loop
  // must not enqueue a fresh generated press before update() detects the gap.
  if (time_initialized_ &&
      (now_us - last_update_us_) / 1000U > config_.maximum_catchup_ms) {
    dmr_engine_.reset();
    catchup_blocked_until_rearm_ = true;
    return;
  }
  if ((buttons & kButtonLeft) == 0) catchup_blocked_until_rearm_ = false;
  const auto now_ms = time_initialized_
      ? logical_now_ms_ + (now_us - last_update_us_) / 1000U : now_us / 1000U;
  dmr_engine_.observeRepeatInput(now_ms, buttons, state.profile(), state.index(),
      config_.engine_enabled && state.enabled() && !catchup_blocked_until_rearm_);
}

std::uint8_t MovementEngine::outputButtons(std::uint8_t physical,
    const ProfileState& state) const {
  if (config_.dmr_hold_to_repeat) {
    if (config_.engine_enabled && state.enabled() && state.profile().dmr_mode)
      return static_cast<std::uint8_t>((physical & ~kButtonLeft) |
          ((physical & kButtonLeft) ? syntheticButtons() : 0));
    return physical;
  }
  return static_cast<std::uint8_t>(physical | syntheticButtons());
}

std::uint8_t MovementEngine::syntheticButtons() const {
  return dmr_engine_.syntheticButtons();
}

void MovementEngine::updateVisualPacket(const VisualAssistPacketV1& packet,
                                        std::uint32_t now_ms,
                                        double vision_scale) {
  vision_scale = std::max(0.10, std::min(4.0, vision_scale));
  visual_scale_ = vision_scale;
  const bool supports_geometry = packet.protocol_version >= 2U;
  const bool track_changed = packet.track_id != visual_track_id_;
  const bool new_measurement =
      packet.measured_at_us != visual_measurement_us_;
  const bool previous_magnet_capture = magnet_capture_packet_;
  if (!packet.valid || !supports_geometry) {
    packet_supports_geometry_ = false;
    magnet_capture_packet_ = false;
    visual_track_id_ = 0U;
    intent_timer_active_ = false;
    magnet_center_pocket_active_ = false;
    latest_measurement_age_ms_ = 0.0;
    latest_processing_latency_ms_ = 0.0;
  } else {
    packet_supports_geometry_ = true;
    magnet_capture_packet_ = packet.magnet_capture;
    if (track_changed) {
      visual_track_id_ = packet.track_id;
      target_acquired_ms_ = now_ms;
      baseline_velocity_x_ = physical_velocity_x_per_ms_;
      baseline_velocity_y_ = physical_velocity_y_per_ms_;
      intent_timer_active_ = false;
      intent_aligned_since_ms_ = 0U;
      magnet_center_pocket_active_ = false;
      previous_generated_x_ = 0.0;
      previous_generated_y_ = 0.0;
      previous_acceleration_x_ = 0.0;
      previous_acceleration_y_ = 0.0;
    }
    if (new_measurement || track_changed) {
      visual_measurement_us_ = packet.measured_at_us;
      const double counts_per_norm =
          config_.visual_assist.counts_per_second_per_normalized_unit *
          vision_scale;
      const double incoming_x = packet.direction_x * counts_per_norm;
      const double incoming_y = packet.direction_y * counts_per_norm;
      const double incoming_capture =
          packet.capture_radius_norm * counts_per_norm;
      bool refresh_budget = true;
      if (!track_changed && capture_radius_counts_ > 0.0) {
        // Reconcile every same-track camera update with the Teensy's locally
        // advanced target reference. Replacing it wholesale outside capture
        // lets a 40--50 ms-old frame teleport the target behind the cursor,
        // which creates overshoot followed by a circular chase.
        const double innovation_x = incoming_x - estimated_error_x_counts_;
        const double innovation_y = incoming_y - estimated_error_y_counts_;
        const double innovation = std::hypot(innovation_x, innovation_y);
        const double locked_deadband_boost =
            magnet_center_pocket_active_ ? 1.75 : 1.0;
        const bool near_capture =
            packet.magnet_capture || previous_magnet_capture;
        const bool direction_reversal =
            incoming_x * estimated_error_x_counts_ +
                incoming_y * estimated_error_y_counts_ < 0.0;
        const double capture_deadband_scale = near_capture ? 1.0 : 0.35;
        const double reversal_deadband_boost =
            near_capture && direction_reversal ? 2.0 : 1.0;
        const double deadband = std::max(
            0.25, incoming_capture *
                      config_.magnet_measurement_deadband_fraction *
                      locked_deadband_boost * capture_deadband_scale *
                      reversal_deadband_boost);
        if (innovation <= deadband) {
          refresh_budget = false;
        } else {
          const double local_distance = std::hypot(
              estimated_error_x_counts_, estimated_error_y_counts_);
          // A camera frame can be 30--50 ms old. Near capture, an apparent
          // side reversal is therefore admitted gradually rather than
          // teleporting the local target behind the cursor and initiating a
          // left-right chase. Genuine target motion still catches up over
          // successive frames.
          const double capture_correction = direction_reversal && near_capture
              ? 0.12 : near_capture ? 0.45 : 0.75;
          const double local_correction = direction_reversal && near_capture
              ? 0.10 : near_capture ? 0.25 : 0.35;
          const double maximum_correction = std::max(
              incoming_capture * capture_correction,
              local_distance * local_correction);
          const double accepted_distance = std::min(
              innovation - deadband, maximum_correction);
          const double accepted = accepted_distance / innovation;
          estimated_error_x_counts_ += innovation_x * accepted;
          estimated_error_y_counts_ += innovation_y * accepted;
        }
      } else {
        estimated_error_x_counts_ = incoming_x;
        estimated_error_y_counts_ = incoming_y;
      }
      capture_radius_counts_ = incoming_capture;
      latest_measurement_age_ms_ = packet.measurement_age_ms;
      latest_processing_latency_ms_ = packet.processing_latency_ms;
      if (refresh_budget) {
        initial_budget_x_counts_ = std::abs(estimated_error_x_counts_);
        initial_budget_y_counts_ = std::abs(estimated_error_y_counts_);
        main_budget_x_counts_ = initial_budget_x_counts_;
        main_budget_y_counts_ = initial_budget_y_counts_;
        tail_budget_x_counts_ = initial_budget_x_counts_ *
                                config_.budget_tail_fraction;
        tail_budget_y_counts_ = initial_budget_y_counts_ *
                                config_.budget_tail_fraction;
      }
    }
    if (!packet.magnet_capture) {
      magnet_center_pocket_active_ = false;
    }
  }
  visual_fusion_.updatePacket(packet, now_ms);
}

void MovementEngine::invalidateVisualInput() {
  visual_fusion_.invalidate();
  packet_supports_geometry_ = false;
  magnet_capture_packet_ = false;
  visual_track_id_ = 0U;
  intent_timer_active_ = false;
  magnet_center_pocket_active_ = false;
  latest_measurement_age_ms_ = 0.0;
  latest_processing_latency_ms_ = 0.0;
}

MovementDelta MovementEngine::processTick(std::uint32_t now_ms,
                                          std::uint8_t physical_buttons,
                                          const ProfileState& state) {
  if (!config_.engine_enabled) {
    auto_engine_.reset();
    dmr_engine_.reset();
    visual_fusion_.reset();
    catchup_blocked_until_rearm_ = false;
    visual_magnet_requested_ = false;
    visual_magnet_active_ = false;
    pending_physical_x_ = 0.0;
    pending_physical_y_ = 0.0;
    return {};
  }

  const bool firing = (physical_buttons & kButtonLeft) != 0U;
  const bool aiming = (physical_buttons & kButtonRight) != 0U;
  const bool recoil_enabled = state.enabled();
  bool recoil_catchup_blocked = false;
  if (catchup_blocked_until_rearm_) {
    if (firing && (aiming || config_.dmr_hold_to_repeat)) {
      // A long scheduler gap must fail the recoil sequence closed, but it
      // must not also silence the independent UART/vision controller.
      recoil_catchup_blocked = true;
    } else {
      catchup_blocked_until_rearm_ = false;
    }
  }
  const double physical_x_this_tick = pending_physical_x_;
  const double physical_y_this_tick = pending_physical_y_;
  pending_physical_x_ = 0.0;
  pending_physical_y_ = 0.0;
  
  // Recoil is calculated first on every one-millisecond boundary. Its engine
  // is unchanged; calculating it first only lets UART account for movement
  // that is already being produced on this exact tick.
  MovementDelta recoil_delta{};
  if (!recoil_enabled || recoil_catchup_blocked) {
    auto_engine_.reset();
    dmr_engine_.reset();
  } else if (config_.dmr_hold_to_repeat && state.profile().dmr_mode) {
    auto_engine_.reset();
    recoil_delta = dmr_engine_.update(now_ms, physical_buttons, state.profile(), state.index(), true);
  } else if (auto_engine_.active()) {
    dmr_engine_.reset();
    if (firing && aiming) {
      recoil_delta = auto_engine_.tick();
    } else {
      auto_engine_.reset();
    }
  } else if (dmr_engine_.active(now_ms)) {
    // Like AUTO, an active DMR sequence owns its starting profile until the
    // sequence fully drains. A profile change affects only the next sequence.
    const auto& current_profile = state.profile();
    recoil_delta = dmr_engine_.update(
        now_ms, physical_buttons, current_profile, state.index(), true);
  } else {
    const auto& profile = state.profile();
    if (profile.dmr_mode) {
      recoil_delta = dmr_engine_.update(
          now_ms, physical_buttons, profile, state.index(), true);
    } else {
      dmr_engine_.reset();
      if (firing && aiming) {
        recoil_delta = auto_engine_.start(profile, state.index(), now_ms);
      }
    }
  }

  // Vision, organic motion and recoil are planned as one radial system. The
  // physical report itself is already queued in MouseAccumulator, so the
  // generated result below contains only the correction needed to turn raw
  // physical motion into accepted physical motion, plus UART and recoil.
  visual_magnet_requested_ = aiming;
  const std::uint8_t visual_buttons = aiming
      ? physical_buttons
      : static_cast<std::uint8_t>(physical_buttons & ~kButtonRight);
  MovementDelta requested_visual = visual_fusion_.tick(now_ms, visual_buttons);
  requested_visual.x *= visual_scale_;
  requested_visual.y *= visual_scale_;
  const auto visual_state = visual_fusion_.snapshot();
  const bool active_target = packet_supports_geometry_ &&
                             visual_state.has_packet && aiming;
  visual_magnet_active_ = active_target && !visual_suppressed_;

  if (!active_target || visual_suppressed_) {
    // No target means exact physical pass-through. A deliberate fast escape
    // uses the same rule and cannot be opposed by stale generated momentum.
    previous_generated_x_ = 0.0;
    previous_generated_y_ = 0.0;
    previous_acceleration_x_ = 0.0;
    previous_acceleration_y_ = 0.0;
    last_overshoot_risk_ = 0.0;
    magnet_center_pocket_active_ = false;
    if (!active_target) return recoil_delta;
    const double authority = config_.developer.escape_release_authority;
    const MovementDelta escape_adjustment{
        physical_x_this_tick * (authority - 1.0),
        physical_y_this_tick * (authority - 1.0)};
    estimated_error_x_counts_ -= physical_x_this_tick * authority +
                                 recoil_delta.x;
    estimated_error_y_counts_ -= physical_y_this_tick * authority +
                                 recoil_delta.y;
    return {recoil_delta.x + escape_adjustment.x,
            recoil_delta.y + escape_adjustment.y};
  }

  const double radial_distance = std::hypot(
      estimated_error_x_counts_, estimated_error_y_counts_);
  if (radial_distance <= 1e-9) {
    previous_generated_x_ = 0.0;
    previous_generated_y_ = 0.0;
    previous_acceleration_x_ = 0.0;
    previous_acceleration_y_ = 0.0;
    estimated_error_x_counts_ -= physical_x_this_tick + recoil_delta.x;
    estimated_error_y_counts_ -= physical_y_this_tick + recoil_delta.y;
    return recoil_delta;
  }

  const double unit_x = estimated_error_x_counts_ / radial_distance;
  const double unit_y = estimated_error_y_counts_ / radial_distance;
  const double physical_radial = physical_x_this_tick * unit_x +
                                 physical_y_this_tick * unit_y;
  const double recoil_radial = recoil_delta.x * unit_x +
                               recoil_delta.y * unit_y;
  const double requested_visual_radial = std::max(
      0.0, requested_visual.x * unit_x + requested_visual.y * unit_y);
  const double velocity_radial = physical_velocity_x_per_ms_ * unit_x +
                                 physical_velocity_y_per_ms_ * unit_y;

  const std::uint32_t target_age_ms = now_ms - target_acquired_ms_;
  if (target_age_ms < static_cast<std::uint32_t>(
                          std::ceil(config_.developer.observation_ms))) {
    estimated_error_x_counts_ -= physical_x_this_tick + recoil_delta.x;
    estimated_error_y_counts_ -= physical_y_this_tick + recoil_delta.y;
    return recoil_delta;
  }

  const double velocity_magnitude = std::hypot(
      physical_velocity_x_per_ms_, physical_velocity_y_per_ms_);
  const double alignment = velocity_magnitude > 1e-9
      ? (unit_x * physical_velocity_x_per_ms_ +
         unit_y * physical_velocity_y_per_ms_) / velocity_magnitude
      : 0.0;
  const double onset_change = std::hypot(
      physical_velocity_x_per_ms_ - baseline_velocity_x_,
      physical_velocity_y_per_ms_ - baseline_velocity_y_);
  const bool plausible_intent =
      target_age_ms >= config_.reaction_minimum_ms && alignment >= 0.70 &&
      (onset_change >= config_.intent_onset_velocity_per_ms ||
       target_age_ms >= config_.reaction_maximum_ms);
  if (!plausible_intent) {
    intent_timer_active_ = false;
    intent_aligned_since_ms_ = 0U;
  } else if (!intent_timer_active_) {
    intent_timer_active_ = true;
    intent_aligned_since_ms_ = now_ms;
  }
  const bool intent_confirmed = intent_timer_active_ &&
      now_ms - intent_aligned_since_ms_ >= config_.intent_confirmation_ms;
  const double reaction_progress = bounded(
      static_cast<double>(target_age_ms -
                          std::min(target_age_ms,
                                   config_.reaction_minimum_ms)) /
          std::max<std::uint32_t>(
              1U, config_.reaction_maximum_ms -
                      config_.reaction_minimum_ms),
      0.0, 1.0);
  const double intent_confidence = intent_confirmed
      ? smoothstep5(reaction_progress) : 0.0;

  // Fitts supplies only a bounded planning-horizon hint. It never drives the
  // pointer by itself. Flash-Hogan's minimum-jerk idea is used below only to
  // shape one-tick acceleration changes; every millisecond is replanned.
  const double target_width = std::max(1.0, capture_radius_counts_ * 2.0);
  const double difficulty = std::log2(1.0 + radial_distance / target_width);
  const double horizon_ms = bounded(
      config_.developer.prediction_minimum_ms +
          config_.developer.fitts_index_gain_ms * difficulty,
      config_.developer.prediction_minimum_ms,
      config_.developer.prediction_maximum_ms);
  // measurement_age_ms is measured at send time from capture start, so it
  // already contains processing_latency_ms. Adding the processing component
  // again makes a healthy 40--50 ms frame look nearly stale and can collapse
  // vision authority to its 20% reliability floor.
  const double packet_age_ms = std::max(0.0, latest_measurement_age_ms_);
  const double vision_reliability = bounded(
      1.0 - packet_age_ms /
                std::max(1.0, static_cast<double>(
                                  config_.visual_assist.stale_after_ms)),
      0.20, 1.0);
  const double predicted_organic_speed = std::max(
      0.0, velocity_radial) * intent_confidence;
  const double raw_closing_speed = std::max(
      0.0, predicted_organic_speed + recoil_radial +
               requested_visual_radial);
  const double stopping_distance = raw_closing_speed * raw_closing_speed /
      (2.0 * config_.developer.safe_deceleration_counts_per_ms2);
  const double latency_travel = predicted_organic_speed *
      std::min(horizon_ms, packet_age_ms + config_.developer.observation_ms);
  const double uncertainty = config_.developer.uncertainty_margin_counts +
      (1.0 - vision_reliability) * raw_closing_speed * horizon_ms * 0.25;
  const double base_pocket = std::max(
      0.75, capture_radius_counts_ *
                config_.developer.magnet_center_pocket_fraction);
  const double usable_distance = std::max(
      0.0, radial_distance - base_pocket);
  const double overshoot_risk = (stopping_distance + latency_travel +
                                 uncertainty) /
      std::max(0.50, usable_distance);
  const double risk_blend = smoothstep5(
      (overshoot_risk - config_.developer.risk_brake_start) /
      (config_.developer.risk_brake_full -
       config_.developer.risk_brake_start));
  last_overshoot_risk_ = overshoot_risk;

  // Prediction may only trim or strengthen capture geometry modestly. This
  // prevents one imperfect velocity estimate from making the field jump.
  const double prediction_limit =
      config_.developer.prediction_parameter_limit;
  const double pocket = base_pocket * (1.0 + prediction_limit * risk_blend);
  const double pocket_exit = pocket * config_.magnet_center_exit_multiplier;
  if (!magnet_center_pocket_active_ && radial_distance <= pocket) {
    magnet_center_pocket_active_ = true;
  } else if (magnet_center_pocket_active_ && radial_distance >= pocket_exit) {
    magnet_center_pocket_active_ = false;
  }

  double field_progress = 0.0;
  double magnet_goal = 0.0;
  double uart_weight = 1.0;
  if (magnet_capture_packet_ && capture_radius_counts_ > pocket) {
    field_progress = bounded(
        (capture_radius_counts_ - radial_distance) /
            (capture_radius_counts_ - pocket),
        0.0, 1.0);
    uart_weight = 1.0 - bounded(
        field_progress / config_.magnet_uart_overlap_fraction, 0.0, 1.0);
    constexpr double kPi = 3.14159265358979323846;
    // The travel bell still fades near its center, but capture retains a small
    // spring floor. Zeroing the field inside the pocket made the lock feel
    // slippery and allowed tiny detector changes to move the resting point.
    const double travel_bell = std::sin(kPi * field_progress);
    const double bell = magnet_center_pocket_active_
        ? std::max(config_.magnet_center_hold_fraction, travel_bell)
        : travel_bell;
    const double prediction_strength = 1.0 + prediction_limit *
        (0.50 - 1.50 * risk_blend);
    const double closing_damping = 1.0 /
        (1.0 + std::max(0.0, velocity_radial) /
                   config_.magnet_closing_velocity_scale);
    const double spring = radial_distance *
        (config_.developer.magnet_spring_per_second / 1000.0) * bell *
        closing_damping * prediction_strength;
    const double outward = std::max(0.0, -physical_radial);
    const double damping_scale = 1.0 + prediction_limit * risk_blend;
    const double firing_boost = firing ? 1.20 : 1.0;
    magnet_goal = std::min(
        config_.magnet_maximum_counts_per_tick * firing_boost,
        std::max(0.0, spring) + outward *
            config_.developer.magnet_outward_damping * damping_scale);
  } else {
    magnet_center_pocket_active_ = false;
  }

  // Keep approach brisk without weakening the distance-domain arrival brake.
  // LMB retains the previously established stronger-assistance behavior.
  const double transit_boost = firing ? 1.55 : 1.35;
  const double requested_transit = requested_visual_radial * uart_weight *
      transit_boost;
  // The laptop deliberately tapers its request near capture. Use geometry as
  // a second, receding-horizon demand so that taper cannot create a long slow
  // coast. This demand exists only outside capture; the magnetic field owns
  // the final approach and center.
  const double geometric_transit = radial_distance > capture_radius_counts_
      ? std::min(config_.visual_assist.maximum_counts_per_tick,
                 std::max(0.0, radial_distance - capture_radius_counts_) /
                     std::max(1.0, horizon_ms) * 0.55)
      : 0.0;
  const double transit_goal = std::max(requested_transit,
                                       geometric_transit);
  // Packet age already expands the prediction horizon, uncertainty margin and
  // stopping brake. Applying raw reliability here as another multiplier made
  // a healthy 40--50 ms camera pipeline run at only about half authority.
  // Prediction is intentionally allowed to tune strength only modestly.
  const double age_authority = 1.0 - prediction_limit *
      (1.0 - vision_reliability);
  const double vision_cap = std::max(magnet_goal, transit_goal) *
      config_.developer.maximum_vision_authority * age_authority;
  const double center_deadzone = std::max(
      0.35, pocket * config_.magnet_center_deadzone_fraction);
  const double stopping_pocket = magnet_center_pocket_active_
      ? center_deadzone : pocket;
  // A higher effective braking capability keeps full approach speed longer
  // and concentrates deceleration near arrival instead of producing a long,
  // slippery coast. The independent overshoot-risk brake remains active.
  const double effective_deceleration =
      config_.developer.safe_deceleration_counts_per_ms2 * 1.35;
  const double safe_speed = std::sqrt(
      std::max(0.0, 2.0 *
                        effective_deceleration *
                        std::max(0.0, radial_distance - stopping_pocket)));
  const double physical_toward = std::max(0.0, physical_radial);
  const double candidate_total = std::max(
      0.0, physical_toward + recoil_radial + vision_cap);
  // The stopping-speed curve is continuous, but its value can still exceed
  // the literal distance left during the final millisecond. Cap the combined
  // radial travel to the remaining distance so vision/organic fusion cannot
  // spend past the target and reverse on the next camera frame. Recoil is
  // applied afterward and remains intentionally immutable.
  const double remaining_travel = std::max(
      0.0, radial_distance - stopping_pocket);
  const double desired_total = std::min(
      candidate_total, std::min(safe_speed, remaining_travel));
  const double non_recoil_budget = std::max(
      0.0, desired_total - recoil_radial);

  // Physical movement has already been emitted as its own HID report. Never
  // send an opposite report to retroactively cancel toward-target organic
  // motion: even when the summed displacement is mathematically safe, the
  // host sees a visible forward/back swipe. Instead, organic and recoil spend
  // the shared arrival budget first and UART contributes only the shortfall.
  // Away-facing magnet pull remains a separate, bounded capture behavior.
  const double vision_budget = std::max(
      0.0, non_recoil_budget - physical_toward);
  const double accepted_vision = std::min(vision_cap, vision_budget);
  double target_generated_radial = accepted_vision;
  double target_generated_x = unit_x * target_generated_radial;
  double target_generated_y = unit_y * target_generated_radial;

  // VisualAssistFusion already applies the deliberately shallow 5 ms
  // Flash-Hogan-style rise. Do not integrate acceleration a second time here:
  // stacking two trajectory shapers turns a fast bell-shaped movement into a
  // long ease-in and makes every developer speed increase feel sluggish.
  // The receding-horizon budget above supplies the kinematic stopping shape;
  // this stage follows it directly so braking can also take effect immediately.
  double generated_x = target_generated_x;
  double generated_y = target_generated_y;
  double generated_radial = generated_x * unit_x + generated_y * unit_y;
  const double maximum_generated_radial = vision_budget;
  if (generated_radial > maximum_generated_radial) {
    const double correction = generated_radial - maximum_generated_radial;
    generated_x -= unit_x * correction;
    generated_y -= unit_y * correction;
    generated_radial = maximum_generated_radial;
  }
  // Target pull remains radial. Separately cancel a bounded share of physical
  // tangential motion inside capture; otherwise organic sideways motion can
  // endlessly orbit a target even though the radial controller is stable.
  generated_x = unit_x * generated_radial;
  generated_y = unit_y * generated_radial;
  if (magnet_center_pocket_active_ && field_progress > 0.0) {
    const double tangent_x = -unit_y;
    const double tangent_y = unit_x;
    const double physical_tangential =
        physical_x_this_tick * tangent_x + physical_y_this_tick * tangent_y;
    const double tangential_strength = config_.magnet_tangential_damping *
        field_progress;
    const double tangential_correction = bounded(
        -physical_tangential * tangential_strength,
        -config_.magnet_maximum_tangential_correction,
        config_.magnet_maximum_tangential_correction);
    generated_x += tangent_x * tangential_correction;
    generated_y += tangent_y * tangential_correction;
  }

  // Recoil is an immutable feed-forward contribution. It informs prediction,
  // but vision, magnet and organic damping may never subtract it on either
  // axis. This is applied last so every fusion path obeys the invariant.
  if (generated_x * recoil_delta.x < 0.0) generated_x = 0.0;
  if (generated_y * recoil_delta.y < 0.0) generated_y = 0.0;
  previous_acceleration_x_ = generated_x - previous_generated_x_;
  previous_acceleration_y_ = generated_y - previous_generated_y_;
  previous_generated_x_ = generated_x;
  previous_generated_y_ = generated_y;

  const double actual_x = physical_x_this_tick + recoil_delta.x + generated_x;
  const double actual_y = physical_y_this_tick + recoil_delta.y + generated_y;
  estimated_error_x_counts_ -= actual_x;
  estimated_error_y_counts_ -= actual_y;
  return {generated_x + recoil_delta.x,
          generated_y + recoil_delta.y};
}

}  // namespace proxy
