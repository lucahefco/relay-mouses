#include "visual_assist_fusion.h"

#include <algorithm>
#include <cmath>

namespace proxy {

VisualAssistFusion::VisualAssistFusion(VisualAssistFusionConfig config)
    : config_(config), delay_random_(config.delay_random_seed) {
  config_.stale_after_ms =
      std::max<std::uint32_t>(1U, config_.stale_after_ms);
  if (config_.smoothing_retention >= 0.0) {
    config_.smoothing_retention =
        clamp(config_.smoothing_retention, 0.0, 0.999999);
  }
  config_.attack_duration_ms =
      std::max<std::uint32_t>(1U, config_.attack_duration_ms);
  config_.release_duration_ms =
      std::max<std::uint32_t>(1U, config_.release_duration_ms);
  config_.backlog_attack_duration_ms = std::max<std::uint32_t>(
      1U, std::min(config_.attack_duration_ms,
                   config_.backlog_attack_duration_ms));
  config_.maximum_measurement_hold_ms =
      std::max<std::uint32_t>(1U, config_.maximum_measurement_hold_ms);
  config_.minimum_confidence =
      clamp(config_.minimum_confidence, 0.0, 1.0);
  config_.counts_per_second_per_normalized_unit = std::max(
      0.0, config_.counts_per_second_per_normalized_unit);
  config_.maximum_counts_per_tick =
      std::max(0.0, config_.maximum_counts_per_tick);
  if (config_.maximum_delay_ms < config_.minimum_delay_ms) {
    config_.maximum_delay_ms = config_.minimum_delay_ms;
  }
}

void VisualAssistFusion::updatePacket(const VisualAssistPacketV1& packet,
                                      std::uint32_t received_at_ms) {
  // A valid=false packet is an explicit stop command. Do not allow an older
  // accepted vector to survive its arrival or pass through the delay queue.
  if (!packet.valid || !std::isfinite(packet.measurement_age_ms) ||
      packet.measurement_age_ms >= config_.stale_after_ms) {
    invalidate();
    return;
  }

  const auto age_ms = static_cast<std::uint32_t>(
      std::ceil(std::max(0.0, packet.measurement_age_ms)));
  const auto remaining_ms =
      std::max<std::uint32_t>(1U, config_.stale_after_ms - age_ms);
  const auto delay_width =
      config_.maximum_delay_ms - config_.minimum_delay_ms + 1U;
  const auto delay_ms = config_.minimum_delay_ms +
                        delay_random_.next() % delay_width;
  const bool new_measurement =
      packet.measured_at_us != measurement_timestamp_us_;
  if (new_measurement) {
    measurement_timestamp_us_ = packet.measured_at_us;
    measurement_deadline_ms_ =
        received_at_ms + config_.maximum_measurement_hold_ms;
  } else if (pending_count_ > 0U ||
             (has_packet_ && packet.track_id == packet_.track_id)) {
    // The laptop intentionally retransmits its newest camera result between
    // inference frames. A retransmission proves the link is alive, but it is
    // not a new observation and must not restart the randomized movement
    // delay. Otherwise 1 kHz repeats continually replace a 5..55 ms pending
    // packet and vision movement can be starved while firing still works.
    return;
  }
  if (deadlineReached(received_at_ms, measurement_deadline_ms_)) {
    return;
  }
  const std::uint32_t stale_deadline = received_at_ms + remaining_ms;
  const std::uint32_t expires_at =
      deadlineReached(stale_deadline, measurement_deadline_ms_)
          ? measurement_deadline_ms_
          : stale_deadline;

  // Receding-horizon control: a newer observation replaces every unfinished
  // delayed observation. Never replay an old route after the target changes.
  delayed_packets_dropped_ += pending_count_;
  pending_count_ = 0U;
  pending_[pending_count_++] =
      {packet, received_at_ms + delay_ms, expires_at};
}

MovementDelta VisualAssistFusion::tick(std::uint32_t now_ms,
                                       std::uint8_t physical_buttons) {
  activateDuePacket(now_ms);
  if (!has_packet_) {
    return {};
  }
  if (deadlineReached(now_ms, expires_at_ms_)) {
    packet_ = {};
    has_packet_ = false;
    expires_at_ms_ = 0U;
    clearMotionState();
    return {};
  }

  const bool aiming = (physical_buttons & kButtonRight) != 0U;
  if (!aiming || packet_.confidence < config_.minimum_confidence) {
    // Keep a still-fresh packet so re-aiming does not needlessly wait for the
    // next UART frame, but do not retain velocity momentum while gated.
    contributing_ = false;
    smooth_x_ = 0.0;
    smooth_y_ = 0.0;
    response_start_x_ = 0.0;
    response_start_y_ = 0.0;
    response_target_x_ = packet_.requested_velocity_x_norm_per_s;
    response_target_y_ = packet_.requested_velocity_y_norm_per_s;
    response_elapsed_ms_ = 0U;
    response_duration_ms_ = config_.attack_duration_ms;
    return {};
  }

  if (config_.smoothing_retention >= 0.0) {
    smooth_x_ = smooth_x_ * config_.smoothing_retention +
                packet_.requested_velocity_x_norm_per_s *
                    (1.0 - config_.smoothing_retention);
    smooth_y_ = smooth_y_ * config_.smoothing_retention +
                packet_.requested_velocity_y_norm_per_s *
                    (1.0 - config_.smoothing_retention);
  } else {
    advanceResponse();
  }

  constexpr double kTickSeconds = 0.001;  // MovementEngine calls at 1 kHz.
  const double scale =
      config_.counts_per_second_per_normalized_unit * kTickSeconds;
  MovementDelta movement{
      clamp(smooth_x_ * scale, -config_.maximum_counts_per_tick,
            config_.maximum_counts_per_tick),
      clamp(smooth_y_ * scale, -config_.maximum_counts_per_tick,
            config_.maximum_counts_per_tick)};
  contributing_ = movement.x != 0.0 || movement.y != 0.0;
  return movement;
}

void VisualAssistFusion::invalidate() {
  packet_ = {};
  has_packet_ = false;
  expires_at_ms_ = 0U;
  pending_count_ = 0U;
  measurement_timestamp_us_ = 0U;
  measurement_deadline_ms_ = 0U;
  clearMotionState();
}

void VisualAssistFusion::reset() {
  delayed_packets_dropped_ = 0U;
  invalidate();
}

VisualAssistFusionSnapshot VisualAssistFusion::snapshot() const {
  return {has_packet_,
          contributing_,
          packet_.sequence,
          packet_.track_id,
          expires_at_ms_,
          static_cast<std::uint32_t>(pending_count_),
          delayed_packets_dropped_,
          packet_.requested_velocity_x_norm_per_s,
          packet_.requested_velocity_y_norm_per_s,
          smooth_x_,
          smooth_y_,
          packet_.requested_strength,
          packet_.confidence};
}

double VisualAssistFusion::clamp(double value, double minimum,
                                 double maximum) {
  return std::max(minimum, std::min(maximum, value));
}

bool VisualAssistFusion::deadlineReached(std::uint32_t now,
                                         std::uint32_t deadline) {
  return static_cast<std::int32_t>(now - deadline) >= 0;
}

bool VisualAssistFusion::sequenceIsNewer(std::uint32_t candidate,
                                         std::uint32_t reference) {
  return static_cast<std::int32_t>(candidate - reference) > 0;
}

void VisualAssistFusion::activateDuePacket(std::uint32_t now_ms) {
  bool found = false;
  bool multiple_due = false;
  PendingPacket newest{};

  std::size_t index = 0U;
  while (index < pending_count_) {
    const auto candidate = pending_[index];
    if (deadlineReached(now_ms, candidate.expires_at_ms)) {
      removePending(index);
      ++delayed_packets_dropped_;
      continue;
    }
    if (!deadlineReached(now_ms, candidate.activate_at_ms)) {
      ++index;
      continue;
    }

    if ((!has_packet_ ||
         sequenceIsNewer(candidate.packet.sequence, packet_.sequence)) &&
        (!found || sequenceIsNewer(candidate.packet.sequence,
                                   newest.packet.sequence))) {
      newest = candidate;
      multiple_due = found;
      found = true;
    }
    removePending(index);
  }

  if (!found) {
    return;
  }
  const bool had_packet = has_packet_;
  const bool track_changed =
      had_packet && newest.packet.track_id != packet_.track_id;
  const bool unfinished_response =
      had_packet && response_elapsed_ms_ < response_duration_ms_;
  packet_ = newest.packet;  // Preserve every V1 field without renaming.
  expires_at_ms_ = newest.expires_at_ms;
  has_packet_ = true;
  if (track_changed) {
    smooth_x_ = 0.0;
    smooth_y_ = 0.0;
  }
  beginResponse(had_packet && !track_changed &&
                (multiple_due || unfinished_response));
}

void VisualAssistFusion::beginResponse(bool backlog) {
  response_start_x_ = smooth_x_;
  response_start_y_ = smooth_y_;
  response_target_x_ = packet_.requested_velocity_x_norm_per_s;
  response_target_y_ = packet_.requested_velocity_y_norm_per_s;
  response_elapsed_ms_ = 0U;

  const double old_magnitude =
      std::abs(response_start_x_) + std::abs(response_start_y_);
  const double new_magnitude =
      std::abs(response_target_x_) + std::abs(response_target_y_);
  if (new_magnitude < old_magnitude) {
    response_duration_ms_ = config_.release_duration_ms;
  } else if (backlog) {
    response_duration_ms_ = config_.backlog_attack_duration_ms;
  } else {
    response_duration_ms_ = config_.attack_duration_ms;
  }
}

void VisualAssistFusion::advanceResponse() {
  if (response_elapsed_ms_ >= response_duration_ms_) {
    smooth_x_ = response_target_x_;
    smooth_y_ = response_target_y_;
    return;
  }
  ++response_elapsed_ms_;
  const double progress = static_cast<double>(response_elapsed_ms_) /
                          response_duration_ms_;
  smooth_x_ = response_start_x_ +
              (response_target_x_ - response_start_x_) * progress;
  smooth_y_ = response_start_y_ +
              (response_target_y_ - response_start_y_) * progress;
}

void VisualAssistFusion::removePending(std::size_t index) {
  for (std::size_t i = index + 1U; i < pending_count_; ++i) {
    pending_[i - 1U] = pending_[i];
  }
  --pending_count_;
}

void VisualAssistFusion::clearMotionState() {
  contributing_ = false;
  smooth_x_ = 0.0;
  smooth_y_ = 0.0;
  response_start_x_ = 0.0;
  response_start_y_ = 0.0;
  response_target_x_ = 0.0;
  response_target_y_ = 0.0;
  response_elapsed_ms_ = 0U;
  response_duration_ms_ = 1U;
}

}  // namespace proxy
