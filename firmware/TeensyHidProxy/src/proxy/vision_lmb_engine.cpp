#include "vision_lmb_engine.h"

#include <algorithm>

namespace proxy {

VisionLmbEngine::VisionLmbEngine(VisionLmbConfig config)
    : config_(config), duration_random_(config.random_seed, 48271U) {
  config_.minimum_confidence =
      std::max(0.0, std::min(1.0, config_.minimum_confidence));
  config_.auto_hold_ms = std::max<std::uint32_t>(1U, config_.auto_hold_ms);
  config_.dmr_minimum_press_ms =
      std::max<std::uint32_t>(1U, config_.dmr_minimum_press_ms);
  config_.dmr_maximum_press_ms = std::max(
      config_.dmr_minimum_press_ms, config_.dmr_maximum_press_ms);
  reset();
}

void VisionLmbEngine::ingestVisualPacket(
    const VisualAssistPacketV1& packet, std::uint32_t received_at_ms,
    std::uint8_t physical_buttons, bool dmr_mode) {
  const bool physical_left = (physical_buttons & kButtonLeft) != 0U;
  const bool aiming = (physical_buttons & kButtonRight) != 0U;
  const bool protocol_supported = packet.protocol_version >= 3U;

  vision_enabled_ = protocol_supported && packet.vision_enabled;
  fire_enabled_ = protocol_supported && packet.fire_enabled;
  if (!vision_enabled_ || !fire_enabled_) {
    release();
    armed_ = true;
  }

  // A periodic resend of the same camera measurement is a heartbeat, not new
  // visual evidence. Mark it consumed even when RMB is up so pressing RMB
  // later cannot activate an old preloaded frame.
  const bool new_measurement =
      packet.measured_at_us != 0U &&
      packet.measured_at_us != last_measurement_us_;
  if (new_measurement) {
    last_measurement_us_ = packet.measured_at_us;
  }

  if (protocol_supported && packet.valid && packet.fire_rearm) {
    armed_ = true;
  }

  if (!new_measurement || !vision_enabled_ || !fire_enabled_ ||
      !packet.valid || !packet.fire_eligible ||
      packet.confidence < config_.minimum_confidence || !aiming || !armed_ ||
      synthetic_down_) {
    return;
  }

  startPress(received_at_ms, dmr_mode, physical_left);
  armed_ = false;
}

void VisionLmbEngine::update(std::uint32_t now_ms,
                             std::uint8_t physical_buttons) {
  const bool physical_left = (physical_buttons & kButtonLeft) != 0U;
  const bool aiming = (physical_buttons & kButtonRight) != 0U;

  if (!aiming || !vision_enabled_ || !fire_enabled_) {
    release();
    // An RMB release is an explicit new firing gesture and rearms without
    // waiting for a visual exit frame.
    if (!aiming) {
      armed_ = true;
    }
  } else if (synthetic_down_) {
    if (physical_left) {
      physical_overlap_seen_ = true;
    }
    if (physical_overlap_seen_ && previous_physical_left_ && !physical_left) {
      release(true);
    } else if (deadlineReached(now_ms, release_due_ms_)) {
      const bool auto_rearm = !active_dmr_mode_;
      release();
      if (auto_rearm) {
        // AUTO may begin another hold from the next distinct eligible frame
        // without requiring a large exit. DMR retains strict exit/re-entry.
        armed_ = true;
      }
    }
  }

  previous_physical_left_ = physical_left;
}

void VisionLmbEngine::invalidate() {
  vision_enabled_ = false;
  fire_enabled_ = false;
  release();
  armed_ = true;
}

void VisionLmbEngine::reset() {
  vision_enabled_ = false;
  fire_enabled_ = false;
  armed_ = true;
  synthetic_down_ = false;
  physical_overlap_seen_ = false;
  previous_physical_left_ = false;
  active_dmr_mode_ = false;
  release_due_ms_ = 0U;
  presses_started_ = 0U;
  releases_cancelled_by_physical_ = 0U;
  last_measurement_us_ = 0U;
  duration_random_.seed(config_.random_seed);
}

VisionLmbSnapshot VisionLmbEngine::snapshot() const {
  return {vision_enabled_,
          fire_enabled_,
          armed_,
          synthetic_down_,
          physical_overlap_seen_,
          presses_started_,
          releases_cancelled_by_physical_,
          synthetic_down_ ? release_due_ms_ : 0U,
          last_measurement_us_};
}

bool VisionLmbEngine::deadlineReached(std::uint32_t now,
                                      std::uint32_t deadline) {
  return static_cast<std::int32_t>(now - deadline) >= 0;
}

void VisionLmbEngine::startPress(std::uint32_t now_ms, bool dmr_mode,
                                 bool physical_left) {
  std::uint32_t duration = config_.auto_hold_ms;
  if (dmr_mode) {
    const auto width = config_.dmr_maximum_press_ms -
                       config_.dmr_minimum_press_ms + 1U;
    duration = config_.dmr_minimum_press_ms +
               duration_random_.next() % width;
  }
  synthetic_down_ = true;
  active_dmr_mode_ = dmr_mode;
  physical_overlap_seen_ = physical_left;
  release_due_ms_ = now_ms + duration;
  ++presses_started_;
}

void VisionLmbEngine::release(bool physical_cancel) {
  if (synthetic_down_ && physical_cancel) {
    ++releases_cancelled_by_physical_;
  }
  synthetic_down_ = false;
  active_dmr_mode_ = false;
  physical_overlap_seen_ = false;
  release_due_ms_ = 0U;
}

}  // namespace proxy
