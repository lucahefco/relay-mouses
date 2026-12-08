#pragma once

#include <cstddef>
#include <cstdint>

#include "mouse_report.h"

namespace proxy {

struct MouseAccumulatorStats {
  std::uint32_t physical_reports = 0U;
  std::uint32_t fused_engine_updates = 0U;
  std::uint32_t rejected_non_finite_updates = 0U;
  std::uint32_t numeric_saturations = 0U;
  std::uint32_t button_queue_overflows = 0U;
  std::size_t maximum_button_queue_depth = 0U;
  std::int64_t maximum_absolute_pending_x_fixed = 0;
  std::int64_t maximum_absolute_pending_y_fixed = 0;
};

class MouseAccumulator {
 public:
  static constexpr std::size_t kButtonQueueCapacity = 32;

  // One output queue: unmodified physical counts plus the recoil engine delta.
  // Never send physical input through the engine as well as ingestPhysical(),
  // or it would be counted twice. Neither source changes the USB cadence.
  void ingestPhysical(const MouseReport& report);
  void addRecoilMovement(const MovementDelta& movement);
  void observeButtons(std::uint8_t buttons);
  // On transport loss discard stale movement/clicks, retaining only a release
  // for buttons the PC actually received. The release survives backpressure.
  void discardAndRelease();

  // Compatibility names retained for host tests and existing integrations.
  void ingest(const MouseReport& report);
  void addFusedEngineMovement(const MovementDelta& movement);
  void addProcessedMovement(const MovementDelta& movement);

  bool hasPendingReport() const;
  OutputMouseReport peekReport() const;
  void commitReport(const OutputMouseReport& report);

  std::int64_t pendingXFixed() const { return pending_x_fixed_; }
  std::int64_t pendingYFixed() const { return pending_y_fixed_; }
  std::int32_t pendingWheel() const { return pending_wheel_; }
  std::size_t queuedButtonTransitions() const { return button_count_; }
  std::uint32_t buttonQueueOverflows() const {
    return stats_.button_queue_overflows;
  }
  const MouseAccumulatorStats& stats() const { return stats_; }

 private:
  static constexpr std::int64_t kFixedOne = 1LL << 16;

  void enqueueButtonTransition(std::uint8_t buttons);
  void updateHighWaterMarks();
  void addFixed(std::int64_t* destination, std::int64_t amount);
  static OutputMouseAxis chunkFixed(std::int64_t fixed);
  static std::int8_t chunkInteger(std::int32_t value);

  std::int64_t pending_x_fixed_ = 0;
  std::int64_t pending_y_fixed_ = 0;
  std::int32_t pending_wheel_ = 0;

  std::uint8_t observed_buttons_ = 0;
  std::uint8_t emitted_buttons_ = 0;
  std::uint8_t button_queue_[kButtonQueueCapacity]{};
  std::size_t button_head_ = 0;
  std::size_t button_tail_ = 0;
  std::size_t button_count_ = 0;
  MouseAccumulatorStats stats_{};
};

}  // namespace proxy
