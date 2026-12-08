#pragma once

#include <cstdint>

#include "mouse_report.h"
#include "random_stream.h"
#include "visual_assist_receiver.h"

namespace proxy {

struct VisionLmbConfig {
  double minimum_confidence = 0.50;
  std::uint32_t auto_hold_ms = 350U;
  std::uint32_t dmr_minimum_press_ms = 15U;
  std::uint32_t dmr_maximum_press_ms = 35U;
  std::uint32_t random_seed = 0xF17E102U;
};

struct VisionLmbSnapshot {
  bool vision_enabled = false;
  bool fire_enabled = false;
  bool armed = true;
  bool synthetic_down = false;
  bool physical_overlap_seen = false;
  std::uint32_t presses_started = 0U;
  std::uint32_t releases_cancelled_by_physical = 0U;
  std::uint32_t release_due_ms = 0U;
  std::uint64_t last_measurement_us = 0U;
};

// Independent, non-blocking visual firing controller. The laptop supplies a
// one-frame eligibility decision; this engine owns only the precise Teensy-
// local button edge and duration. Repeated UART heartbeats carrying the same
// measurement can never create another press.
class VisionLmbEngine {
 public:
  explicit VisionLmbEngine(VisionLmbConfig config = {});

  void ingestVisualPacket(const VisualAssistPacketV1& packet,
                          std::uint32_t received_at_ms,
                          std::uint8_t physical_buttons, bool dmr_mode);
  void update(std::uint32_t now_ms, std::uint8_t physical_buttons);
  void invalidate();
  void reset();

  std::uint8_t syntheticButtons() const {
    return synthetic_down_ ? kButtonLeft : 0U;
  }
  VisionLmbSnapshot snapshot() const;

 private:
  static bool deadlineReached(std::uint32_t now, std::uint32_t deadline);
  void startPress(std::uint32_t now_ms, bool dmr_mode,
                  bool physical_left);
  void release(bool physical_cancel = false);

  VisionLmbConfig config_;
  RandomStream duration_random_;
  bool vision_enabled_ = false;
  bool fire_enabled_ = false;
  bool armed_ = true;
  bool synthetic_down_ = false;
  bool physical_overlap_seen_ = false;
  bool previous_physical_left_ = false;
  bool active_dmr_mode_ = false;
  std::uint32_t release_due_ms_ = 0U;
  std::uint32_t presses_started_ = 0U;
  std::uint32_t releases_cancelled_by_physical_ = 0U;
  std::uint64_t last_measurement_us_ = 0U;
};

}  // namespace proxy
