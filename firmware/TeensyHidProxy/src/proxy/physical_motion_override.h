#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace proxy {

struct PhysicalMotionOverrideConfig {
  std::uint32_t window_ms = 10U;
  double suppress_distance = 28.0;
  double release_distance = 8.0;
  std::uint32_t release_quiet_ms = 40U;
};

// Detects deliberate natural mouse motion without reacting to a single 1 kHz
// report. Only physical HID deltas are observed; generated movement never
// feeds back into this detector.
class PhysicalMotionOverride {
 public:
  explicit PhysicalMotionOverride(PhysicalMotionOverrideConfig config = {});

  void observe(std::int32_t dx, std::int32_t dy, std::uint32_t now_ms);
  void update(std::uint32_t now_ms);
  void reset();

  bool suppressed() const { return suppressed_; }
  double windowDistance() const { return window_distance_; }
  double velocityXPerMs() const { return window_dx_ / config_.window_ms; }
  double velocityYPerMs() const { return window_dy_ / config_.window_ms; }

 private:
  struct Sample {
    std::uint32_t at_ms = 0U;
    double dx = 0.0;
    double dy = 0.0;
    double distance = 0.0;
  };

  void prune(std::uint32_t now_ms);

  static constexpr std::size_t kCapacity = 16U;
  PhysicalMotionOverrideConfig config_;
  std::array<Sample, kCapacity> samples_{};
  std::size_t head_ = 0U;
  std::size_t size_ = 0U;
  double window_distance_ = 0.0;
  double window_dx_ = 0.0;
  double window_dy_ = 0.0;
  std::uint32_t quiet_since_ms_ = 0U;
  bool quiet_timer_active_ = false;
  bool suppressed_ = false;
};

}  // namespace proxy
