#include "mmb_controller.h"

#include "mouse_report.h"

namespace proxy {

MmbController::MmbController(MmbTiming timing) : timing_(timing) {}

ControlUpdate MmbController::update(std::uint8_t buttons,
                                    std::uint32_t now_ms,
                                    ProfileState& state) {
  ControlUpdate result;
  const bool pressed = (buttons & kButtonMiddle) != 0;

  if (!pressed) {
    // A release fully arms the next physical press edge.
    press_active_ = false;
    compensated_ = false;
    toggled_ = false;
    pressed_at_ms_ = 0;
    next_backward_after_ms_ = 0;
    return result;
  }

  if (!press_active_) {
    press_active_ = true;
    pressed_at_ms_ = now_ms;
    compensated_ = false;
    toggled_ = false;
    next_backward_after_ms_ = timing_.compensate_after_ms;
    result.profile_changed = state.changeProfile(+1);
    return result;
  }

  // Unsigned subtraction remains correct across millis() rollover for holds
  // shorter than half the uint32 range.
  const std::uint32_t held_ms = now_ms - pressed_at_ms_;

  // Step backward once at the hold threshold, then once per repeat interval.
  // A delayed service call performs at most one step and schedules from the
  // observation time, avoiding a burst of catch-up profile changes.
  if (next_backward_after_ms_ != 0 &&
      held_ms >= next_backward_after_ms_) {
    result.profile_changed = state.changeProfile(-1);
    compensated_ = true;
    next_backward_after_ms_ = held_ms + timing_.backward_repeat_ms;
  }

  if (timing_.toggle_after_ms != 0U && !toggled_ &&
      held_ms >= timing_.toggle_after_ms) {
    state.toggleEnabled();
    result.enabled_changed = true;
    toggled_ = true;
  }

  return result;
}

}  // namespace proxy
