#pragma once

#include <cstddef>
#include <cstdint>

#include "chunk_distributor.h"
#include "horizontal_fluidity.h"
#include "profile_database.h"
#include "random_stream.h"

namespace proxy {

struct DmrRecoilConfig {
  double strength_multiplier = 1.0;
  std::uint32_t correction_duration_ms = 50;
  std::uint32_t queue_catchup_ms = 25;
  std::uint32_t maximum_queue_duration_ms = 75;
  std::uint32_t correction_rate_cps = 14;
  std::uint32_t assist_window_ms = 125;
  std::uint32_t assist_minimum_delay_ms = 100;
  std::uint32_t assist_maximum_delay_ms = 125;
  std::uint32_t assist_minimum_press_ms = 5;
  std::uint32_t assist_maximum_press_ms = 10;
  std::uint32_t random_seed = 0xD4A5E33U;
  bool hold_to_repeat = false;
};

struct DmrRecoilSnapshot {
  bool session_active = false;
  bool correction_active = false;
  bool synthetic_button_down = false;
  std::uint32_t synthetic_click_due_ms = 0;
  std::uint32_t synthetic_release_due_ms = 0;
  std::uint32_t assist_window_expires_ms = 0;
  std::uint32_t pending_corrections = 0;
  std::int32_t queued_vertical = 0;
  std::uint32_t accepted_in_valve = 0;
  std::uint32_t rejected_corrections = 0;
  std::uint32_t corrections_started = 0;
  std::int32_t horizontal_fluidity_offset = 0;
  std::uint32_t timing_random_state = 0;
  std::uint32_t vertical_random_state = 0;
  std::uint32_t fluidity_random_state = 0;
  std::uint32_t assist_delay_random_state = 0;
  std::uint32_t assist_duration_random_state = 0;
};

class DmrRecoilEngine {
 public:
  explicit DmrRecoilEngine(DmrRecoilConfig config = {});

  MovementDelta update(std::uint32_t now_ms, std::uint8_t physical_buttons,
                       const Profile& profile, std::size_t profile_index,
                       bool enabled);
  void reset();
  void observeRepeatInput(std::uint32_t now_ms, std::uint8_t buttons,
                          const Profile& profile, std::size_t index, bool enabled);

  bool active(std::uint32_t now_ms) const;
  std::uint8_t syntheticButtons() const;
  std::size_t profileIndex() const { return profile_index_; }
  DmrRecoilSnapshot snapshot() const;

 private:
  static double clamp(double value, double minimum, double maximum);
  static bool deadlineReached(std::uint32_t now, std::uint32_t deadline);
  static std::uint32_t elapsedUntil(std::uint32_t now,
                                    std::uint32_t deadline);

  void startSession(std::uint32_t now_ms, const Profile& profile,
                    std::size_t profile_index);
  void resetMovement();
  void resetAssist();
  void openAssistWindow(std::uint32_t now_ms);
  bool queuePendingCorrection(std::uint32_t now_ms);
  void pruneValve(std::uint32_t now_ms);
  void startNextCorrectionIfDue(std::uint32_t now_ms,
                                const Profile& profile,
                                std::size_t profile_index);
  void queueShot(std::uint32_t now_ms, const Profile& profile,
                 std::size_t profile_index);
  void processSyntheticClick(std::uint32_t now_ms, bool physical_fire);
  std::uint32_t nextCorrectionInterval();
  std::uint32_t nextQueueDelay();
  void planMovementChunk(std::uint32_t now_ms);
  bool hasWork(std::uint32_t now_ms) const;

  DmrRecoilConfig config_;
  bool session_active_ = false;
  std::size_t profile_index_ = 0;
  Profile locked_profile_{};
  bool locked_profile_valid_ = false;
  std::uint32_t sequence_ = 0;
  bool previous_physical_fire_ = false;
  std::uint32_t repeat_phase_ms_ = 0;
  std::int32_t repeat_jitter_ms_ = 0;

  bool correction_active_ = false;
  std::int32_t queued_vertical_ = 0;
  std::uint32_t queue_start_ms_ = 0;
  std::uint32_t queue_deadline_ms_ = 0;
  double queue_error_carry_ = 0.0;
  double current_velocity_ = 0.0;
  std::int32_t previous_movement_ = 0;
  std::uint32_t queued_shot_count_ = 0;
  double strength_translation_carry_ = 0.0;
  std::size_t strength_translation_profile_ = 0;
  bool strength_translation_profile_valid_ = false;

  std::uint32_t pending_corrections_ = 0;
  std::uint32_t next_correction_start_ms_ = 0;
  bool next_correction_valid_ = false;
  std::uint32_t correction_interval_carry_ = 0;
  std::uint32_t valve_times_[14]{};
  std::size_t valve_count_ = 0;
  std::uint32_t rejected_corrections_ = 0;
  std::uint32_t corrections_started_ = 0;

  bool assist_window_active_ = false;
  std::uint32_t assist_window_expires_ms_ = 0;
  bool synthetic_click_pending_ = false;
  std::uint32_t synthetic_click_due_ms_ = 0;
  std::uint32_t synthetic_press_duration_ms_ = 0;
  bool synthetic_button_down_ = false;
  std::uint32_t synthetic_release_due_ms_ = 0;

  RandomStream timing_random_;
  RandomStream vertical_random_;
  RandomStream assist_delay_random_{1U, 16807U};
  RandomStream assist_duration_random_{1U, 48271U};
  HorizontalFluidity fluidity_;
  ChunkDistributor distributor_;
  ChunkDistributor repeat_horizontal_;
};

}  // namespace proxy
