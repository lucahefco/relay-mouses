#include "dmr_recoil_engine.h"

#include <algorithm>
#include <cmath>

#include "mouse_report.h"

namespace proxy {
namespace {

constexpr std::uint32_t kTimingStream = 11U;
constexpr std::uint32_t kVerticalStream = 12U;
constexpr std::uint32_t kFluidityStream = 13U;
constexpr std::uint32_t kAssistDelayStream = 14U;
constexpr std::uint32_t kAssistDurationStream = 15U;

}  // namespace

DmrRecoilEngine::DmrRecoilEngine(DmrRecoilConfig config) : config_(config) {
  config_.strength_multiplier = std::max(0.0, config_.strength_multiplier);
  config_.correction_duration_ms =
      std::max<std::uint32_t>(1U, config_.correction_duration_ms);
  config_.queue_catchup_ms =
      std::max<std::uint32_t>(1U, config_.queue_catchup_ms);
  config_.maximum_queue_duration_ms = std::max(
      config_.queue_catchup_ms, config_.maximum_queue_duration_ms);
  config_.correction_rate_cps = std::max<std::uint32_t>(
      1U, std::min<std::uint32_t>(14U, config_.correction_rate_cps));
  if (config_.assist_maximum_delay_ms < config_.assist_minimum_delay_ms) {
    config_.assist_maximum_delay_ms = config_.assist_minimum_delay_ms;
  }
  if (config_.assist_maximum_press_ms < config_.assist_minimum_press_ms) {
    config_.assist_maximum_press_ms = config_.assist_minimum_press_ms;
  }
  reset();
}

MovementDelta DmrRecoilEngine::update(std::uint32_t now_ms,
                                      std::uint8_t physical_buttons,
                                      const Profile& profile,
                                      std::size_t profile_index,
                                      bool enabled) {
  if (config_.hold_to_repeat) {
    observeRepeatInput(now_ms, physical_buttons, profile, profile_index, enabled);
    if (correction_active_ && !distributor_.active()) planMovementChunk(now_ms);
    auto movement = distributor_.tick();
    // Preserve the horizontal model's 5 ms cadence independently of the faster
    // vertical planner. Changing its call frequency would alter its dynamics.
    if (correction_active_ && !repeat_horizontal_.active() &&
        (queued_vertical_ > 0 || distributor_.active()))
      repeat_horizontal_.start(fluidity_.plan(5U), 0, 5U);
    movement.x += repeat_horizontal_.tick().x;
    if (correction_active_ && !distributor_.active() &&
        !repeat_horizontal_.active() && queued_vertical_ <= 0) resetMovement();
    return movement;
  }
  if (!enabled) {
    reset();
    return {};
  }

  const bool aiming = (physical_buttons & kButtonRight) != 0U;
  const bool physical_fire = (physical_buttons & kButtonLeft) != 0U;
  if (!session_active_) {
    if (!profile.dmr_mode || !aiming) {
      return {};
    }
    startSession(now_ms, profile, profile_index);
  }

  const Profile& active_profile =
      locked_profile_valid_ ? locked_profile_ : profile;

  if (physical_fire && !previous_physical_fire_) {
    openAssistWindow(now_ms);
    queuePendingCorrection(now_ms);
  }
  previous_physical_fire_ = physical_fire;

  processSyntheticClick(now_ms, physical_fire);
  startNextCorrectionIfDue(now_ms, active_profile, profile_index_);

  if (correction_active_ && !distributor_.active()) {
    planMovementChunk(now_ms);
  }
  MovementDelta movement = distributor_.tick();

  if (correction_active_ && !distributor_.active() && queued_vertical_ <= 0 &&
      deadlineReached(now_ms, queue_deadline_ms_)) {
    resetMovement();
  }

  if (!aiming && !hasWork(now_ms)) {
    session_active_ = false;
    previous_physical_fire_ = false;
    resetMovement();
  }
  return movement;
}

// Called at ingress too: a down/up pair inside one output tick is retained.
void DmrRecoilEngine::observeRepeatInput(std::uint32_t now_ms,
    std::uint8_t buttons, const Profile& profile, std::size_t index, bool enabled) {
  if (!config_.hold_to_repeat) return;
  if (!enabled || !profile.dmr_mode) { reset(); return; }
  if (session_active_ && index != profile_index_) reset();
  const bool fire = (buttons & kButtonLeft) != 0;
  if (!fire) {
    previous_physical_fire_ = false;
    synthetic_button_down_ = false;
    synthetic_click_pending_ = false;
    if (!correction_active_) session_active_ = false;
    return;
  }
  if (!session_active_) startSession(now_ms, profile, index);
  if (synthetic_button_down_ && deadlineReached(now_ms, synthetic_release_due_ms_))
    synthetic_button_down_ = false;
  const bool first = !previous_physical_fire_;
  previous_physical_fire_ = true;
  if (!first && !deadlineReached(now_ms, synthetic_click_due_ms_)) return;
  // Rebase on a late service call; never replay a burst of missed clicks.
  if (first || now_ms - synthetic_click_due_ms_ > 10U) {
    repeat_phase_ms_ = now_ms;
    correction_interval_carry_ = 0;
  }
  synthetic_button_down_ = true;
  synthetic_release_due_ms_ = now_ms + assist_duration_random_.uniform(5, 9);
  queueShot(now_ms, profile, index);
  ++corrections_started_; // One correction at DOWN, never another at UP.
  repeat_phase_ms_ += nextCorrectionInterval();
  // Jitter absolute deadlines, not each interval: no accumulated rate drift.
  repeat_jitter_ms_ = assist_delay_random_.uniform(-2, 2);
  synthetic_click_due_ms_ = repeat_phase_ms_ + repeat_jitter_ms_;
  synthetic_click_pending_ = true;
}

void DmrRecoilEngine::reset() {
  session_active_ = false;
  locked_profile_ = {};
  locked_profile_valid_ = false;
  previous_physical_fire_ = false;
  resetMovement();
  resetAssist();
}

bool DmrRecoilEngine::active(std::uint32_t now_ms) const {
  return session_active_ || hasWork(now_ms);
}

std::uint8_t DmrRecoilEngine::syntheticButtons() const {
  return synthetic_button_down_ ? kButtonLeft : 0U;
}

DmrRecoilSnapshot DmrRecoilEngine::snapshot() const {
  const auto horizontal = fluidity_.snapshot();
  return {session_active_,
          correction_active_,
          synthetic_button_down_,
          synthetic_click_pending_ ? synthetic_click_due_ms_ : 0U,
          synthetic_button_down_ ? synthetic_release_due_ms_ : 0U,
          assist_window_active_ ? assist_window_expires_ms_ : 0U,
          pending_corrections_,
          queued_vertical_,
          static_cast<std::uint32_t>(valve_count_),
          rejected_corrections_,
          corrections_started_,
          horizontal.offset,
          timing_random_.state(),
          vertical_random_.state(),
          horizontal.random_state,
          assist_delay_random_.state(),
          assist_duration_random_.state()};
}

double DmrRecoilEngine::clamp(double value, double minimum, double maximum) {
  return std::max(minimum, std::min(maximum, value));
}

bool DmrRecoilEngine::deadlineReached(std::uint32_t now,
                                      std::uint32_t deadline) {
  return static_cast<std::int32_t>(now - deadline) >= 0;
}

std::uint32_t DmrRecoilEngine::elapsedUntil(std::uint32_t now,
                                            std::uint32_t deadline) {
  return deadlineReached(now, deadline) ? 0U : deadline - now;
}

void DmrRecoilEngine::startSession(std::uint32_t now_ms,
                                   const Profile& profile,
                                   std::size_t profile_index) {
  session_active_ = true;
  profile_index_ = profile_index;
  locked_profile_ = profile;
  locked_profile_valid_ = true;
  previous_physical_fire_ = false;
  ++sequence_;
  resetMovement();
  resetAssist();

  const auto seed_profile_index =
      static_cast<std::uint32_t>(profile_index);
  timing_random_.seed(deriveRandomSeed(config_.random_seed, kTimingStream,
                                       seed_profile_index, sequence_, now_ms));
  vertical_random_.seed(deriveRandomSeed(
      config_.random_seed, kVerticalStream, seed_profile_index, sequence_,
      now_ms));
  fluidity_.reset(deriveRandomSeed(config_.random_seed, kFluidityStream,
                                   seed_profile_index, sequence_, now_ms));
  assist_delay_random_.seed(deriveRandomSeed(
      config_.random_seed, kAssistDelayStream, seed_profile_index, sequence_,
      now_ms));
  assist_duration_random_.seed(deriveRandomSeed(
      config_.random_seed, kAssistDurationStream, seed_profile_index, sequence_,
      now_ms));
}

void DmrRecoilEngine::resetMovement() {
  correction_active_ = false;
  queued_vertical_ = 0;
  queue_start_ms_ = 0U;
  queue_deadline_ms_ = 0U;
  queue_error_carry_ = 0.0;
  current_velocity_ = 0.0;
  previous_movement_ = 0;
  queued_shot_count_ = 0U;
  distributor_.reset();
  repeat_horizontal_.reset();
}

void DmrRecoilEngine::resetAssist() {
  pending_corrections_ = 0U;
  next_correction_start_ms_ = 0U;
  next_correction_valid_ = false;
  const auto remainder = 1000U % config_.correction_rate_cps;
  correction_interval_carry_ =
      remainder == 0U ? 0U : config_.correction_rate_cps - remainder;
  valve_count_ = 0U;
  assist_window_active_ = false;
  assist_window_expires_ms_ = 0U;
  synthetic_click_pending_ = false;
  synthetic_click_due_ms_ = 0U;
  synthetic_press_duration_ms_ = 0U;
  synthetic_button_down_ = false;
  synthetic_release_due_ms_ = 0U;
  strength_translation_carry_ = 0.0;
  strength_translation_profile_valid_ = false;
}

void DmrRecoilEngine::openAssistWindow(std::uint32_t now_ms) {
  const auto delay_width = config_.assist_maximum_delay_ms -
                           config_.assist_minimum_delay_ms + 1U;
  const auto duration_width = config_.assist_maximum_press_ms -
                              config_.assist_minimum_press_ms + 1U;
  const auto delay = config_.assist_minimum_delay_ms +
                     assist_delay_random_.next() % delay_width;
  synthetic_press_duration_ms_ =
      config_.assist_minimum_press_ms +
      assist_duration_random_.next() % duration_width;
  assist_window_active_ = true;
  assist_window_expires_ms_ = now_ms + config_.assist_window_ms;
  synthetic_click_pending_ = true;
  synthetic_click_due_ms_ = now_ms + delay;
}

bool DmrRecoilEngine::queuePendingCorrection(std::uint32_t now_ms) {
  pruneValve(now_ms);
  if (valve_count_ >= config_.correction_rate_cps) {
    ++rejected_corrections_;
    return false;
  }
  valve_times_[valve_count_++] = now_ms;
  ++pending_corrections_;
  return true;
}

void DmrRecoilEngine::pruneValve(std::uint32_t now_ms) {
  std::size_t expired = 0U;
  while (expired < valve_count_ && now_ms - valve_times_[expired] >= 1000U) {
    ++expired;
  }
  if (expired == 0U) {
    return;
  }
  for (std::size_t i = expired; i < valve_count_; ++i) {
    valve_times_[i - expired] = valve_times_[i];
  }
  valve_count_ -= expired;
}

void DmrRecoilEngine::startNextCorrectionIfDue(
    std::uint32_t now_ms, const Profile& profile, std::size_t profile_index) {
  if (pending_corrections_ == 0U ||
      (next_correction_valid_ &&
       !deadlineReached(now_ms, next_correction_start_ms_))) {
    return;
  }
  queueShot(now_ms, profile, profile_index);
  --pending_corrections_;
  ++corrections_started_;
  next_correction_start_ms_ = now_ms + nextCorrectionInterval();
  next_correction_valid_ = true;
}

void DmrRecoilEngine::queueShot(std::uint32_t now_ms, const Profile& profile,
                                std::size_t profile_index) {
  if (!strength_translation_profile_valid_ ||
      strength_translation_profile_ != profile_index) {
    strength_translation_carry_ = 0.0;
    strength_translation_profile_ = profile_index;
    strength_translation_profile_valid_ = true;
  }
  const double translated = std::max(0.0, profile.dmr_strength) * 2.0 *
                                config_.strength_multiplier +
                            strength_translation_carry_;
  const auto target = std::max<std::int32_t>(
      0, static_cast<std::int32_t>(std::floor(translated + 0.5)));
  strength_translation_carry_ = translated - target;

  if (!correction_active_) {
    correction_active_ = true;
    queue_start_ms_ = now_ms;
    queue_deadline_ms_ = now_ms + config_.correction_duration_ms;
    queue_error_carry_ = 0.0;
    current_velocity_ =
        static_cast<double>(target) / config_.correction_duration_ms;
    previous_movement_ = static_cast<std::int32_t>(
        std::floor(current_velocity_ * 5.0 + 0.5));
    queued_shot_count_ = 1U;
  } else {
    ++queued_shot_count_;
    auto maximum_deadline =
        queue_start_ms_ + config_.maximum_queue_duration_ms;
    if (elapsedUntil(now_ms, maximum_deadline) < config_.queue_catchup_ms) {
      queue_start_ms_ = now_ms;
      maximum_deadline = now_ms + config_.maximum_queue_duration_ms;
    }
    const auto catchup_deadline = now_ms + config_.queue_catchup_ms;
    if (deadlineReached(catchup_deadline, queue_deadline_ms_)) {
      queue_deadline_ms_ = catchup_deadline;
    }
    if (deadlineReached(queue_deadline_ms_, maximum_deadline)) {
      queue_deadline_ms_ = maximum_deadline;
    }
  }
  queued_vertical_ += target;
}

void DmrRecoilEngine::processSyntheticClick(std::uint32_t now_ms,
                                            bool physical_fire) {
  if (synthetic_button_down_ &&
      deadlineReached(now_ms, synthetic_release_due_ms_)) {
    synthetic_button_down_ = false;
    synthetic_release_due_ms_ = 0U;
    queuePendingCorrection(now_ms);
  }

  if (assist_window_active_ &&
      deadlineReached(now_ms, assist_window_expires_ms_ + 1U)) {
    assist_window_active_ = false;
    synthetic_click_pending_ = false;
  }
  if (!synthetic_click_pending_ ||
      !deadlineReached(now_ms, synthetic_click_due_ms_)) {
    return;
  }
  synthetic_click_pending_ = false;
  if (physical_fire || synthetic_button_down_) {
    return;
  }
  synthetic_button_down_ = true;
  synthetic_release_due_ms_ = now_ms + synthetic_press_duration_ms_;
}

std::uint32_t DmrRecoilEngine::nextCorrectionInterval() {
  auto interval = 1000U / config_.correction_rate_cps;
  const auto remainder = 1000U - interval * config_.correction_rate_cps;
  correction_interval_carry_ += remainder;
  if (correction_interval_carry_ >= config_.correction_rate_cps) {
    ++interval;
    correction_interval_carry_ -= config_.correction_rate_cps;
  }
  return interval;
}

std::uint32_t DmrRecoilEngine::nextQueueDelay() {
  if (config_.hold_to_repeat) return 2U;
  const auto roll = timing_random_.uniform(1, 100);
  return roll <= 3 ? 3U : (roll <= 21 ? 4U : (roll <= 96 ? 5U : 6U));
}

void DmrRecoilEngine::planMovementChunk(std::uint32_t now_ms) {
  if (config_.hold_to_repeat) {
    const auto remaining = std::max<std::uint32_t>(1U, elapsedUntil(now_ms, queue_deadline_ms_));
    const auto duration = std::min<std::uint32_t>(2U, remaining);
    const auto amount = std::min(queued_vertical_, static_cast<std::int32_t>(
        std::ceil(static_cast<double>(queued_vertical_) * duration / remaining)));
    queued_vertical_ -= amount;
    distributor_.start(0, amount, duration);
    return;
  }
  auto remaining_time = elapsedUntil(now_ms, queue_deadline_ms_);
  const auto update_delay = nextQueueDelay();
  std::int32_t vertical_movement = 0;

  if (queued_vertical_ <= 0) {
    current_velocity_ *= 0.75;
    previous_movement_ = 0;
  } else {
    const bool overloaded = queued_shot_count_ > 1U;
    const std::int32_t maximum_change = overloaded ? 2 : 1;
    const std::int32_t maximum_controlled =
        std::max<std::int32_t>(1, previous_movement_ + maximum_change);
    if (remaining_time <= update_delay &&
        queued_vertical_ > maximum_controlled) {
      const auto catchup_steps = static_cast<std::uint32_t>(std::ceil(
          static_cast<double>(queued_vertical_) / maximum_controlled));
      queue_deadline_ms_ = now_ms + catchup_steps * update_delay;
      remaining_time = elapsedUntil(now_ms, queue_deadline_ms_);
    }

    const auto scheduling_time = std::max(update_delay, remaining_time);
    const auto remaining_steps = std::max<std::uint32_t>(
        1U, static_cast<std::uint32_t>(std::ceil(
                static_cast<double>(scheduling_time) / update_delay)));
    const double deadline_velocity =
        static_cast<double>(queued_vertical_) / scheduling_time;
    const double velocity_blend = overloaded ? 0.58 : 0.38;
    current_velocity_ +=
        (deadline_velocity - current_velocity_) * velocity_blend;
    const double trajectory = current_velocity_ * update_delay;
    const double scheduled =
        static_cast<double>(queued_vertical_) / remaining_steps;
    const double schedule_blend = overloaded ? 0.75 : 0.60;
    const double ideal =
        trajectory + (scheduled - trajectory) * schedule_blend;
    const double noise_scale =
        std::min(0.75, std::max(0.25, scheduled * 0.10));
    const double noise =
        vertical_random_.uniform(-100, 100) * noise_scale / 100.0;
    const double continuous = ideal + queue_error_carry_ + noise;

    if (remaining_time <= update_delay &&
        queued_vertical_ <= maximum_controlled) {
      vertical_movement = queued_vertical_;
      queue_error_carry_ = 0.0;
    } else {
      const auto maximum_scheduled = std::max<std::int32_t>(
          1, static_cast<std::int32_t>(std::ceil(scheduled)));
      const auto upper = std::min(
          queued_vertical_, std::min(maximum_controlled, maximum_scheduled));
      const auto minimum = std::min(
          queued_vertical_,
          std::min(std::max<std::int32_t>(
                       1, previous_movement_ - maximum_change),
                   upper));
      vertical_movement =
          static_cast<std::int32_t>(std::floor(continuous + 0.5));
      vertical_movement =
          std::max(minimum, std::min(upper, vertical_movement));
      queue_error_carry_ =
          clamp(ideal + queue_error_carry_ - vertical_movement, -2.0, 2.0);
    }
    previous_movement_ = vertical_movement;
  }

  const auto horizontal_movement = fluidity_.plan(update_delay);
  queued_vertical_ -= vertical_movement;
  distributor_.start(horizontal_movement, vertical_movement, update_delay);
}

bool DmrRecoilEngine::hasWork(std::uint32_t now_ms) const {
  const bool window_active =
      assist_window_active_ &&
      !deadlineReached(now_ms, assist_window_expires_ms_ + 1U);
  return correction_active_ || distributor_.active() ||
         pending_corrections_ > 0U || window_active ||
         synthetic_click_pending_ || synthetic_button_down_;
}

}  // namespace proxy
