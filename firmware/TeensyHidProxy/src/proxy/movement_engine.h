#pragma once

#include <cstddef>
#include <cstdint>

#include "auto_recoil_engine.h"
#include "dmr_recoil_engine.h"
#include "mouse_report.h"
#include "profile_state.h"
#include "visual_assist_fusion.h"

namespace proxy {

enum class DeveloperEngineSetting : std::uint8_t {
  kObservationMs = 1U,
  kPredictionMinimumMs = 2U,
  kPredictionMaximumMs = 3U,
  kFittsIndexGainMs = 4U,
  kSafeDeceleration = 5U,
  kMaximumAcceleration = 6U,
  kMaximumJerk = 7U,
  kMinimumOrganicAuthority = 8U,
  kMaximumVisionAuthority = 9U,
  kRiskBrakeStart = 10U,
  kRiskBrakeFull = 11U,
  kUncertaintyMarginCounts = 12U,
  kMagnetSpringPerSecond = 13U,
  kMagnetOutwardDamping = 14U,
  kMagnetCenterPocketFraction = 15U,
  kPredictionParameterLimit = 16U,
  kEscapeReleaseAuthority = 17U,
};

struct DeveloperEngineTuning {
  double observation_ms = 2.0;
  double prediction_minimum_ms = 8.0;
  double prediction_maximum_ms = 24.0;
  double fitts_index_gain_ms = 3.0;
  double safe_deceleration_counts_per_ms2 = 1.05;
  double maximum_acceleration_counts_per_ms2 = 1.60;
  double maximum_jerk_counts_per_ms3 = 0.70;
  double minimum_organic_authority = 0.10;
  double maximum_vision_authority = 1.00;
  double risk_brake_start = 0.38;
  double risk_brake_full = 0.80;
  double uncertainty_margin_counts = 3.00;
  double magnet_spring_per_second = 22.0;
  double magnet_outward_damping = 0.95;
  double magnet_center_pocket_fraction = 0.24;
  double prediction_parameter_limit = 0.10;
  double escape_release_authority = 1.00;
};

bool validateDeveloperEngineTuning(const DeveloperEngineTuning& tuning);
bool setDeveloperEngineSetting(DeveloperEngineTuning* tuning,
                               std::uint8_t setting_id, double value);
double developerEngineSettingValue(const DeveloperEngineTuning& tuning,
                                   std::uint8_t setting_id);

struct MovementConfig {
  double vertical_strength_multiplier = 1.0;
  double horizontal_strength_multiplier = 1.0;
  std::uint32_t base_delay_ms = 7;
  bool engine_enabled = true;
  double dmr_strength_multiplier = 1.0;
  std::uint32_t random_seed = 0x6D4F5645U;
  std::uint32_t maximum_catchup_ms = 64;
  VisualAssistFusionConfig visual_assist{};
  double budget_soft_brake_fraction = 0.12;
  double budget_tail_fraction = 0.15;
  double budget_tail_power = 0.20;
  std::uint32_t reaction_minimum_ms = 30U;
  std::uint32_t reaction_maximum_ms = 140U;
  std::uint32_t intent_confirmation_ms = 15U;
  double intent_onset_velocity_per_ms = 0.25;
  double outer_natural_additive_fraction = 0.45;
  std::uint32_t arrival_prediction_ms = 18U;
  double magnet_spring_per_second = 22.0;
  double magnet_maximum_counts_per_tick = 0.85;
  double magnet_outward_damping = 0.75;
  double magnet_center_pocket_fraction = 0.20;
  double magnet_center_exit_multiplier = 2.20;
  double magnet_uart_overlap_fraction = 0.12;
  double magnet_measurement_deadband_fraction = 0.18;
  double magnet_closing_velocity_scale = 1.25;
  double magnet_center_hold_fraction = 0.05;
  double magnet_center_damping_floor = 0.94;
  double magnet_center_deadzone_fraction = 0.55;
  double magnet_tangential_damping = 0.90;
  double magnet_maximum_tangential_correction = 1.00;
  DeveloperEngineTuning developer{};
  bool dmr_hold_to_repeat = false;
};

class MovementEngine {
 public:
  explicit MovementEngine(MovementConfig config = {});

