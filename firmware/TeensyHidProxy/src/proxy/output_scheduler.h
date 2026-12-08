#pragma once

#include <cstdint>

#include "mouse_accumulator.h"

namespace proxy {

class MouseReportSink {
 public:
  virtual ~MouseReportSink() = default;
  virtual bool send(const OutputMouseReport& report) = 0;
};

struct SchedulerStats {
  std::uint32_t reports_sent = 0U;
  std::uint32_t backpressure_events = 0U;
  std::uint32_t skipped_slots = 0U;
  std::uint32_t idle_slots = 0U;
  std::uint32_t maximum_lateness_us = 0U;
};

class OutputScheduler {
 public:
  explicit OutputScheduler(std::uint32_t interval_us = 1000,
                           bool dispatch_after_idle = false,
                           std::uint32_t backpressure_timeout_us = 0)
      : interval_us_(interval_us == 0 ? 1 : interval_us),
        dispatch_after_idle_(dispatch_after_idle),
        backpressure_timeout_us_(backpressure_timeout_us) {}

  // Returns true only when a report was accepted by the USB sink.
  bool service(std::uint32_t now_us, MouseAccumulator& accumulator,
               MouseReportSink& sink);

  bool takeOutputFault() { const bool fault=output_fault_; output_fault_=false; return fault; }

  const SchedulerStats& stats() const { return stats_; }

 private:
  std::uint32_t interval_us_;
  std::uint32_t next_due_us_ = 0;
  bool started_ = false;
  bool dispatch_after_idle_ = false;
  bool idle_ = false;
  bool attempted_ = false;
  std::uint32_t last_attempt_us_ = 0;
  std::uint32_t backpressure_timeout_us_ = 0;
  std::uint32_t blocked_since_us_ = 0;
  bool blocked_ = false;
  bool output_fault_ = false;
  SchedulerStats stats_;
};

}  // namespace proxy
