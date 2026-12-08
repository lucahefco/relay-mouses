#include <cmath>
#include <cstdint>
#include <iostream>

#include "movement_engine.h"
#include "profile_state.h"
#include "uart_receiver.h"
#include "visual_assist_receiver.h"

namespace {

int failures = 0;

#define REQUIRE(condition)                                                   \
  do {                                                                       \
    if (!(condition)) {                                                      \
      ++failures;                                                            \
      std::cerr << __FILE__ << ':' << __LINE__ << " failed: "              \
                << #condition << '\n';                                       \
    }                                                                        \
  } while (false)

proxy::MovementConfig config() {
  proxy::MovementConfig value;
  value.visual_assist.smoothing_retention = 0.0;
  value.visual_assist.counts_per_second_per_normalized_unit = 1000.0;
  value.visual_assist.maximum_counts_per_tick = 20.0;
  value.visual_assist.minimum_delay_ms = 0U;
  value.visual_assist.maximum_delay_ms = 0U;
  value.developer.observation_ms = 0.0;
  return value;
}

proxy::VisualAssistPacketV1 packet(double velocity_x, double velocity_y,
                                   double direction_x,
                                   double direction_y) {
  proxy::VisualAssistPacketV1 value;
  value.protocol_version = 3U;
  value.sequence = 1U;
  value.measured_at_us = 1U;
  value.valid = true;
  value.magnet_capture = true;
  value.vision_enabled = true;
  value.track_id = 9U;
  value.requested_velocity_x_norm_per_s = velocity_x;
  value.requested_velocity_y_norm_per_s = velocity_y;
  value.direction_x = direction_x;
  value.direction_y = direction_y;
  value.requested_strength = 1.0;
  value.confidence = 0.95;
  value.capture_radius_norm = 0.002;
  return value;
}

void testNoTargetLeavesOrganicUntouched() {
  proxy::MovementEngine engine(config());
  proxy::ProfileState state(0U, false);
  engine.observePhysicalMovement(12.0, -7.0);
  engine.setPhysicalVelocity(1.2, -0.7);
  const auto generated = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(std::abs(generated.x) < 1e-9);
  REQUIRE(std::abs(generated.y) < 1e-9);
}

void testSharedBudgetBrakesCombinedArrival() {
  auto settings = config();
  proxy::MovementEngine engine(settings);
  proxy::ProfileState state(0U, false);
  engine.updateVisualPacket(packet(4.0, 0.0, 0.010, 0.0), 1U);
  engine.observePhysicalMovement(8.0, 0.0);
  engine.setPhysicalVelocity(8.0, 0.0);
  const auto generated = engine.update(1000U, proxy::kButtonRight, state);
  // Organic motion is already on the USB bus, so the controller must not
  // issue an opposite-direction HID report to cancel it after the fact.
  REQUIRE(generated.x >= -1e-9);
}

void testFinalTickCannotSpendPastRemainingTargetDistance() {
  auto settings = config();
  proxy::MovementEngine engine(settings);
  proxy::ProfileState state(0U, false);
  auto close_target = packet(20.0, 0.0, 0.004, 0.0);
  close_target.capture_radius_norm = 0.002;
  engine.updateVisualPacket(close_target, 1U);
  engine.observePhysicalMovement(12.0, 0.0);
  engine.setPhysicalVelocity(12.0, 0.0);
  const auto generated = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(generated.x >= -1e-9);
}

void testStaleNearCaptureReversalDoesNotFlipLocalTargetInOneFrame() {
  auto settings = config();
  proxy::MovementEngine engine(settings);
  proxy::ProfileState state(0U, false);
  auto first = packet(4.0, 0.0, 0.006, 0.0);
  first.capture_radius_norm = 0.020;
  first.measured_at_us = 100U;
  engine.updateVisualPacket(first, 1U);
  auto stale_reverse = first;
  stale_reverse.direction_x = -0.006;
  stale_reverse.measured_at_us = 200U;
  engine.updateVisualPacket(stale_reverse, 2U);
  const auto output = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(output.x >= -1e-9);
}

void testCaptureCannotCreateTangentialOrbit() {
  proxy::MovementEngine engine(config());
  proxy::ProfileState state(0U, false);
  engine.updateVisualPacket(packet(0.0, 4.0, 0.010, 0.0), 1U);
  const auto generated = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(generated.x >= 0.0);
  REQUIRE(std::abs(generated.y) < 1e-9);
}

void testDeveloperBoundsRejectUnsafeValues() {
  proxy::DeveloperEngineTuning tuning;
  REQUIRE(proxy::validateDeveloperEngineTuning(tuning));
  REQUIRE(proxy::setDeveloperEngineSetting(
      &tuning, static_cast<std::uint8_t>(
                   proxy::DeveloperEngineSetting::kMaximumJerk), 0.9));
  REQUIRE(!proxy::setDeveloperEngineSetting(
      &tuning, static_cast<std::uint8_t>(
                   proxy::DeveloperEngineSetting::kMaximumJerk), -1.0));
  REQUIRE(!proxy::setDeveloperEngineSetting(&tuning, 255U, 1.0));
}

void testLinkedDeveloperRangesStayValidDuringLiveSync() {
  proxy::DeveloperEngineTuning tuning;
  REQUIRE(proxy::setDeveloperEngineSetting(
      &tuning, static_cast<std::uint8_t>(
                   proxy::DeveloperEngineSetting::kPredictionMinimumMs), 30.0));
  REQUIRE(tuning.prediction_minimum_ms == 30.0);
  REQUIRE(tuning.prediction_maximum_ms == 30.0);
  REQUIRE(proxy::setDeveloperEngineSetting(
      &tuning, static_cast<std::uint8_t>(
                   proxy::DeveloperEngineSetting::kRiskBrakeStart), 0.90));
  REQUIRE(tuning.risk_brake_full > tuning.risk_brake_start);
  REQUIRE(proxy::validateDeveloperEngineTuning(tuning));
}

void testProcessingLatencyIsNotCountedTwice() {
  proxy::ProfileState state(0U, false);
  auto ordinary_packet = packet(4.0, 0.0, 0.050, 0.0);
  ordinary_packet.measurement_age_ms = 45.0;
  ordinary_packet.processing_latency_ms = 0.0;
  proxy::MovementEngine ordinary(config());
  ordinary.updateVisualPacket(ordinary_packet, 1U);
  const auto ordinary_output = ordinary.update(
      1000U, proxy::kButtonRight, state);

  auto reported_packet = ordinary_packet;
  reported_packet.processing_latency_ms = 38.0;
  proxy::MovementEngine reported(config());
  reported.updateVisualPacket(reported_packet, 1U);
  const auto reported_output = reported.update(
      1000U, proxy::kButtonRight, state);

  REQUIRE(std::abs(ordinary_output.x - reported_output.x) < 1e-9);
  REQUIRE(std::abs(ordinary_output.y - reported_output.y) < 1e-9);
}

void testControllerDoesNotAddASecondSlowRamp() {
  proxy::ProfileState state(0U, false);
  proxy::MovementEngine engine(config());
  engine.updateVisualPacket(packet(4.0, 0.0, 0.050, 0.0), 1U);
  const auto first = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(first.x >= 3.5);
}

void testOrdinaryFrameAgeOnlyTrimsAuthorityModestly() {
  proxy::ProfileState state(0U, false);
  auto fresh_packet = packet(4.0, 0.0, 0.050, 0.0);
  fresh_packet.measurement_age_ms = 0.0;
  proxy::MovementEngine fresh(config());
  fresh.updateVisualPacket(fresh_packet, 1U);
  const auto fresh_output = fresh.update(1000U, proxy::kButtonRight, state);

  auto ordinary_packet = fresh_packet;
  ordinary_packet.measurement_age_ms = 45.0;
  proxy::MovementEngine ordinary(config());
  ordinary.updateVisualPacket(ordinary_packet, 1U);
  const auto ordinary_output = ordinary.update(
      1000U, proxy::kButtonRight, state);

  REQUIRE(fresh_output.x > 0.0);
  REQUIRE(ordinary_output.x >= fresh_output.x * 0.90);
}

void testCenterPocketRetainsAQuietHoldingForce() {
  proxy::ProfileState state(0U, false);
  proxy::MovementEngine engine(config());
  auto centered = packet(0.0, 0.0, 0.003, 0.0);
  centered.capture_radius_norm = 0.020;
  engine.updateVisualPacket(centered, 1U);
  const auto output = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(output.x > 0.0);
  REQUIRE(output.x < 0.25);
  REQUIRE(std::abs(output.y) < 1e-9);
}

void testVisionCannotSubtractRecoilOnEitherAxis() {
  const std::uint8_t firing_and_aiming =
      static_cast<std::uint8_t>(proxy::kButtonLeft | proxy::kButtonRight);
  proxy::ProfileState enabled_state(0U, true);

  proxy::MovementEngine recoil_only(config());
  const auto baseline = recoil_only.update(
      1000U, firing_and_aiming, enabled_state);

  proxy::MovementEngine fused(config());
  fused.updateVisualPacket(packet(0.0, -4.0, 0.0, -0.050), 1U);
  const auto combined = fused.update(
      1000U, firing_and_aiming, enabled_state);

  if (baseline.x > 0.0) REQUIRE(combined.x >= baseline.x - 1e-9);
  if (baseline.x < 0.0) REQUIRE(combined.x <= baseline.x + 1e-9);
  if (baseline.y > 0.0) REQUIRE(combined.y >= baseline.y - 1e-9);
  if (baseline.y < 0.0) REQUIRE(combined.y <= baseline.y + 1e-9);
}

void testStaleSameTrackFrameCannotInstantlyFlipLocalDirection() {
  proxy::ProfileState state(0U, false);
  proxy::MovementEngine engine(config());
  auto right = packet(4.0, 0.0, 0.050, 0.0);
  right.magnet_capture = false;
  engine.updateVisualPacket(right, 1U);
  REQUIRE(engine.update(1000U, proxy::kButtonRight, state).x > 0.0);

  auto stale_left = packet(-4.0, 0.0, -0.050, 0.0);
  stale_left.magnet_capture = false;
  stale_left.measured_at_us = 2U;
  stale_left.measurement_age_ms = 45.0;
  engine.updateVisualPacket(stale_left, 2U);
  REQUIRE(engine.update(2000U, proxy::kButtonRight, state).x >= 0.0);
}

void testFastTangentialInputCannotCreateViolentCounterSwipe() {
  proxy::ProfileState state(0U, false);
  proxy::MovementEngine engine(config());
  auto centered = packet(0.0, 0.0, 0.003, 0.0);
  centered.capture_radius_norm = 0.020;
  engine.updateVisualPacket(centered, 1U);
  engine.observePhysicalMovement(0.0, 20.0);
  const auto output = engine.update(1000U, proxy::kButtonRight, state);
  REQUIRE(std::abs(output.y) <= 1.0 + 1e-9);
}

}  // namespace

int main() {
  testNoTargetLeavesOrganicUntouched();
  testSharedBudgetBrakesCombinedArrival();
  testFinalTickCannotSpendPastRemainingTargetDistance();
  testStaleNearCaptureReversalDoesNotFlipLocalTargetInOneFrame();
  testCaptureCannotCreateTangentialOrbit();
  testDeveloperBoundsRejectUnsafeValues();
  testLinkedDeveloperRangesStayValidDuringLiveSync();
  testProcessingLatencyIsNotCountedTwice();
  testControllerDoesNotAddASecondSlowRamp();
  testOrdinaryFrameAgeOnlyTrimsAuthorityModestly();
  testCenterPocketRetainsAQuietHoldingForce();
  testVisionCannotSubtractRecoilOnEitherAxis();
  testStaleSameTrackFrameCannotInstantlyFlipLocalDirection();
  testFastTangentialInputCannotCreateViolentCounterSwipe();
  if (failures == 0) {
    std::cout << "PASS: focused shared-controller checks\n";
    return 0;
  }
  return 1;
}
