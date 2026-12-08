#include "output_scheduler.h"

namespace proxy {

bool OutputScheduler::service(std::uint32_t now_us,
                              MouseAccumulator& accumulator,
                              MouseReportSink& sink) {
  if (!started_) {
    started_ = true;
    next_due_us_ = now_us;
  }

  // In low-latency mode the actual attempt time is also a hard rate limit.
  // A late submission must not be followed by a too-close phase deadline.
  if (dispatch_after_idle_ && attempted_ &&
      static_cast<std::uint32_t>(now_us - last_attempt_us_) < interval_us_) {
    return false;
  }

  // Empty slots do not need to reserve bandwidth. On the first movement after
  // idle, optionally establish a fresh phase immediately, but never attempt a
  // second USB submission within one interval (even after backpressure).
  if (dispatch_after_idle_ && idle_ && accumulator.hasPendingReport()) {
    next_due_us_ = now_us;
    idle_ = false;
  }

  // Signed difference is rollover-safe when deadlines are less than 2^31 us
  // away. Our deadlines are one millisecond away.
  if (static_cast<std::int32_t>(now_us - next_due_us_) < 0) {
    return false;
  }
  // Preserve the one-millisecond phase without sending a burst after a late
  // loop. Skipped slots are skipped once; subsequent reports return to the
  // original cadence instead of accumulating permanent drift.
  const std::uint32_t late_us = now_us - next_due_us_;
  const std::uint32_t elapsed_slots = late_us / interval_us_ + 1U;
  next_due_us_ += elapsed_slots * interval_us_;
  stats_.maximum_lateness_us =
      late_us > stats_.maximum_lateness_us ? late_us
                                           : stats_.maximum_lateness_us;
  stats_.skipped_slots += elapsed_slots - 1U;

  if (!accumulator.hasPendingReport()) {
    idle_ = true;
    blocked_ = false;
    ++stats_.idle_slots;
    return false;
  }

  // Check before sending, including the first call after the host recovers.
  if (blocked_ && backpressure_timeout_us_ != 0 &&
      static_cast<std::uint32_t>(now_us-blocked_since_us_) >= backpressure_timeout_us_) {
    accumulator.discardAndRelease();
    output_fault_=true;
    blocked_since_us_=now_us;
    return false;
  }
  const auto report = accumulator.peekReport();
  attempted_ = true;
  last_attempt_us_ = now_us;
  if (!sink.send(report)) {
    ++stats_.backpressure_events;
    if (!blocked_) { blocked_=true; blocked_since_us_=now_us; }
    return false;
  }

  blocked_ = false;
  accumulator.commitReport(report);
  ++stats_.reports_sent;
  return true;
}

}  // namespace proxy
