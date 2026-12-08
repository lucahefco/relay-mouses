#include "mouse_accumulator.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace proxy {
namespace {

template <typename T>
T clampValue(T value, T low, T high) {
  return value < low ? low : (value > high ? high : value);
}

std::int32_t saturatingAdd(std::int32_t left, std::int32_t right) {
  const auto sum = static_cast<std::int64_t>(left) + right;
  return static_cast<std::int32_t>(clampValue<std::int64_t>(
      sum, std::numeric_limits<std::int32_t>::min(),
      std::numeric_limits<std::int32_t>::max()));
}

std::int64_t absoluteMagnitude(std::int64_t value) {
  if (value == std::numeric_limits<std::int64_t>::min()) {
    return std::numeric_limits<std::int64_t>::max();
  }
  return value < 0 ? -value : value;
}

std::int64_t movementToFixed(double movement, std::int64_t fixed_one) {
  const double scaled = movement * static_cast<double>(fixed_one);
  const double low =
      static_cast<double>(std::numeric_limits<std::int64_t>::min());
  const double high =
      static_cast<double>(std::numeric_limits<std::int64_t>::max());
  if (scaled <= low) {
    return std::numeric_limits<std::int64_t>::min();
  }
  if (scaled >= high) {
    return std::numeric_limits<std::int64_t>::max();
  }
  return static_cast<std::int64_t>(std::llround(scaled));
}

}  // namespace

void MouseAccumulator::ingestPhysical(const MouseReport& report) {
  addFixed(&pending_x_fixed_,
           static_cast<std::int64_t>(report.x) * kFixedOne);
  addFixed(&pending_y_fixed_,
           static_cast<std::int64_t>(report.y) * kFixedOne);
  const auto wheel_sum = static_cast<std::int64_t>(pending_wheel_) + report.wheel;
  pending_wheel_ = saturatingAdd(pending_wheel_, report.wheel);
  if (wheel_sum != pending_wheel_) {
    ++stats_.numeric_saturations;
  }
  ++stats_.physical_reports;
  observeButtons(report.buttons);
  updateHighWaterMarks();
}

void MouseAccumulator::observeButtons(std::uint8_t report_buttons) {
  const auto buttons =
      static_cast<std::uint8_t>(report_buttons & kSupportedButtons);
  if (buttons != observed_buttons_) {
    observed_buttons_ = buttons;
    enqueueButtonTransition(buttons);
  }
}

void MouseAccumulator::addRecoilMovement(
    const MovementDelta& movement) {
  if (!std::isfinite(movement.x) || !std::isfinite(movement.y)) {
    ++stats_.rejected_non_finite_updates;
    return;
  }
  // Fixed point keeps sub-pixel carry without a floating-point value lingering
  // in the real-time queue. Physical integer counts never undergo rounding.
  addFixed(&pending_x_fixed_, movementToFixed(movement.x, kFixedOne));
  addFixed(&pending_y_fixed_, movementToFixed(movement.y, kFixedOne));
  ++stats_.fused_engine_updates;
  updateHighWaterMarks();
}

void MouseAccumulator::ingest(const MouseReport& report) {
  ingestPhysical(report);
}

void MouseAccumulator::addFusedEngineMovement(const MovementDelta& movement) {
  addRecoilMovement(movement);
}

void MouseAccumulator::discardAndRelease() {
  pending_x_fixed_ = 0;
  pending_y_fixed_ = 0;
  pending_wheel_ = 0;
  button_head_ = 0;
  button_tail_ = 0;
  button_count_ = 0;
  observed_buttons_ = emitted_buttons_;
  observeButtons(0);
}

void MouseAccumulator::addProcessedMovement(const MovementDelta& movement) {
  addFusedEngineMovement(movement);
}

bool MouseAccumulator::hasPendingReport() const {
  const bool whole_movement = pending_x_fixed_ >= kFixedOne ||
                              pending_x_fixed_ <= -kFixedOne ||
                              pending_y_fixed_ >= kFixedOne ||
                              pending_y_fixed_ <= -kFixedOne;
  return whole_movement || pending_wheel_ != 0 || button_count_ != 0 ||
         observed_buttons_ != emitted_buttons_;
}

OutputMouseReport MouseAccumulator::peekReport() const {
  OutputMouseReport report;
  report.x = chunkFixed(pending_x_fixed_);
  report.y = chunkFixed(pending_y_fixed_);
  report.wheel = chunkInteger(pending_wheel_);
  report.buttons = button_count_ == 0 ? observed_buttons_
                                     : button_queue_[button_head_];
  return report;
}

void MouseAccumulator::commitReport(const OutputMouseReport& report) {
  pending_x_fixed_ -= static_cast<std::int64_t>(report.x) * kFixedOne;
  pending_y_fixed_ -= static_cast<std::int64_t>(report.y) * kFixedOne;
  pending_wheel_ -= report.wheel;

  if (button_count_ != 0) {
    emitted_buttons_ = button_queue_[button_head_];
    button_head_ = (button_head_ + 1) % kButtonQueueCapacity;
    --button_count_;
  } else {
    // Recovery path after a transition queue overflow.
    emitted_buttons_ = report.buttons;
  }
}

void MouseAccumulator::enqueueButtonTransition(std::uint8_t buttons) {
  if (button_count_ == kButtonQueueCapacity) {
    // Do not overwrite an earlier edge. Record the fault; after queued edges
    // drain, hasPendingReport() schedules the latest observed state, even if
    // no further physical packet arrives.
    ++stats_.button_queue_overflows;
    return;
  }
  button_queue_[button_tail_] = buttons;
  button_tail_ = (button_tail_ + 1) % kButtonQueueCapacity;
  ++button_count_;
  stats_.maximum_button_queue_depth =
      std::max(stats_.maximum_button_queue_depth, button_count_);
}

void MouseAccumulator::updateHighWaterMarks() {
  stats_.maximum_absolute_pending_x_fixed =
      std::max(stats_.maximum_absolute_pending_x_fixed,
               absoluteMagnitude(pending_x_fixed_));
  stats_.maximum_absolute_pending_y_fixed =
      std::max(stats_.maximum_absolute_pending_y_fixed,
               absoluteMagnitude(pending_y_fixed_));
}

void MouseAccumulator::addFixed(std::int64_t* destination,
                                std::int64_t amount) {
  if ((amount > 0 &&
       *destination > std::numeric_limits<std::int64_t>::max() - amount)) {
    *destination = std::numeric_limits<std::int64_t>::max();
    ++stats_.numeric_saturations;
  } else if (amount < 0 &&
             *destination < std::numeric_limits<std::int64_t>::min() - amount) {
    *destination = std::numeric_limits<std::int64_t>::min();
    ++stats_.numeric_saturations;
  } else {
    *destination += amount;
  }
}

OutputMouseAxis MouseAccumulator::chunkFixed(std::int64_t fixed) {
  const auto whole = fixed / kFixedOne;  // C++ truncates toward zero.
  return static_cast<OutputMouseAxis>(clampValue<std::int64_t>(
      whole, -static_cast<std::int64_t>(kOutputMouseAxisLimit),
      static_cast<std::int64_t>(kOutputMouseAxisLimit)));
}

std::int8_t MouseAccumulator::chunkInteger(std::int32_t value) {
  return static_cast<std::int8_t>(clampValue<std::int32_t>(value, -127, 127));
}

}  // namespace proxy
