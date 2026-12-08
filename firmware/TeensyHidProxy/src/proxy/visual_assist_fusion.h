#pragma once

#include <cstddef>
#include <cstdint>

#include "mouse_report.h"
#include "random_stream.h"
#include "visual_assist_receiver.h"

namespace proxy {

// Converts validated V1 velocity intent into one-millisecond relative mouse
// contributions. Physical input and recoil are merged later by the shared
// fixed-point MouseAccumulator, so this class never rounds away fractions or
// creates a second HID stream.
struct VisualAssistFusionConfig {
  std::uint32_t stale_after_ms = 100U;
  // Negative selects the V9.3 finite linear response. A value in [0,1) keeps
  // the legacy exponential filter for deterministic compatibility tests.
  double smoothing_retention = -1.0;
  std::uint32_t attack_duration_ms = 5U;
  std::uint32_t release_duration_ms = 2U;
  std::uint32_t backlog_attack_duration_ms = 3U;
  std::uint32_t maximum_measurement_hold_ms = 100U;
  double minimum_confidence = 0.30;
  double counts_per_second_per_normalized_unit = 150.0;
  double maximum_counts_per_tick = 8.0;
  // New camera measurements contribute on the next 1 kHz movement tick.
  // A randomized holdoff can starve receding-horizon control when newer
  // 60 FPS observations replace a pending older observation.
  std::uint32_t minimum_delay_ms = 0U;
  std::uint32_t maximum_delay_ms = 0U;
  std::uint32_t delay_random_seed = 0x91A7D31U;
};

struct VisualAssistFusionSnapshot {
  bool has_packet = false;
  bool contributing = false;
  std::uint32_t sequence = 0U;
  std::uint64_t track_id = 0U;
  std::uint32_t expires_at_ms = 0U;
  std::uint32_t pending_packets = 0U;
  std::uint32_t delayed_packets_dropped = 0U;
  double requested_velocity_x_norm_per_s = 0.0;
  double requested_velocity_y_norm_per_s = 0.0;
  double smoothed_velocity_x_norm_per_s = 0.0;
  double smoothed_velocity_y_norm_per_s = 0.0;
  double requested_strength = 0.0;
  double confidence = 0.0;
};

class VisualAssistFusion {
 public:
  static constexpr std::size_t kPendingCapacity = 16U;

  explicit VisualAssistFusion(VisualAssistFusionConfig config = {});

  void updatePacket(const VisualAssistPacketV1& packet,
                    std::uint32_t received_at_ms);
  MovementDelta tick(std::uint32_t now_ms,
                     std::uint8_t physical_buttons);
  void invalidate();
  void reset();

  VisualAssistFusionSnapshot snapshot() const;

 private:
  struct PendingPacket {
    VisualAssistPacketV1 packet{};
    std::uint32_t activate_at_ms = 0U;
    std::uint32_t expires_at_ms = 0U;
  };

  static double clamp(double value, double minimum, double maximum);
  static bool deadlineReached(std::uint32_t now,
                              std::uint32_t deadline);
  static bool sequenceIsNewer(std::uint32_t candidate,
                              std::uint32_t reference);
  void activateDuePacket(std::uint32_t now_ms);
  void beginResponse(bool backlog);
  void advanceResponse();
  void removePending(std::size_t index);
  void clearMotionState();

  VisualAssistFusionConfig config_;
  VisualAssistPacketV1 packet_{};
  PendingPacket pending_[kPendingCapacity]{};
  std::size_t pending_count_ = 0U;
  bool has_packet_ = false;
  bool contributing_ = false;
  std::uint32_t expires_at_ms_ = 0U;
  std::uint32_t delayed_packets_dropped_ = 0U;
  std::uint64_t measurement_timestamp_us_ = 0U;
  std::uint32_t measurement_deadline_ms_ = 0U;
  double smooth_x_ = 0.0;
  double smooth_y_ = 0.0;
  double response_start_x_ = 0.0;
  double response_start_y_ = 0.0;
  double response_target_x_ = 0.0;
  double response_target_y_ = 0.0;
  std::uint32_t response_elapsed_ms_ = 0U;
  std::uint32_t response_duration_ms_ = 1U;
  RandomStream delay_random_;
};

}  // namespace proxy