  MovementDelta update(std::uint32_t now_us, std::uint8_t physical_buttons,
                       const ProfileState& state);
  void reset();

  bool active() const;
  std::size_t lockedProfileIndex() const;
  std::uint8_t syntheticButtons() const;
  void observePhysicalButtons(std::uint32_t now_us, std::uint8_t buttons, const ProfileState& state);
  std::uint8_t outputButtons(std::uint8_t physical, const ProfileState& state) const;
  AutoRecoilSnapshot autoSnapshot() const { return auto_engine_.snapshot(); }
  DmrRecoilSnapshot dmrSnapshot() const { return dmr_engine_.snapshot(); }
  VisualAssistFusionSnapshot visualSnapshot() const {
    return visual_fusion_.snapshot();
  }
  void updateVisualPacket(const VisualAssistPacketV1& packet,
                          std::uint32_t now_ms,
                          double vision_scale = 1.0);
  void invalidateVisualInput();
  void setVisualSuppressed(bool suppressed) { visual_suppressed_ = suppressed; }
  void setPhysicalVelocity(double x_per_ms, double y_per_ms) {
    physical_velocity_x_per_ms_ = x_per_ms;
    physical_velocity_y_per_ms_ = y_per_ms;
  }
  void observePhysicalMovement(double x, double y) {
    pending_physical_x_ += x;
    pending_physical_y_ += y;
  }
  bool visualMagnetActive() const { return visual_magnet_active_; }
  bool visualMagnetRequested() const { return visual_magnet_requested_; }
  bool applyDeveloperSetting(std::uint8_t setting_id, double value);
  bool applyDeveloperTuning(const DeveloperEngineTuning& tuning);
  const DeveloperEngineTuning& developerTuning() const {
    return config_.developer;
  }

 private:
  MovementDelta processTick(std::uint32_t now_ms,
                            std::uint8_t physical_buttons,
                            const ProfileState& state);

  MovementConfig config_;
  AutoRecoilEngine auto_engine_;
  DmrRecoilEngine dmr_engine_;
  VisualAssistFusion visual_fusion_;
  std::uint32_t last_update_us_ = 0;
  std::uint32_t logical_now_ms_ = 0;
  bool time_initialized_ = false;
  bool catchup_blocked_until_rearm_ = false;
  bool visual_suppressed_ = false;
  double visual_scale_ = 1.0;
  bool visual_magnet_requested_ = false;
  bool visual_magnet_active_ = false;
  double physical_velocity_x_per_ms_ = 0.0;
  double physical_velocity_y_per_ms_ = 0.0;
  double pending_physical_x_ = 0.0;
  double pending_physical_y_ = 0.0;
  std::uint64_t visual_measurement_us_ = 0U;
  std::uint64_t visual_track_id_ = 0U;
  std::uint32_t target_acquired_ms_ = 0U;
  std::uint32_t intent_aligned_since_ms_ = 0U;
  bool intent_timer_active_ = false;
  double baseline_velocity_x_ = 0.0;
  double baseline_velocity_y_ = 0.0;
  double estimated_error_x_counts_ = 0.0;
  double estimated_error_y_counts_ = 0.0;
  double initial_budget_x_counts_ = 0.0;
  double initial_budget_y_counts_ = 0.0;
  double main_budget_x_counts_ = 0.0;
  double main_budget_y_counts_ = 0.0;
  double tail_budget_x_counts_ = 0.0;
  double tail_budget_y_counts_ = 0.0;
  double capture_radius_counts_ = 0.0;
  double latest_measurement_age_ms_ = 0.0;
  double latest_processing_latency_ms_ = 0.0;
  bool packet_supports_geometry_ = false;
  bool magnet_capture_packet_ = false;
  bool magnet_center_pocket_active_ = false;
  double previous_generated_x_ = 0.0;
  double previous_generated_y_ = 0.0;
  double previous_acceleration_x_ = 0.0;
  double previous_acceleration_y_ = 0.0;
  double last_overshoot_risk_ = 0.0;
};

}  // namespace proxy
