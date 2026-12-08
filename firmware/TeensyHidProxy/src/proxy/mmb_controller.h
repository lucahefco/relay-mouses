#pragma once

#include <cstdint>

#include "profile_state.h"

namespace proxy {

struct MmbTiming {
  std::uint32_t compensate_after_ms = 1000;
  std::uint32_t backward_repeat_ms = 333;
  std::uint32_t toggle_after_ms = 5000;
};

struct ControlUpdate {
  bool profile_changed = false;
  bool enabled_changed = false;

  bool uiDirty() const { return profile_changed || enabled_changed; }
};

class MmbController {
 public:
  explicit MmbController(MmbTiming timing = {});

  // Observes MMB but never mutates the report. The caller must pass the same
  // buttons byte into the output accumulator.
  ControlUpdate update(std::uint8_t buttons, std::uint32_t now_ms,
                       ProfileState& state);

  bool pressActive() const { return press_active_; }
  bool compensated() const { return compensated_; }
  bool toggled() const { return toggled_; }

 private:
  MmbTiming timing_;
  std::uint32_t pressed_at_ms_ = 0;
  std::uint32_t next_backward_after_ms_ = 0;
  bool press_active_ = false;
  bool compensated_ = false;
  bool toggled_ = false;
};

}  // namespace proxy
