#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "auto_recoil_engine.h"
#include "button_state_merger.h"
#include "chunk_distributor.h"
#include "dmr_recoil_engine.h"
#include "generic_mouse16_report.h"
#include "hid_mouse_normalizer.h"
#include "horizontal_fluidity.h"
#include "mmb_controller.h"
#include "mouse_accumulator.h"
#include "movement_engine.h"
#include "output_scheduler.h"
#include "physical_motion_override.h"
#include "profile_database.h"
#include "profile_state.h"
#include "random_stream.h"
#include "visual_assist_receiver.h"
#include "visual_assist_fusion.h"
#include "vision_lmb_engine.h"
#include "uart_receiver.h"
#include "../shared/assist_packet_v1_golden.h"

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(condition)                                                      \
  do {                                                                        \
    ++g_checks;                                                               \
    if (!(condition)) {                                                       \
      ++g_failures;                                                           \
      std::cerr << __FILE__ << ':' << __LINE__ << " CHECK failed: "          \
                << #condition << '\n';                                        \
    }                                                                         \
  } while (false)

#define CHECK_EQ(actual, expected) CHECK((actual) == (expected))

void checkNear(double actual, double expected, double tolerance = 1e-9) {
  ++g_checks;
  if (std::fabs(actual - expected) > tolerance) {
    ++g_failures;
    std::cerr << "Expected " << expected << ", got " << actual << '\n';
  }
}

// Behavioral engine tests choose their own settings instead of depending on
// the editable shipping library. Restore every field on scope exit so failed
// checks cannot contaminate subsequent cases.
class ScopedAutoProfile {
 public:
  ScopedAutoProfile(std::size_t index, double strength,
                    double horizontal_strength = 0.0)
      : index_(index), saved_(proxy::profileAt(index)) {
    CHECK(proxy::updateProfileSettings(
        index_, strength, false, 0.0, horizontal_strength != 0.0,
        horizontal_strength, proxy::HorizontalDirection::kRight));
  }
  ~ScopedAutoProfile() {
    CHECK(proxy::updateProfileSettings(
        index_, saved_.strength, saved_.dmr_mode, saved_.dmr_strength,
        saved_.horizontal_enabled, saved_.horizontal_strength,
        saved_.horizontal_direction, saved_.vision_scale, saved_.profile_id,
        saved_.occupied, saved_.quick_order));
  }
  ScopedAutoProfile(const ScopedAutoProfile&) = delete;
  ScopedAutoProfile& operator=(const ScopedAutoProfile&) = delete;
 private:
  std::size_t index_;
  proxy::Profile saved_;
};

void testProfileDatabase() {
  using namespace proxy;
  struct Expected {
    const char* name;
    const char* description;
    double strength;
    bool dmr;
    double dmr_strength;
    bool horizontal;
    double horizontal_strength;
  };
  constexpr Expected expected[] = {
      {"TCSG", "Original Profile 1 settings.", 30.0, true, 32.0, false,
       0.0},
      {"DMR 2", "417 | CAMRS | SR-25 | Mk 14 EBR | AR-15.50 | OTs-03",
       5.0, true, 5.0, false, 0.0},
      {"Lowest", "DP27", 4.0, false, 0.0, false, 0.0},
      {"Very Low", "UMP45 | 9mm C1 | M12", 5.0, false, 0.0, false,
       0.0},
      {"Low", "Mk17 CQB", 6.0, false, 0.0, false, 0.0},
      {"Low-Medium", "Commando 9 | PCX-33", 7.0, false, 0.0, false,
       0.0},
      {"Medium-Low", "M249 | AK-74M | MP5 | P90 | MP5SD | AUG A3",
       8.0, false, 0.0, false, 0.0},
      {"Medium",
       "556xi | AUG A2 ACOG | 552 Commando | PARA-308 | XK23 | SPSMG9 | "
       "FMG-9 | MP5K | 9x19VSN | MP7 | K1A | P10 RONI | AUG A2 | Spear "
       ".308",
       9.0, false, 0.0, false, 0.0},
      {"Medium-High", "6P41 | 416-C Carbine", 10.0, false, 0.0, false,
       0.0},
      {"High",
       "L85A2 | Reaper MK2 | G36C | G8A1 | PDW9 | T-95 LSW | C75 Auto | "
       "V308 | ARX200 | F90 | POF-9 | MPX | Vector .45 ACP | Scorpion EVO "
       "3 A1 | ALDA 5.56 | Mx4 Storm | UZK50GI",
       11.0, false, 0.0, false, 0.0},
      {"Very High",
       "M4 | AR33 | Bearing 9 | AK-12 | C8-SFW | Type-89 | C7E | LMG-E | "
       "M762 | Spear .308 ACOG | M249 SAW | FMG-9 ACOG | MP7 ACOG | "
       "SC3000K | T-5 SMG",
       12.0, false, 0.0, false, 0.0},
      {"Extreme", "F2 | SMG-11 | R4-C", 13.0, false, 0.0, false, 0.0},
      {"Highest", "SMG-12", 14.0, false, 0.0, false, 0.0},
  };

  CHECK_EQ(profileCount(), proxy::kMaximumProfiles);
  for (std::size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
    const auto& profile = profileAt(i);
    CHECK(profile.name != nullptr && profile.name[0] != '\0');
    CHECK(profile.description != nullptr && profile.description[0] != '\0');
    CHECK_EQ(std::string(profile.name), std::string(expected[i].name));
    CHECK_EQ(std::string(profile.description),
             std::string(expected[i].description));
    checkNear(profile.strength, expected[i].strength);
    CHECK_EQ(profile.dmr_mode, expected[i].dmr);
    checkNear(profile.dmr_strength, expected[i].dmr_strength);
    CHECK_EQ(profile.horizontal_enabled, expected[i].horizontal);
    checkNear(profile.horizontal_strength, expected[i].horizontal_strength);
    CHECK_EQ(profile.horizontal_direction, HorizontalDirection::kRight);
  }
  for (std::size_t i = sizeof(expected) / sizeof(expected[0]);
       i < profileCount(); ++i) {
    CHECK(!profileOccupied(i));
  }
  CHECK_EQ(wrapProfileIndex(-1), profileCount() - 1);
  CHECK_EQ(wrapProfileIndex(static_cast<std::int64_t>(profileCount())), 0U);
}

void testQuickTapAdvances() {
  proxy::ProfileState state;
  proxy::MmbController controller;
  auto update = controller.update(proxy::kButtonMiddle, 100, state);
  CHECK(update.profile_changed);
  CHECK_EQ(state.index(), 1U);
  controller.update(0, 150, state);
  CHECK(!controller.pressActive());
  CHECK_EQ(state.index(), 1U);
}

void testOneSecondHoldStartsBackwardRepeat() {
  proxy::ProfileState state;
  proxy::MmbController controller;
  controller.update(proxy::kButtonMiddle, 10, state);
  CHECK_EQ(state.index(), 1U);
  auto update = controller.update(proxy::kButtonMiddle, 1011, state);
  CHECK(update.profile_changed);
  CHECK(controller.compensated());
  CHECK_EQ(state.index(), 0U);
  controller.update(proxy::kButtonMiddle, 2500, state);
  CHECK_EQ(state.index(), 12U);
}

void testFiveSecondHoldTogglesOnceWhileProfilesRepeat() {
  proxy::ProfileState state;
  proxy::MmbController controller;
  controller.update(proxy::kButtonMiddle, 50, state);
  auto update = controller.update(proxy::kButtonMiddle, 1051, state);
  CHECK(update.profile_changed);
  CHECK_EQ(state.index(), 0U);
  update = controller.update(proxy::kButtonMiddle, 1384, state);
  CHECK(update.profile_changed);
  CHECK_EQ(state.index(), 12U);
  update = controller.update(proxy::kButtonMiddle, 5051, state);
  CHECK(update.profile_changed);
  CHECK(update.enabled_changed);
  CHECK(state.enabled());
  const auto index_after_toggle = state.index();
  update = controller.update(proxy::kButtonMiddle, 5100, state);
  CHECK(!update.profile_changed);
  CHECK(!update.enabled_changed);
  CHECK_EQ(state.index(), index_after_toggle);
  CHECK(state.enabled());
}

void testSparseLongHoldAcrossClockRollover() {
  proxy::ProfileState state;
  proxy::MmbController controller;
  constexpr std::uint32_t pressed_at = UINT32_MAX - 499U;
  controller.update(proxy::kButtonMiddle, pressed_at, state);
  CHECK_EQ(state.index(), 1U);

  // Only one later observation, after millis() has wrapped. Unsigned elapsed
  // time must trigger both a backward step and the toggle in the correct order.
  auto update = controller.update(proxy::kButtonMiddle, 4601U, state);
  CHECK(update.profile_changed);
  CHECK(update.enabled_changed);
  CHECK_EQ(state.index(), 0U);
  CHECK(state.enabled());

  update = controller.update(proxy::kButtonMiddle, 20000U, state);
  CHECK(update.profile_changed);
  CHECK(!update.enabled_changed);
  CHECK(state.enabled());
}

void testReleaseRearmsAndWraps() {
  proxy::ProfileState state(12U);
  proxy::MmbController controller;
  controller.update(proxy::kButtonMiddle, 0, state);
  CHECK_EQ(state.index(), 0U);
  controller.update(proxy::kButtonMiddle, 1001, state);
  CHECK_EQ(state.index(), 12U);
  controller.update(0, 1100, state);
  CHECK(!controller.compensated());
  CHECK(!controller.toggled());
  controller.update(proxy::kButtonMiddle, 1200, state);
  CHECK_EQ(state.index(), 0U);
}

void drainAccumulator(proxy::MouseAccumulator& accumulator,
                      std::int64_t& x_total, std::int64_t& y_total,
                      std::int64_t& wheel_total) {
  while (accumulator.hasPendingReport()) {
    const auto report = accumulator.peekReport();
    x_total += report.x;
    y_total += report.y;
    wheel_total += report.wheel;
    accumulator.commitReport(report);
  }
}

void testAggregationPreservesHighRateTotalsAndChunks() {
  proxy::MouseAccumulator accumulator;
  for (int i = 0; i < 20; ++i) {
    accumulator.ingest({20, -15, (i % 4 == 0) ? 1 : 0, 0});
  }
  std::int64_t x = 0;
  std::int64_t y = 0;
  std::int64_t wheel = 0;
  drainAccumulator(accumulator, x, y, wheel);
  CHECK_EQ(x, 400);
  CHECK_EQ(y, -300);
  CHECK_EQ(wheel, 5);
  CHECK_EQ(accumulator.pendingXFixed(), 0);
  CHECK_EQ(accumulator.pendingYFixed(), 0);
}

void testGenericMouse16ReportEncoding() {
  const auto bytes = proxy::packGenericMouse16Report(
      0xFFU, static_cast<std::int16_t>(0x1234),
      static_cast<std::int16_t>(-2), static_cast<std::int8_t>(-127));
  CHECK_EQ(bytes.size(), 6U);
  CHECK_EQ(bytes[0], proxy::kSupportedButtons);
  CHECK_EQ(bytes[1], 0x34U);
  CHECK_EQ(bytes[2], 0x12U);
  CHECK_EQ(bytes[3], 0xFEU);
  CHECK_EQ(bytes[4], 0xFFU);
  CHECK_EQ(bytes[5], 0x81U);
}

void testFractionalCarry() {
  proxy::MouseAccumulator accumulator;
  for (int i = 0; i < 3; ++i) {
    accumulator.addProcessedMovement({0.25, -0.25});
  }
  CHECK(!accumulator.hasPendingReport());
  accumulator.addProcessedMovement({0.25, -0.25});
  CHECK(accumulator.hasPendingReport());
  auto report = accumulator.peekReport();
  CHECK_EQ(report.x, 1);
  CHECK_EQ(report.y, -1);
  accumulator.commitReport(report);
  CHECK(!accumulator.hasPendingReport());

  accumulator.addProcessedMovement({0.40, 0.0});
  accumulator.addProcessedMovement({0.40, 0.0});
  accumulator.addProcessedMovement({0.40, 0.0});
  report = accumulator.peekReport();
  CHECK_EQ(report.x, 1);
  accumulator.commitReport(report);
  CHECK(!accumulator.hasPendingReport());  // 0.2 remains carried.
}

void testButtonEdgesAndMmbPassthrough() {
  proxy::MouseAccumulator accumulator;
  accumulator.ingest({0, 0, 0, proxy::kButtonMiddle});
  accumulator.ingest({0, 0, 0, 0});
  CHECK_EQ(accumulator.queuedButtonTransitions(), 2U);
  auto report = accumulator.peekReport();
  CHECK_EQ(report.buttons, proxy::kButtonMiddle);
  accumulator.commitReport(report);
  report = accumulator.peekReport();
  CHECK_EQ(report.buttons, 0);
  accumulator.commitReport(report);
  CHECK(!accumulator.hasPendingReport());
}

void testHeldButtonStateSurvivesIdleAndNewMovement() {
  proxy::MouseAccumulator accumulator;
  accumulator.ingest({0, 0, 0, proxy::kButtonLeft});
  auto report = accumulator.peekReport();
  CHECK_EQ(report.x, 0);
  CHECK_EQ(report.buttons, proxy::kButtonLeft);
  accumulator.commitReport(report);

  // No periodic keepalive is necessary, but the emitted held state is retained.
  CHECK(!accumulator.hasPendingReport());
  accumulator.ingest({9, -4, 0, proxy::kButtonLeft});
  report = accumulator.peekReport();
  CHECK_EQ(report.x, 9);
  CHECK_EQ(report.y, -4);
  CHECK_EQ(report.buttons, proxy::kButtonLeft);
}

void testReceiverDisconnectQueuesRelease() {
  proxy::MouseAccumulator accumulator;
  constexpr std::uint8_t held =
      proxy::kButtonLeft | proxy::kButtonRight | proxy::kButtonMiddle;
  accumulator.ingest({0, 0, 0, held});
  auto report = accumulator.peekReport();
  CHECK_EQ(report.buttons, held);
  accumulator.commitReport(report);
  CHECK(!accumulator.hasPendingReport());

  // This is the same all-zero report injected by handleReceiverConnection().
  accumulator.ingest({0, 0, 0, 0});
  CHECK(accumulator.hasPendingReport());
  report = accumulator.peekReport();
  CHECK_EQ(report.x, 0);
  CHECK_EQ(report.y, 0);
  CHECK_EQ(report.wheel, 0);
  CHECK_EQ(report.buttons, 0);
  accumulator.commitReport(report);
  CHECK(!accumulator.hasPendingReport());
}

class FakeSink final : public proxy::MouseReportSink {
 public:
  bool fail_next = false;
  std::vector<proxy::OutputMouseReport> reports;

  bool send(const proxy::OutputMouseReport& report) override {
    if (fail_next) {
      fail_next = false;
      return false;
    }
    reports.push_back(report);
    return true;
  }
};

void testSchedulerRateAndRetrySafety() {
  proxy::MouseAccumulator accumulator;
  proxy::OutputScheduler scheduler(1000);
  FakeSink sink;
  accumulator.ingest({5, 6, 1, proxy::kButtonLeft});
  sink.fail_next = true;
  CHECK(!scheduler.service(100, accumulator, sink));
  CHECK(accumulator.hasPendingReport());
  CHECK_EQ(scheduler.stats().backpressure_events, 1U);
  CHECK(!scheduler.service(1099, accumulator, sink));
  CHECK(scheduler.service(1100, accumulator, sink));
  CHECK_EQ(sink.reports.size(), 1U);
  CHECK_EQ(sink.reports[0].x, 5);
  CHECK_EQ(sink.reports[0].y, 6);
  CHECK_EQ(sink.reports[0].wheel, 1);
  CHECK_EQ(sink.reports[0].buttons, proxy::kButtonLeft);
  CHECK(!accumulator.hasPendingReport());
}

void testSchedulerIdleThenNewMovement() {
  proxy::MouseAccumulator accumulator;
  proxy::OutputScheduler scheduler(1000);
  FakeSink sink;

  CHECK(!scheduler.service(5000, accumulator, sink));
  CHECK_EQ(sink.reports.size(), 0U);
  accumulator.ingest({12, -7, 0, proxy::kButtonBack});

  // The new report waits for the established 1 kHz deadline, then sends once.
  CHECK(!scheduler.service(5999, accumulator, sink));
  CHECK(scheduler.service(6000, accumulator, sink));
  CHECK_EQ(sink.reports.size(), 1U);
  CHECK_EQ(sink.reports[0].x, 12);
  CHECK_EQ(sink.reports[0].y, -7);
  CHECK_EQ(sink.reports[0].buttons, proxy::kButtonBack);
  CHECK(!scheduler.service(7000, accumulator, sink));
  CHECK_EQ(sink.reports.size(), 1U);
}

void testChunkDistributionIsExactAtOneMillisecond() {
  proxy::ChunkDistributor distributor;
  distributor.start(3, -7, 5);
  std::int32_t x = 0;
  std::int32_t y = 0;
  for (int tick = 0; tick < 5; ++tick) {
    CHECK(distributor.active());
    const auto movement = distributor.tick();
    x += static_cast<std::int32_t>(movement.x);
    y += static_cast<std::int32_t>(movement.y);
    CHECK(std::abs(movement.x) <= 1.0);
    CHECK(std::abs(movement.y) <= 2.0);
  }
  CHECK_EQ(x, 3);
  CHECK_EQ(y, -7);
  CHECK(!distributor.active());
  checkNear(distributor.tick().x, 0.0);
  checkNear(distributor.tick().y, 0.0);
}

void testIndependentRandomStreams() {
  proxy::RandomStream reference(12345U);
  proxy::RandomStream untouched(12345U);
  proxy::RandomStream unrelated(98765U, 16807U);

  const auto expected_first = reference.next();
  const auto expected_second = reference.next();
  for (int i = 0; i < 100; ++i) {
    unrelated.next();
  }
  CHECK_EQ(untouched.next(), expected_first);
  CHECK_EQ(untouched.next(), expected_second);
  CHECK(unrelated.state() != untouched.state());

  proxy::RandomStream assist_delay(111U, 16807U);
  proxy::RandomStream assist_duration(222U, 48271U);
  proxy::RandomStream duration_reference(222U, 48271U);
  for (int i = 0; i < 100; ++i) {
    assist_delay.next();
  }
  CHECK_EQ(assist_duration.next(), duration_reference.next());
}

void testAutoImmediateResponseAndProfileLock() {
  ScopedAutoProfile lowest(2U, 7.0);
  ScopedAutoProfile highest(12U, 28.0, 7.0);
  proxy::ProfileState state(2, true);  // Lowest, first AUTO profile.
  proxy::MovementEngine engine({1.0, 1.0, 7U, true, 1.0, 0x123456U, 64U});
  constexpr std::uint8_t firing = proxy::kButtonLeft | proxy::kButtonRight;
  auto movement = engine.update(1000, firing, state);
  checkNear(movement.x, 0.0);
  checkNear(movement.y, 7.0);
  CHECK(engine.active());

  state.selectProfile(12);  // Highest; active AUTO must remain on Lowest.
  movement = engine.update(2000, firing, state);
  CHECK(movement.y >= 0.0);
  CHECK_EQ(engine.lockedProfileIndex(), 2U);

  movement = engine.update(3000, proxy::kButtonRight, state);
  checkNear(movement.y, 0.0);
  CHECK(!engine.active());

  movement = engine.update(4000, firing, state);
  checkNear(movement.x, 7.0);
  checkNear(movement.y, 28.0);
  CHECK_EQ(engine.lockedProfileIndex(), 12U);
}

void checkAutoProfileAgainstLuaChunks(std::size_t profile_index,
                                      std::uint32_t seed) {
  constexpr std::uint32_t start_ms = 20U;
  const auto& profile = proxy::profileAt(profile_index);
  proxy::AutoRecoilEngine engine({1.0, 1.0, 7U, seed});
  auto movement = engine.start(profile, profile_index, start_ms);
  std::int32_t emitted_total = static_cast<std::int32_t>(movement.y);
  const double strength = profile.strength;
  const auto initial =
      static_cast<std::int32_t>(std::floor(strength + 0.5));
  CHECK_EQ(emitted_total, initial);

  proxy::RandomStream timing(proxy::deriveRandomSeed(
      seed, 1U, static_cast<std::uint32_t>(profile_index), 1U, start_ms));
  proxy::RandomStream vertical(proxy::deriveRandomSeed(
      seed, 2U, static_cast<std::uint32_t>(profile_index), 1U, start_ms));
  const double tuning_strength = std::max(2.0, std::min(15.0, strength));
  const double high_blend =
      std::max(0.0, std::min(1.0, (tuning_strength - 8.0) / 7.0));
  const double target_velocity = strength / 7.0;
  const double velocity_blend = 0.24 + high_blend * 0.10;
  const double noise_scale = 0.38 - high_blend * 0.12;
  double current_velocity = target_velocity * 0.72;
  std::int32_t previous = initial;
  double carry = 0.0;
  double expected = strength;
  double actual = initial;
  std::uint32_t elapsed = 0U;
  std::int32_t reference_total = initial;

  for (int chunk = 0; chunk < 400; ++chunk) {
    const auto roll = timing.uniform(1, 100);
    std::uint32_t delay = 0U;
    if (strength >= 8.0) {
      delay = roll <= 5 ? 3U : (roll <= 30 ? 4U : 5U);
    } else {
      delay =
          roll <= 4 ? 3U : (roll <= 22 ? 4U : (roll <= 94 ? 5U : 6U));
    }
    expected += target_velocity * delay;
    // Independent reference for the duration-normalized engine update.
    const double elapsed_blend =
        1.0 - std::pow(1.0 - velocity_blend, delay / 7.0);
    current_velocity +=
        (target_velocity - current_velocity) * elapsed_blend;
    const double trajectory = current_velocity * delay;
    const double correction =
        std::max(-0.80, std::min(0.80, (expected - actual) * 0.22));
    const double noise =
        vertical.uniform(-100, 100) * noise_scale / 100.0;
    auto planned = static_cast<std::int32_t>(
        std::floor(trajectory + correction + carry + noise + 0.5));
    const auto maximum_step =
        static_cast<std::int32_t>(std::ceil(target_velocity * 6.0)) + 1;
    const auto minimum_smooth = std::max<std::int32_t>(0, previous - 1);
    const auto maximum_smooth =
        std::max(minimum_smooth, std::min(maximum_step, previous + 1));
    planned = std::max(minimum_smooth, std::min(maximum_smooth, planned));
    carry = std::max(
        -2.0,
        std::min(2.0, trajectory + correction + carry - planned));
    previous = planned;
    actual += planned;
    elapsed += delay;
    reference_total += planned;

    for (std::uint32_t tick = 0; tick < delay; ++tick) {
      movement = engine.tick();
      emitted_total += static_cast<std::int32_t>(movement.y);
    }
    CHECK_EQ(emitted_total, reference_total);

    if (elapsed >= 250U) {
      expected -= actual;
      actual = 0.0;
      elapsed = 0U;
    }
    const auto snapshot = engine.snapshot();
    checkNear(snapshot.vertical_carry, carry, 1e-9);
    checkNear(snapshot.expected_vertical, expected, 1e-9);
    checkNear(snapshot.actual_vertical, actual, 1e-9);
  }
}

void testAutoOneMillisecondMatchesLuaChunkTotalsAndCarry() {
  // User-facing values are not renumbered: both Lua strength 7 and Lua
  // strength 14 use their original conversion and cumulative trajectory.
  checkAutoProfileAgainstLuaChunks(2U, 0x10203040U);
  checkAutoProfileAgainstLuaChunks(6U, 0x50607080U);
}

void testHorizontalFluidityBoundsAndRecenters() {
  proxy::HorizontalFluidity fluidity;
  fluidity.reset(0xBEEF123U);
  bool saw_nonzero = false;
  bool saw_recenter = false;
  bool returned_to_center_after_recenter = false;

  for (int chunk = 0; chunk < 3000; ++chunk) {
    fluidity.plan(5U);
    const auto snapshot = fluidity.snapshot();
    CHECK(snapshot.offset >= -7);
    CHECK(snapshot.offset <= 7);
    saw_nonzero = saw_nonzero || snapshot.offset != 0;
    saw_recenter = saw_recenter || snapshot.recenter_active;
    if (saw_recenter && !snapshot.recenter_active && snapshot.offset == 0) {
      returned_to_center_after_recenter = true;
    }
  }
  CHECK(saw_nonzero);
  CHECK(saw_recenter);
  CHECK(returned_to_center_after_recenter);
}

void testProfileHorizontalLayersOverIndependentFluidity() {
  const proxy::Profile fluidity_only = {
      "fluidity", "", 14.0, false, 0.0, false, 0.0,
      proxy::HorizontalDirection::kRight};
  const proxy::Profile directed_right = {
      "right", "", 14.0, false, 0.0, true, 7.0,
      proxy::HorizontalDirection::kRight};
  const proxy::Profile directed_left = {
      "left", "", 14.0, false, 0.0, true, 7.0,
      proxy::HorizontalDirection::kLeft};
  constexpr std::uint32_t seed = 0x917253U;
  proxy::AutoRecoilEngine base({1.0, 1.0, 7U, seed});
  proxy::AutoRecoilEngine right({1.0, 1.0, 7U, seed});
  proxy::AutoRecoilEngine left({1.0, 1.0, 7U, seed});

  auto base_delta = base.start(fluidity_only, 0U, 100U);
  auto right_delta = right.start(directed_right, 0U, 100U);
  auto left_delta = left.start(directed_left, 0U, 100U);
  double base_x = base_delta.x;
  double right_x = right_delta.x;
  double left_x = left_delta.x;
  checkNear(base_delta.y, right_delta.y);
  checkNear(base_delta.y, left_delta.y);

  for (std::uint32_t tick = 0U; tick < 1000U; ++tick) {
    base_delta = base.tick();
    right_delta = right.tick();
    left_delta = left.tick();
    base_x += base_delta.x;
    right_x += right_delta.x;
    left_x += left_delta.x;
    checkNear(base_delta.y, right_delta.y);
    checkNear(base_delta.y, left_delta.y);
    CHECK_EQ(base.snapshot().fluidity_random_state,
             right.snapshot().fluidity_random_state);
    CHECK_EQ(base.snapshot().fluidity_random_state,
             left.snapshot().fluidity_random_state);
  }
  CHECK(right_x > base_x);
  CHECK(left_x < base_x);
}

void testDmrQueueValveCatchupAndStrengthCarry() {
  proxy::DmrRecoilConfig config;
  config.assist_window_ms = 10000U;
  config.assist_minimum_delay_ms = 10000U;
  config.assist_maximum_delay_ms = 10000U;
  config.random_seed = 0x445566U;
  proxy::DmrRecoilEngine engine(config);
  const auto& profile = proxy::profileAt(1U);  // 5 * 2 = 10/shot.
  std::int32_t vertical_total = 0;
  std::vector<std::uint32_t> correction_start_times;
  std::uint32_t previous_started = 0U;

  for (std::uint32_t now = 0U; now <= 1200U; ++now) {
    const bool press = now <= 28U && now % 2U == 0U;
    const std::uint8_t buttons = static_cast<std::uint8_t>(
        proxy::kButtonRight | (press ? proxy::kButtonLeft : 0U));
    const auto movement = engine.update(now, buttons, profile, 1U, true);
    vertical_total += static_cast<std::int32_t>(movement.y);
    const auto current = engine.snapshot();
    if (current.corrections_started != previous_started) {
      CHECK_EQ(current.corrections_started, previous_started + 1U);
      correction_start_times.push_back(now);
      previous_started = current.corrections_started;
    }
    if (now == 29U) {
      CHECK_EQ(current.accepted_in_valve, 14U);
      CHECK_EQ(current.rejected_corrections, 1U);
    }
  }

  auto snapshot = engine.snapshot();
  CHECK_EQ(snapshot.corrections_started, 14U);
  CHECK_EQ(snapshot.pending_corrections, 0U);
  CHECK_EQ(snapshot.queued_vertical, 0);
  CHECK_EQ(vertical_total, 140);
  CHECK_EQ(correction_start_times.size(), 14U);
  CHECK_EQ(correction_start_times.front(), 0U);
  for (std::size_t i = 1U; i < correction_start_times.size(); ++i) {
    const auto interval =
        correction_start_times[i] - correction_start_times[i - 1U];
    CHECK(interval == 71U || interval == 72U);
  }

  engine.update(1201U, proxy::kButtonRight | proxy::kButtonLeft, profile, 1U,
                true);
  snapshot = engine.snapshot();
  CHECK_EQ(snapshot.accepted_in_valve, 1U);
  CHECK_EQ(snapshot.rejected_corrections, 1U);
}

void testDmrLocksProfileUntilSequenceDrains() {
  proxy::DmrRecoilConfig config;
  config.assist_window_ms = 0U;
  config.assist_minimum_delay_ms = 10000U;
  config.assist_maximum_delay_ms = 10000U;
  proxy::DmrRecoilEngine engine(config);
  const auto& tcsg = proxy::profileAt(0U);  // 32 * 2 = 64 counts.
  const auto& dmr2 = proxy::profileAt(1U);  // 5 * 2 = 10 counts.

  std::int32_t total = 0;
  total += static_cast<std::int32_t>(
      engine.update(0U, proxy::kButtonRight | proxy::kButtonLeft,
                    tcsg, 0U, true).y);
  for (std::uint32_t now = 1U; now <= 100U; ++now) {
    total += static_cast<std::int32_t>(
        engine.update(now, proxy::kButtonRight, dmr2, 1U, true).y);
    CHECK_EQ(engine.profileIndex(), 0U);
  }
  CHECK_EQ(total, 64);

  engine.update(101U, 0U, dmr2, 1U, true);
  CHECK(!engine.active(101U));
  engine.update(102U, proxy::kButtonRight, dmr2, 1U, true);
  CHECK_EQ(engine.profileIndex(), 1U);
}

void testSyntheticClickWindowAndPhysicalOverlap() {
  proxy::DmrRecoilEngine engine({});
  const auto& profile = proxy::profileAt(1U);
  engine.update(0U, proxy::kButtonRight | proxy::kButtonLeft, profile, 1U,
                true);
  engine.update(1U, proxy::kButtonRight, profile, 1U, true);
  auto snapshot = engine.snapshot();
  const auto click_due = snapshot.synthetic_click_due_ms;
  CHECK(click_due >= 100U);
  CHECK(click_due <= 125U);
  CHECK_EQ(snapshot.assist_window_expires_ms, 125U);

  for (std::uint32_t now = 2U; now < click_due; ++now) {
    engine.update(now, proxy::kButtonRight, profile, 1U, true);
    CHECK_EQ(engine.syntheticButtons(), 0U);
  }
  engine.update(click_due, proxy::kButtonRight, profile, 1U, true);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  snapshot = engine.snapshot();
  const auto release_due = snapshot.synthetic_release_due_ms;
  CHECK(release_due - click_due >= 5U);
  CHECK(release_due - click_due <= 10U);

  // A real LMB press begins while synthetic LMB is already down.
  engine.update(click_due + 1U,
                proxy::kButtonRight | proxy::kButtonLeft, profile, 1U, true);
  CHECK_EQ(proxy::mergeMouseButtons(proxy::kButtonLeft,
                                    engine.syntheticButtons()),
           proxy::kButtonLeft);
  for (std::uint32_t now = click_due + 2U; now <= release_due; ++now) {
    engine.update(now, proxy::kButtonRight | proxy::kButtonLeft, profile, 1U,
                  true);
  }
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK_EQ(proxy::mergeMouseButtons(proxy::kButtonLeft,
                                    engine.syntheticButtons()),
           proxy::kButtonLeft);
  snapshot = engine.snapshot();
  CHECK_EQ(snapshot.accepted_in_valve, 3U);

  engine.update(release_due + 1U, proxy::kButtonRight, profile, 1U, true);
  CHECK_EQ(proxy::mergeMouseButtons(0U, engine.syntheticButtons()), 0U);
}

void testDisabledMovementIsPurePassthrough() {
  proxy::ProfileState state(6U, false);
  proxy::MovementEngine engine;
  constexpr std::uint8_t physical = proxy::kButtonLeft | proxy::kButtonRight |
                                    proxy::kButtonBack;
  const auto movement = engine.update(1000U, physical, state);
  checkNear(movement.x, 0.0);
  checkNear(movement.y, 0.0);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK(!engine.active());
  CHECK_EQ(proxy::mergeMouseButtons(physical, engine.syntheticButtons()),
           physical);

  proxy::MouseAccumulator accumulator;
  const proxy::MouseReport input{23, -17, 2, physical};
  accumulator.ingest(
      {input.x, input.y, input.wheel,
       proxy::mergeMouseButtons(input.buttons, engine.syntheticButtons())});
  accumulator.addProcessedMovement(movement);
  const auto output = accumulator.peekReport();
  CHECK_EQ(output.x, 23);
  CHECK_EQ(output.y, -17);
  CHECK_EQ(output.wheel, 2);
  CHECK_EQ(output.buttons, physical);
}

void testSyntheticStateFailsClosedOnDisable() {
  proxy::DmrRecoilEngine engine({});
  const auto& profile = proxy::profileAt(1U);
  engine.update(0U, proxy::kButtonRight | proxy::kButtonLeft, profile, 1U,
                true);
  engine.update(1U, proxy::kButtonRight, profile, 1U, true);
  const auto due = engine.snapshot().synthetic_click_due_ms;
  engine.update(due, proxy::kButtonRight, profile, 1U, true);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  engine.update(due + 1U, proxy::kButtonRight, profile, 1U, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK(!engine.active(due + 1U));
}

void testMovementClockSurvivesMicrosRollover() {
  ScopedAutoProfile lowest(2U, 7.0);
  proxy::ProfileState state(2U, true);
  proxy::MovementEngine engine;
  constexpr std::uint8_t firing = proxy::kButtonLeft | proxy::kButtonRight;
  constexpr std::uint32_t before_wrap = UINT32_MAX - 499U;
  auto movement = engine.update(before_wrap, firing, state);
  checkNear(movement.y, 7.0);

  // Exactly 1,000 us later after uint32_t micros() wraps.
  movement = engine.update(500U, firing, state);
  CHECK(movement.y >= 0.0);
  CHECK(engine.active());
  CHECK_EQ(engine.lockedProfileIndex(), 2U);
}

void testLongMovementGapFailsClosedUntilRearmed() {
  ScopedAutoProfile lowest(2U, 7.0);
  proxy::ProfileState state(2U, true);
  proxy::MovementEngine engine({1.0, 1.0, 7U, true, 1.0, 0x1234U, 64U});
  constexpr std::uint8_t firing = proxy::kButtonLeft | proxy::kButtonRight;
  checkNear(engine.update(1000U, firing, state).y, 7.0);

  // A 100 ms service gap exceeds the configured historical-state bound.
  auto movement = engine.update(101000U, firing, state);
  checkNear(movement.y, 0.0);
  CHECK(!engine.active());
  movement = engine.update(102000U, firing, state);
  checkNear(movement.y, 0.0);
  CHECK(!engine.active());

  engine.update(103000U, proxy::kButtonRight, state);  // rearm
  movement = engine.update(104000U, firing, state);
  checkNear(movement.y, 7.0);
  CHECK(engine.active());
}

void testNormalizerMasksUnknownButtons() {
  const auto report = proxy::HidMouseNormalizer::fromDecoded(
      -500, 900, -2, 0xFFFFU);
  CHECK_EQ(report.x, -500);
  CHECK_EQ(report.y, 900);
  CHECK_EQ(report.wheel, -2);
  CHECK_EQ(report.buttons, proxy::kSupportedButtons);
}

std::vector<std::uint8_t> visualGoldenPacket() {
  return {assist_packet_v1_golden::kPacket.begin(),
          assist_packet_v1_golden::kPacket.end()};
}

void rewriteVisualPacketCrc(std::vector<std::uint8_t>* bytes) {
  const auto crc =
      proxy::visualAssistPacketCrc16(bytes->data(), bytes->size() - 2U);
  (*bytes)[bytes->size() - 2U] = static_cast<std::uint8_t>(crc);
  (*bytes)[bytes->size() - 1U] = static_cast<std::uint8_t>(crc >> 8U);
}

void setVisualPacketSequence(std::vector<std::uint8_t>* bytes,
                             std::uint32_t sequence) {
  for (std::size_t i = 0U; i < 4U; ++i) {
    (*bytes)[4U + i] =
        static_cast<std::uint8_t>(sequence >> (i * 8U));
  }
  rewriteVisualPacketCrc(bytes);
}

void setVisualPacketMeasurementAge(std::vector<std::uint8_t>* bytes,
                                   double age_ms) {
  const auto tenths = static_cast<std::uint16_t>(age_ms * 10.0);
  (*bytes)[50U] = static_cast<std::uint8_t>(tenths);
  (*bytes)[51U] = static_cast<std::uint8_t>(tenths >> 8U);
  rewriteVisualPacketCrc(bytes);
}

void feedUartBytes(teensy_proxy::UartReceiver* receiver,
                   const std::vector<std::uint8_t>& bytes,
                   std::uint32_t received_at_ms) {
  for (const auto byte : bytes) {
    receiver->ingestByte(byte, received_at_ms);
  }
}

proxy::VisualAssistPacketV1 fusionPacket(std::uint32_t sequence,
                                         double velocity_x,
                                         double velocity_y) {
  proxy::VisualAssistPacketV1 packet;
  packet.sequence = sequence;
  packet.measured_at_us = sequence;
  packet.valid = true;
  packet.track_id = 44U;
  packet.requested_velocity_x_norm_per_s = velocity_x;
  packet.requested_velocity_y_norm_per_s = velocity_y;
  packet.direction_x = velocity_x;
  packet.direction_y = velocity_y;
  packet.requested_strength = 0.42;
  packet.confidence = 0.91;
  packet.target_distance_norm = 0.125;
  packet.measurement_age_ms = 0.0;
  packet.processing_latency_ms = 2.5;
  return packet;
}

void testMovementFusionGivesSameTickRecoilAxisPriority() {
  proxy::MovementConfig config;
  config.random_seed = 0x123456U;
  config.visual_assist.smoothing_retention = 0.0;
  config.visual_assist.counts_per_second_per_normalized_unit = 1000.0;
  config.visual_assist.maximum_counts_per_tick = 20.0;
  config.visual_assist.minimum_delay_ms = 0U;
  config.visual_assist.maximum_delay_ms = 0U;
  proxy::MovementEngine recoil_only(config);
  proxy::MovementEngine fused(config);
  proxy::ProfileState state(2U, true);
  constexpr std::uint8_t buttons = proxy::kButtonLeft | proxy::kButtonRight;

  auto packet = fusionPacket(1U, 0.0, 3.0);
  packet.requested_strength = 0.20;  // Keep the firing magnet boost inactive.
  fused.updateVisualPacket(packet, 1U);

  const auto expected_recoil = recoil_only.update(1000U, buttons, state);
  const auto combined = fused.update(1000U, buttons, state);
  // Same-direction recoil fully owns this tick; UART contributes only the
  // remainder and recoil itself is byte-for-byte unchanged.
  checkNear(combined.x, expected_recoil.x);
  checkNear(combined.y, expected_recoil.y);
}

void testV10OpposingAssistCannotHideSameTickRecoil() {
  proxy::MovementConfig config;
  config.random_seed = 0x123456U;
  config.visual_assist.smoothing_retention = 0.0;
  config.visual_assist.counts_per_second_per_normalized_unit = 1000.0;
  config.visual_assist.maximum_counts_per_tick = 20.0;
  config.visual_assist.minimum_delay_ms = 0U;
  config.visual_assist.maximum_delay_ms = 0U;
  proxy::MovementEngine recoil_only(config);
  proxy::MovementEngine fused(config);
  proxy::ProfileState state(2U, true);
  constexpr std::uint8_t buttons = proxy::kButtonLeft | proxy::kButtonRight;

  auto packet = fusionPacket(1U, 0.0, -3.0);
  packet.protocol_version = 2U;
  packet.magnet_capture = true;
  packet.direction_x = 0.0;
  packet.direction_y = -0.02;
  packet.capture_radius_norm = 0.03;
  packet.requested_strength = 0.20;
  fused.updateVisualPacket(packet, 1U);

  const auto expected_recoil = recoil_only.update(1000U, buttons, state);
  const auto combined = fused.update(1000U, buttons, state);
  CHECK(expected_recoil.y > 0.0);
  checkNear(combined.x, expected_recoil.x);
  checkNear(combined.y, expected_recoil.y);
}

proxy::MovementConfig geometryTestConfig() {
  proxy::MovementConfig config;
  config.visual_assist.smoothing_retention = 0.0;
  config.visual_assist.counts_per_second_per_normalized_unit = 1000.0;
  config.visual_assist.maximum_counts_per_tick = 20.0;
  config.visual_assist.minimum_delay_ms = 0U;
  config.visual_assist.maximum_delay_ms = 0U;
  config.developer.observation_ms = 0.0;
  return config;
}

void testDisabledRecoilDoesNotDisableVisionMovement() {
  proxy::MovementEngine engine(geometryTestConfig());
  proxy::ProfileState state(0U, false);
  auto packet = fusionPacket(1U, 3.0, 0.0);
  packet.protocol_version = 2U;
  packet.direction_x = 0.01;
  packet.capture_radius_norm = 0.0;
  engine.updateVisualPacket(packet, 1U);

  const auto movement = engine.update(1000U, proxy::kButtonRight, state);
  CHECK(movement.x > 0.0);
  checkNear(movement.y, 0.0);
}

void testV2PerMeasurementBudgetHasBoundedSoftTail() {
  proxy::MovementEngine engine(geometryTestConfig());
  proxy::ProfileState state(0U, true);
  auto packet = fusionPacket(1U, 4.0, 0.0);
  packet.protocol_version = 2U;
  packet.direction_x = 0.003;  // 3 counts main + 0.45 count soft tail.
  packet.capture_radius_norm = 0.0;
  engine.updateVisualPacket(packet, 1U);
  const auto first = engine.update(1000U, proxy::kButtonRight, state);
  CHECK(first.x > 0.0);
  CHECK(first.x <= 3.45 + 1e-9);
  const auto second = engine.update(2000U, proxy::kButtonRight, state);
  checkNear(second.x, 0.0);
}

void testV2MagnetSanitizesAwayUartThenReelsInward() {
  proxy::MovementEngine engine(geometryTestConfig());
  proxy::ProfileState state(0U, true);
  auto packet = fusionPacket(1U, -2.0, 0.0);
  packet.protocol_version = 2U;
  packet.magnet_capture = true;
  packet.direction_x = 0.01;  // Anchor is 10 converted counts to the right.
  packet.capture_radius_norm = 0.02;
  engine.updateVisualPacket(packet, 1U);
  const auto movement = engine.update(1000U, proxy::kButtonRight, state);
  CHECK(movement.x > 0.0);
  CHECK(movement.x <= 0.85 + 1e-9);
}

void testV101CenterPocketIsStillAtRest() {
  proxy::MovementEngine engine(geometryTestConfig());
  proxy::ProfileState state(0U, true);
  auto packet = fusionPacket(1U, 0.0, 0.0);
  packet.protocol_version = 2U;
  packet.magnet_capture = true;
  packet.direction_x = 0.002;  // 2 counts, inside 4-count pocket.
  packet.direction_y = 0.0;
  packet.capture_radius_norm = 0.02;
  packet.requested_strength = 0.0;
  engine.updateVisualPacket(packet, 1U);
  const auto movement = engine.update(1000U, proxy::kButtonRight, state);
  checkNear(movement.x, 0.0);
  checkNear(movement.y, 0.0);
}

void testV101CaptureDeletesTangentialSyntheticMotion() {
  proxy::MovementEngine engine(geometryTestConfig());
  proxy::ProfileState state(0U, true);
  auto packet = fusionPacket(1U, 0.0, 3.0);  // UART points tangentially down.
  packet.protocol_version = 2U;
  packet.magnet_capture = true;
  packet.direction_x = 0.01;  // Anchor is radially right.
  packet.direction_y = 0.0;
  packet.capture_radius_norm = 0.02;
  engine.updateVisualPacket(packet, 1U);
  const auto movement = engine.update(1000U, proxy::kButtonRight, state);
  CHECK(movement.x > 0.0);  // Bell-shaped reel remains radial.
  checkNear(movement.y, 0.0);
}

void testVisualFusionCombinesFractionalMovementOnce() {
  proxy::VisualAssistFusionConfig config;
  config.smoothing_retention = 0.0;
  config.counts_per_second_per_normalized_unit = 1000.0;
  config.minimum_delay_ms = 0U;
  config.maximum_delay_ms = 0U;
  proxy::VisualAssistFusion fusion(config);
  const auto packet = fusionPacket(1U, 2.0, -3.0);
  fusion.updatePacket(packet, 100U);

  const auto visual = fusion.tick(100U, proxy::kButtonRight);
  checkNear(visual.x, 2.0);
  checkNear(visual.y, -3.0);
  const auto snapshot = fusion.snapshot();
  CHECK_EQ(snapshot.sequence, 1U);
  CHECK_EQ(snapshot.track_id, 44U);
  checkNear(snapshot.requested_strength, 0.42);
  checkNear(snapshot.confidence, 0.91);

  proxy::MouseAccumulator accumulator;
  accumulator.ingest({10, 20, 0, proxy::kButtonRight});
  accumulator.addProcessedMovement(visual);
  const auto output = accumulator.peekReport();
  CHECK_EQ(output.x, 12);
  CHECK_EQ(output.y, 17);
  CHECK_EQ(output.buttons, proxy::kButtonRight);
}

void testVisualFusionDefaultsDoNotDelayFreshMeasurements() {
  const proxy::VisualAssistFusionConfig config;
  CHECK_EQ(config.minimum_delay_ms, 0U);
  CHECK_EQ(config.maximum_delay_ms, 0U);
}

void testVisualRetransmissionDoesNotPostponePendingMovement() {
  proxy::VisualAssistFusionConfig config;
  config.smoothing_retention = 0.0;
  config.counts_per_second_per_normalized_unit = 1000.0;
  config.minimum_delay_ms = 5U;
  config.maximum_delay_ms = 5U;
  proxy::VisualAssistFusion fusion(config);
  auto packet = fusionPacket(1U, 2.0, 0.0);
  packet.measured_at_us = 100U;

  fusion.updatePacket(packet, 1U);
  packet.sequence = 2U;  // Same camera measurement, transport retransmission.
  fusion.updatePacket(packet, 2U);
  const auto movement = fusion.tick(6U, proxy::kButtonRight);
  CHECK(movement.x > 0.0);
  checkNear(movement.y, 0.0);
}

void testVisualFusionDelayBoundsStalenessAndInvalidation() {
  proxy::VisualAssistFusionConfig config;
  config.smoothing_retention = 0.0;
  config.counts_per_second_per_normalized_unit = 1000.0;
  config.minimum_delay_ms = 15U;
  config.maximum_delay_ms = 15U;
  proxy::VisualAssistFusion fusion(config);

  auto packet = fusionPacket(1U, 1.0, 0.0);
  fusion.updatePacket(packet, 500U);
  checkNear(fusion.tick(514U, proxy::kButtonRight).x, 0.0);
  checkNear(fusion.tick(515U, proxy::kButtonRight).x, 1.0);

  packet.sequence = 2U;
  packet.measurement_age_ms = 90.0;  // Only 10 ms freshness remains.
  fusion.updatePacket(packet, 600U);
  checkNear(fusion.tick(615U, proxy::kButtonRight).x, 0.0);
  CHECK(!fusion.snapshot().has_packet);

  packet.sequence = 3U;
  packet.measurement_age_ms = 0.0;
  fusion.updatePacket(packet, 700U);
  packet.sequence = 4U;
  packet.valid = false;
  fusion.updatePacket(packet, 701U);
  CHECK_EQ(fusion.snapshot().pending_packets, 0U);
  CHECK(!fusion.snapshot().has_packet);
  checkNear(fusion.tick(800U, proxy::kButtonRight).x, 0.0);
}

void testVisualFusionRandomDelayNeverReplaysOlderSequence() {
  std::uint32_t seed = 1U;
  std::uint32_t first_delay = 0U;
  std::uint32_t second_delay = 0U;
  for (;; ++seed) {
    proxy::RandomStream reference(seed);
    first_delay = reference.next() % 16U;
    second_delay = reference.next() % 16U;
    if (100U + first_delay > 101U + second_delay) {
      break;
    }
  }

  proxy::VisualAssistFusionConfig config;
  config.smoothing_retention = 0.0;
  config.counts_per_second_per_normalized_unit = 1000.0;
  config.minimum_delay_ms = 0U;
  config.maximum_delay_ms = 15U;
  config.delay_random_seed = seed;
  proxy::VisualAssistFusion fusion(config);
  fusion.updatePacket(fusionPacket(10U, 1.0, 0.0), 100U);
  fusion.updatePacket(fusionPacket(11U, 2.0, 0.0), 101U);

  bool saw_newer = false;
  for (std::uint32_t now = 100U; now <= 116U; ++now) {
    fusion.tick(now, proxy::kButtonRight);
    const auto snapshot = fusion.snapshot();
    if (snapshot.has_packet && snapshot.sequence == 11U) {
      saw_newer = true;
    }
    if (saw_newer) {
      CHECK(snapshot.sequence != 10U);
    }
  }
  CHECK(saw_newer);
}

void testVisualFusionFiniteAttackReleaseAndBacklogAcceleration() {
  proxy::VisualAssistFusionConfig config;
  config.smoothing_retention = -1.0;
  config.attack_duration_ms = 5U;
  config.release_duration_ms = 2U;
  config.backlog_attack_duration_ms = 3U;
  config.counts_per_second_per_normalized_unit = 1000.0;
  config.maximum_counts_per_tick = 20.0;
  config.minimum_delay_ms = 0U;
  config.maximum_delay_ms = 0U;
  proxy::VisualAssistFusion fusion(config);

  fusion.updatePacket(fusionPacket(1U, 5.0, 0.0), 100U);
  for (std::uint32_t tick = 1U; tick <= 5U; ++tick) {
    checkNear(fusion.tick(99U + tick, proxy::kButtonRight).x,
              static_cast<double>(tick));
  }

  auto stop = fusionPacket(2U, 0.0, 0.0);
  fusion.updatePacket(stop, 110U);
  checkNear(fusion.tick(110U, proxy::kButtonRight).x, 2.5);
  checkNear(fusion.tick(111U, proxy::kButtonRight).x, 0.0);

  fusion.updatePacket(fusionPacket(3U, 5.0, 0.0), 120U);
  checkNear(fusion.tick(120U, proxy::kButtonRight).x, 1.0);
  fusion.updatePacket(fusionPacket(4U, 10.0, 0.0), 121U);
  const double accelerated_first =
      fusion.tick(121U, proxy::kButtonRight).x;
  CHECK(accelerated_first > 1.0);
  fusion.tick(122U, proxy::kButtonRight);
  checkNear(fusion.tick(123U, proxy::kButtonRight).x, 10.0);
}

void testVisualPacketGoldenDecodeAndValidation() {
  auto bytes = visualGoldenPacket();
  proxy::VisualAssistPacketV1 packet;
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(bytes.data(), bytes.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kNone);
  CHECK_EQ(packet.sequence, 0xFEDCBA98U);
  CHECK_EQ(packet.calculated_at_us, 1234567890123ULL);
  CHECK_EQ(packet.measured_at_us, 1234567889000ULL);
  CHECK(packet.valid);
  CHECK_EQ(packet.track_id, 0x1020304050607080ULL);
  checkNear(packet.requested_velocity_x_norm_per_s, 1.25, 1.0 / 8192.0);
  checkNear(packet.requested_velocity_y_norm_per_s, -0.75, 1.0 / 8192.0);
  checkNear(packet.direction_x, 0.6, 1.0 / 32767.0);
  checkNear(packet.direction_y, -0.8, 1.0 / 32767.0);
  checkNear(packet.requested_strength, 0.42, 1.0 / 65535.0);
  checkNear(packet.confidence, 0.91, 1.0 / 65535.0);
  checkNear(packet.target_distance_norm, 0.125, 1.0 / 32768.0);
  checkNear(packet.measurement_age_ms, 12.3, 0.051);
  checkNear(packet.processing_latency_ms, 4.7, 0.051);

  auto v2 = bytes;
  v2[2] = 2U;
  v2[3] = 0x03U;
  v2[10] = 0x00U;
  v2[11] = 0x10U;  // 4096 / 32768 = 0.125 normalized radius.
  rewriteVisualPacketCrc(&v2);
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(v2.data(), v2.size(), &packet),
           proxy::VisualPacketDecodeError::kNone);
  CHECK_EQ(packet.protocol_version, 2U);
  CHECK(packet.magnet_capture);
  checkNear(packet.capture_radius_norm, 0.125, 1.0 / 32768.0);

  auto v3 = v2;
  v3[2] = 3U;
  v3[3] = 0x1FU;  // valid, magnet, vision, fire enabled, eligible
  rewriteVisualPacketCrc(&v3);
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(v3.data(), v3.size(), &packet),
           proxy::VisualPacketDecodeError::kNone);
  CHECK_EQ(packet.protocol_version, 3U);
  CHECK(packet.vision_enabled);
  CHECK(packet.fire_enabled);
  CHECK(packet.fire_eligible);
  CHECK(!packet.fire_rearm);

  auto contradictory = v3;
  contradictory[3] = 0x10U;  // eligibility without valid/enabled gates
  rewriteVisualPacketCrc(&contradictory);
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(
               contradictory.data(), contradictory.size(), &packet),
           proxy::VisualPacketDecodeError::kInvalidFlagsOrReservedData);

  CHECK_EQ(proxy::decodeVisualAssistPacketV1(bytes.data(), bytes.size() - 1U,
                                             &packet),
           proxy::VisualPacketDecodeError::kWrongSize);
  auto invalid = bytes;
  invalid[0] ^= 0x01U;
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kBadMagic);
  invalid = bytes;
  invalid[2] = 4U;
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kUnsupportedVersion);
  invalid = bytes;
  invalid[8] = 43U;
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kBadPayloadLength);
  invalid = bytes;
  invalid[36] ^= 0x40U;
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kBadChecksum);

  invalid = bytes;
  invalid[3] |= 0x80U;
  rewriteVisualPacketCrc(&invalid);
  CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                             &packet),
           proxy::VisualPacketDecodeError::kInvalidFlagsOrReservedData);
  for (const std::size_t offset : {10U, 11U, 54U, 55U}) {
    invalid = bytes;
    invalid[offset] = 1U;
    rewriteVisualPacketCrc(&invalid);
    CHECK_EQ(proxy::decodeVisualAssistPacketV1(invalid.data(), invalid.size(),
                                               &packet),
             proxy::VisualPacketDecodeError::kInvalidFlagsOrReservedData);
  }
}

void testVisualReceiverSequenceFreshnessAndFailClosedState() {
  proxy::VisualAssistReceiver receiver({100U});
  CHECK_EQ(receiver.status(0U), proxy::VisualLinkStatus::kNoPacketYet);
  CHECK(!receiver.contributionValid(0U));

  auto packet = visualGoldenPacket();
  setVisualPacketSequence(&packet, 10U);
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1000U),
           proxy::VisualIngestResult::kAccepted);
  CHECK_EQ(receiver.status(1099U), proxy::VisualLinkStatus::kFresh);
  CHECK(receiver.contributionValid(1099U));
  CHECK_EQ(receiver.state(1099U).sequence, 10U);

  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1050U),
           proxy::VisualIngestResult::kRejectedDuplicate);
  CHECK_EQ(receiver.status(1050U),
           proxy::VisualLinkStatus::kDuplicateOrOutOfOrder);
  CHECK(!receiver.contributionValid(1050U));
  setVisualPacketSequence(&packet, 9U);
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1051U),
           proxy::VisualIngestResult::kRejectedOutOfOrder);
  CHECK(!receiver.contributionValid(1051U));

  setVisualPacketSequence(&packet, 11U);
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1060U),
           proxy::VisualIngestResult::kAccepted);
  CHECK(receiver.contributionValid(1159U));
  CHECK_EQ(receiver.status(1160U), proxy::VisualLinkStatus::kStaleExpired);
  CHECK(!receiver.contributionValid(1160U));
  CHECK(!receiver.state(1160U).valid);

  setVisualPacketSequence(&packet, 12U);
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1200U),
           proxy::VisualIngestResult::kAccepted);
  packet[36] ^= 0x01U;
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 1201U),
           proxy::VisualIngestResult::kRejectedBadPacket);
  CHECK_EQ(receiver.status(1201U),
           proxy::VisualLinkStatus::kRejectedBadPacket);
  CHECK(!receiver.contributionValid(1201U));
  CHECK_EQ(receiver.latestSequence(), 12U);
}

void testVisualReceiverSequenceAndClockWraparound() {
  proxy::VisualAssistReceiver receiver({100U});
  auto packet = visualGoldenPacket();
  for (const std::uint32_t sequence :
       {0xFFFFFFFEU, 0xFFFFFFFFU, 0U, 1U}) {
    setVisualPacketSequence(&packet, sequence);
    CHECK_EQ(receiver.ingest(packet.data(), packet.size(), sequence + 10U),
             proxy::VisualIngestResult::kAccepted);
    CHECK_EQ(receiver.latestSequence(), sequence);
  }
  setVisualPacketSequence(&packet, 0xFFFFFFFFU);
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 20U),
           proxy::VisualIngestResult::kRejectedOutOfOrder);

  receiver.reset();
  setVisualPacketSequence(&packet, 2U);
  constexpr std::uint32_t received = UINT32_MAX - 49U;
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), received),
           proxy::VisualIngestResult::kAccepted);
  CHECK_EQ(receiver.status(49U), proxy::VisualLinkStatus::kFresh);
  CHECK_EQ(receiver.status(50U), proxy::VisualLinkStatus::kStaleExpired);

  packet[3] = 0U;
  rewriteVisualPacketCrc(&packet);
  receiver.reset();
  CHECK_EQ(receiver.ingest(packet.data(), packet.size(), 0U),
           proxy::VisualIngestResult::kAccepted);
  CHECK_EQ(receiver.status(0U), proxy::VisualLinkStatus::kFresh);
  CHECK(!receiver.contributionValid(0U));
}

void testUartReceiverGoldenPartialBackToBackAndNoise() {
  teensy_proxy::UartReceiver receiver;
  receiver.reset();
  auto first = visualGoldenPacket();
  setVisualPacketSequence(&first, 1U);

  receiver.ingestByte(0x11U, 1000U);
  receiver.ingestByte(0xA5U, 1000U);
  receiver.ingestByte(0x00U, 1000U);
  CHECK(!receiver.hasPacket(1000U));
  feedUartBytes(&receiver, first, 1000U);
  CHECK(receiver.hasPacket(1000U));

  proxy::VisualAssistPacketV1 packet;
  CHECK(receiver.getPacket(1000U, &packet));
  CHECK_EQ(packet.sequence, 1U);
  CHECK(!receiver.getPacket(1000U, nullptr));

  auto second = visualGoldenPacket();
  setVisualPacketSequence(&second, 2U);
  auto third = visualGoldenPacket();
  setVisualPacketSequence(&third, 3U);
  feedUartBytes(&receiver, second, 1010U);
  feedUartBytes(&receiver, third, 1010U);
  CHECK_EQ(receiver.queuedPacketCount(1010U), 2U);
  CHECK(receiver.getPacket(1010U, &packet));
  CHECK_EQ(packet.sequence, 2U);
  CHECK(receiver.getPacket(1010U, &packet));
  CHECK_EQ(packet.sequence, 3U);
  CHECK_EQ(receiver.stats().frames_accepted, 3U);
  CHECK(receiver.stats().framing_resynchronizations >= 1U);
}

void testUartReceiverCorruptionResynchronizesAndRejectsSequenceErrors() {
  teensy_proxy::UartReceiver receiver;
  receiver.reset();
  auto damaged = visualGoldenPacket();
  setVisualPacketSequence(&damaged, 9U);
  damaged[30U] ^= 0x80U;
  auto valid = visualGoldenPacket();
  setVisualPacketSequence(&valid, 10U);

  std::vector<std::uint8_t> stream = damaged;
  stream.insert(stream.end(), valid.begin(), valid.end());
  feedUartBytes(&receiver, stream, 2000U);
  proxy::VisualAssistPacketV1 packet;
  CHECK(receiver.getPacket(2000U, &packet));
  CHECK_EQ(packet.sequence, 10U);
  CHECK_EQ(receiver.stats().checksum_failures, 1U);

  feedUartBytes(&receiver, valid, 2001U);
  CHECK_EQ(receiver.stats().duplicate_packets, 1U);
  auto older = visualGoldenPacket();
  setVisualPacketSequence(&older, 8U);
  feedUartBytes(&receiver, older, 2002U);
  CHECK_EQ(receiver.stats().out_of_order_packets, 1U);
  CHECK(!receiver.hasPacket(2002U));

  auto wrapped = visualGoldenPacket();
  receiver.reset();
  setVisualPacketSequence(&wrapped, 0xFFFFFFFFU);
  feedUartBytes(&receiver, wrapped, 2100U);
  CHECK(receiver.getPacket(2100U, &packet));
  setVisualPacketSequence(&wrapped, 0U);
  feedUartBytes(&receiver, wrapped, 2101U);
  CHECK(receiver.getPacket(2101U, &packet));
  CHECK_EQ(packet.sequence, 0U);
}

void testUartReceiverTruncationRecoveryFreshnessAndClockWrap() {
  teensy_proxy::UartReceiver receiver;
  receiver.reset();
  auto truncated = visualGoldenPacket();
  setVisualPacketSequence(&truncated, 20U);
  truncated.resize(23U);
  auto valid = visualGoldenPacket();
  setVisualPacketSequence(&valid, 21U);
  truncated.insert(truncated.end(), valid.begin(), valid.end());
  feedUartBytes(&receiver, truncated, 3000U);
  proxy::VisualAssistPacketV1 packet;
  CHECK(receiver.getPacket(3000U, &packet));
  CHECK_EQ(packet.sequence, 21U);

  auto stale = visualGoldenPacket();
  setVisualPacketSequence(&stale, 22U);
  setVisualPacketMeasurementAge(&stale, 100.0);
  feedUartBytes(&receiver, stale, 3010U);
  CHECK_EQ(receiver.stats().already_stale_packets, 1U);
  CHECK(!receiver.hasPacket(3010U));

  auto replayed_older = visualGoldenPacket();
  setVisualPacketSequence(&replayed_older, 21U);
  feedUartBytes(&receiver, replayed_older, 3011U);
  CHECK_EQ(receiver.stats().out_of_order_packets, 1U);

  auto fresh = visualGoldenPacket();
  setVisualPacketSequence(&fresh, 23U);
  feedUartBytes(&receiver, fresh, 3100U);
  CHECK(receiver.hasPacket(3199U));
  CHECK(!receiver.hasPacket(3200U));
  CHECK_EQ(receiver.stats().queued_packets_expired, 1U);

  receiver.reset();
  setVisualPacketSequence(&fresh, 24U);
  constexpr std::uint32_t received = UINT32_MAX - 49U;
  feedUartBytes(&receiver, fresh, received);
  CHECK(receiver.hasPacket(49U));
  CHECK(!receiver.hasPacket(50U));
}

void testUartReceiverQueueKeepsNewestFour() {
  teensy_proxy::UartReceiver receiver;
  receiver.reset();
  for (std::uint32_t sequence = 1U; sequence <= 6U; ++sequence) {
    auto packet = visualGoldenPacket();
    setVisualPacketSequence(&packet, sequence);
    feedUartBytes(&receiver, packet, 4000U);
  }
  CHECK_EQ(receiver.queuedPacketCount(4000U), 4U);
  CHECK_EQ(receiver.stats().queue_overflows, 2U);
  proxy::VisualAssistPacketV1 packet;
  for (std::uint32_t expected = 3U; expected <= 6U; ++expected) {
    CHECK(receiver.getPacket(4000U, &packet));
    CHECK_EQ(packet.sequence, expected);
  }
  CHECK(!receiver.getPacket(4000U, &packet));
}

void testUartReceiverFaultRevocationAndOneWaySequenceRecovery() {
  teensy_proxy::UartReceiver receiver;
  receiver.reset();
  auto packet = visualGoldenPacket();
  setVisualPacketSequence(&packet, 100U);
  feedUartBytes(&receiver, packet, 1000U);
  CHECK(receiver.contributionValid(1000U));

  auto corrupt = packet;
  corrupt[36U] ^= 0x01U;
  feedUartBytes(&receiver, corrupt, 1010U);
  CHECK(!receiver.contributionValid(1010U));
  CHECK_EQ(receiver.faultEvents(), 1U);

  setVisualPacketSequence(&packet, 101U);
  feedUartBytes(&receiver, packet, 1020U);
  CHECK(receiver.contributionValid(1020U));

  auto restarted = visualGoldenPacket();
  setVisualPacketSequence(&restarted, 1U);
  feedUartBytes(&receiver, restarted, 1500U);
  CHECK(!receiver.contributionValid(1500U));
  CHECK_EQ(receiver.stats().out_of_order_packets, 1U);

  // No reverse channel is needed: after one second without an accepted frame,
  // the next structurally valid packet establishes the new sequence epoch.
  setVisualPacketSequence(&restarted, 2U);
  feedUartBytes(&receiver, restarted, 2020U);
  CHECK(receiver.contributionValid(2020U));
  CHECK_EQ(receiver.stats().sequence_baseline_resets, 1U);
}

void testPhysicalMotionOverrideUsesTimedWindowAndHysteresis() {
  proxy::PhysicalMotionOverride detector({10U, 20.0, 5.0, 40U});
  detector.observe(19, 0, 0U);
  CHECK(!detector.suppressed());
  detector.observe(1, 0, 9U);
  CHECK(detector.suppressed());
  detector.update(19U);
  CHECK(detector.suppressed());
  detector.update(58U);
  CHECK(detector.suppressed());
  detector.update(59U);
  CHECK(!detector.suppressed());

  detector.observe(25, 0, 60U);
  CHECK(detector.suppressed());
  detector.reset();
  CHECK(!detector.suppressed());
  checkNear(detector.windowDistance(), 0.0);
}

proxy::VisualAssistPacketV1 firingPacket(std::uint64_t measurement,
                                         bool eligible,
                                         bool rearm = false) {
  proxy::VisualAssistPacketV1 packet;
  packet.protocol_version = 3U;
  packet.sequence = static_cast<std::uint32_t>(measurement);
  packet.measured_at_us = measurement;
  packet.valid = true;
  packet.vision_enabled = true;
  packet.fire_enabled = true;
  packet.fire_eligible = eligible;
  packet.fire_rearm = rearm;
  packet.confidence = 0.80;
  return packet;
}

void testVisionLmbOneFrameAutoTimingAndRearm() {
  proxy::VisionLmbEngine engine;
  auto packet = firingPacket(1000U, true);
  engine.ingestVisualPacket(packet, 10U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  CHECK_EQ(engine.snapshot().presses_started, 1U);
  engine.update(359U, proxy::kButtonRight);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  engine.update(360U, proxy::kButtonRight);
  CHECK_EQ(engine.syntheticButtons(), 0U);

  // A heartbeat carrying the consumed camera measurement cannot retrigger.
  engine.ingestVisualPacket(packet, 361U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK_EQ(engine.snapshot().presses_started, 1U);

  // AUTO rearms at its deadline; the next distinct eligible frame can begin
  // another hold without requiring an exaggerated exit.
  engine.ingestVisualPacket(firingPacket(2000U, true), 370U,
                            proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  CHECK_EQ(engine.snapshot().presses_started, 2U);
}

void testVisionLmbRmbFreshnessAndPhysicalOverlap() {
  proxy::VisionLmbEngine engine;
  auto packet = firingPacket(1000U, true);
  // A frame observed before RMB is pressed is consumed, never activated late.
  engine.ingestVisualPacket(packet, 10U, 0U, false);
  engine.update(11U, proxy::kButtonRight);
  engine.ingestVisualPacket(packet, 12U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);

  engine.ingestVisualPacket(firingPacket(2000U, true), 20U,
                            proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  engine.update(21U, proxy::kButtonRight | proxy::kButtonLeft);
  CHECK(engine.snapshot().physical_overlap_seen);
  engine.update(22U, proxy::kButtonRight);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK_EQ(engine.snapshot().releases_cancelled_by_physical, 1U);

  engine.ingestVisualPacket(firingPacket(3000U, false, true), 30U,
                            proxy::kButtonRight, false);
  engine.ingestVisualPacket(firingPacket(4000U, true), 31U,
                            proxy::kButtonRight, true);
  const auto due = engine.snapshot().release_due_ms;
  CHECK(due >= 46U);
  CHECK(due <= 66U);
  engine.update(32U, 0U);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK(engine.snapshot().armed);
}

void testVisionLmbConfidenceAndDisableFailClosed() {
  proxy::VisionLmbEngine engine;
  auto packet = firingPacket(1000U, true);
  packet.confidence = 0.499;
  engine.ingestVisualPacket(packet, 10U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);

  packet = firingPacket(1500U, true);
  packet.confidence = 0.50;
  engine.ingestVisualPacket(packet, 15U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  engine.reset();

  packet = firingPacket(2000U, true);
  engine.ingestVisualPacket(packet, 20U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  engine.invalidate();
  CHECK_EQ(engine.syntheticButtons(), 0U);
  // Recovery traffic repeating the last camera measurement cannot replay it.
  engine.ingestVisualPacket(packet, 21U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);

  packet = firingPacket(2500U, true);
  engine.ingestVisualPacket(packet, 22U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
  packet = {};
  packet.protocol_version = 3U;
  packet.measured_at_us = 3000U;
  packet.vision_enabled = true;
  packet.fire_enabled = false;
  engine.ingestVisualPacket(packet, 23U, proxy::kButtonRight, false);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  CHECK(engine.snapshot().armed);
}

void testV105DmrKeepsStrictReentry() {
  proxy::VisionLmbEngine engine;
  engine.ingestVisualPacket(firingPacket(1000U, true), 10U,
                            proxy::kButtonRight, true);
  const auto due = engine.snapshot().release_due_ms;
  CHECK(due >= 25U);
  CHECK(due <= 45U);
  engine.update(due, proxy::kButtonRight);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  engine.ingestVisualPacket(firingPacket(2000U, true), due + 1U,
                            proxy::kButtonRight, true);
  CHECK_EQ(engine.syntheticButtons(), 0U);
  engine.ingestVisualPacket(firingPacket(3000U, false, true), due + 2U,
                            proxy::kButtonRight, true);
  engine.ingestVisualPacket(firingPacket(4000U, true), due + 3U,
                            proxy::kButtonRight, true);
  CHECK_EQ(engine.syntheticButtons(), proxy::kButtonLeft);
}

void testV104ProfileCommandDecode() {
  std::uint8_t frame[32]{};
  frame[0] = 0xC3U;
  frame[1] = 0x3CU;
  frame[2] = 2U;
  frame[3] = 1U;
  frame[4] = 0x34U;
  frame[5] = 0x12U;
  frame[6] = 17U;
  frame[7] = 0x0FU;
  auto put16 = [&frame](std::size_t offset, std::uint16_t value) {
    frame[offset] = static_cast<std::uint8_t>(value);
    frame[offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
  };
  auto put32 = [&frame](std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4U; ++i)
      frame[offset + i] = static_cast<std::uint8_t>(value >> (8U * i));
  };
  put16(8U, 1250U);
  put16(10U, 725U);
  put16(12U, 150U);
  put16(14U, 5800U);
  put32(16U, 0x102A55U);
  put32(20U, 0x89ABCDEFU);
  put32(24U, 77U);
  frame[28] = 5U;
  put16(30U, proxy::visualAssistPacketCrc16(frame, 30U));

  teensy_proxy::UartReceiver receiver;
  for (const auto byte : frame) receiver.ingestByte(byte, 10U);
  teensy_proxy::ProfileCommand command;
  CHECK(receiver.getProfileCommand(&command));
  CHECK_EQ(command.version, 2U);
  CHECK_EQ(command.command_type, 1U);
  CHECK_EQ(command.sequence, 0x1234U);
  CHECK_EQ(command.profile_index, 17U);
  CHECK(command.dmr_mode);
  CHECK(command.horizontal_enabled);
  CHECK(command.horizontal_right);
  CHECK(command.occupied);
  checkNear(command.strength, 12.50);
  checkNear(command.dmr_strength, 7.25);
  checkNear(command.horizontal_strength, 1.50);
  checkNear(command.vision_scale, 0.58);
  CHECK_EQ(command.profile_id, 0x102A55U);
  CHECK_EQ(command.library_hash, 0x89ABCDEFU);
  CHECK_EQ(command.library_revision, 77U);
  CHECK_EQ(command.quick_order, 5U);
  CHECK(!receiver.getProfileCommand(&command));
}

void testDeveloperEngineTuningValidationAndPacketDecode() {
  proxy::DeveloperEngineTuning tuning;
  CHECK(proxy::validateDeveloperEngineTuning(tuning));
  CHECK(proxy::setDeveloperEngineSetting(
      &tuning,
      static_cast<std::uint8_t>(proxy::DeveloperEngineSetting::kSafeDeceleration),
      2.25));
  checkNear(tuning.safe_deceleration_counts_per_ms2, 2.25);
  CHECK(!proxy::setDeveloperEngineSetting(&tuning, 250U, 1.0));
  CHECK(!proxy::setDeveloperEngineSetting(
      &tuning,
      static_cast<std::uint8_t>(proxy::DeveloperEngineSetting::kMaximumJerk),
      -1.0));

  std::uint8_t frame[32]{};
  frame[0] = 0xC3U;
  frame[1] = 0x3CU;
  frame[2] = 2U;
  frame[3] = 6U;
  frame[4] = 0x78U;
  frame[5] = 0x56U;
  frame[6] = static_cast<std::uint8_t>(
      proxy::DeveloperEngineSetting::kMagnetOutwardDamping);
  const std::int32_t scaled_value = 7532;
  const std::uint32_t raw_value = static_cast<std::uint32_t>(scaled_value);
  for (std::size_t i = 0U; i < 4U; ++i) {
    frame[8U + i] = static_cast<std::uint8_t>(raw_value >> (8U * i));
    frame[12U + i] = static_cast<std::uint8_t>(91U >> (8U * i));
  }
  const auto crc = proxy::visualAssistPacketCrc16(frame, 30U);
  frame[30] = static_cast<std::uint8_t>(crc);
  frame[31] = static_cast<std::uint8_t>(crc >> 8U);

  teensy_proxy::UartReceiver receiver;
  for (const auto byte : frame) receiver.ingestByte(byte, 10U);
  teensy_proxy::ProfileCommand command;
  CHECK(receiver.getProfileCommand(&command));
  CHECK_EQ(command.command_type, 6U);
  CHECK_EQ(command.sequence, 0x5678U);
  CHECK_EQ(command.engine_setting_id, frame[6]);
  checkNear(command.engine_setting_value, 0.7532, 0.0001);
  CHECK_EQ(command.engine_tuning_revision, 91U);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1 && std::string(argv[1]) == "--dmr-regression") {
    testDmrQueueValveCatchupAndStrengthCarry();
    testDmrLocksProfileUntilSequenceDrains();
    testSyntheticClickWindowAndPhysicalOverlap();
    testDisabledMovementIsPurePassthrough();
    testSyntheticStateFailsClosedOnDisable();
    testMovementClockSurvivesMicrosRollover();
    testLongMovementGapFailsClosedUntilRearmed();
    testReceiverDisconnectQueuesRelease();
    std::cout << "DMR regression failures: " << g_failures << "\n";
    return g_failures ? 1 : 0;
  }
  testProfileDatabase();
  testQuickTapAdvances();
  testOneSecondHoldStartsBackwardRepeat();
  testFiveSecondHoldTogglesOnceWhileProfilesRepeat();
  testSparseLongHoldAcrossClockRollover();
  testReleaseRearmsAndWraps();
  testAggregationPreservesHighRateTotalsAndChunks();
  testGenericMouse16ReportEncoding();
  testFractionalCarry();
  testButtonEdgesAndMmbPassthrough();
  testHeldButtonStateSurvivesIdleAndNewMovement();
  testReceiverDisconnectQueuesRelease();
  testSchedulerRateAndRetrySafety();
  testSchedulerIdleThenNewMovement();
  testChunkDistributionIsExactAtOneMillisecond();
  testIndependentRandomStreams();
  testAutoImmediateResponseAndProfileLock();
  testAutoOneMillisecondMatchesLuaChunkTotalsAndCarry();
  testHorizontalFluidityBoundsAndRecenters();
  testProfileHorizontalLayersOverIndependentFluidity();
  testDmrQueueValveCatchupAndStrengthCarry();
  testDmrLocksProfileUntilSequenceDrains();
  testSyntheticClickWindowAndPhysicalOverlap();
  testDisabledMovementIsPurePassthrough();
  testSyntheticStateFailsClosedOnDisable();
  testMovementClockSurvivesMicrosRollover();
  testLongMovementGapFailsClosedUntilRearmed();
  testNormalizerMasksUnknownButtons();
  testVisualFusionCombinesFractionalMovementOnce();
  testVisualFusionDefaultsDoNotDelayFreshMeasurements();
  testVisualRetransmissionDoesNotPostponePendingMovement();
  testMovementFusionGivesSameTickRecoilAxisPriority();
  testV10OpposingAssistCannotHideSameTickRecoil();
  testV2PerMeasurementBudgetHasBoundedSoftTail();
  testV2MagnetSanitizesAwayUartThenReelsInward();
  testV101CenterPocketIsStillAtRest();
  testV101CaptureDeletesTangentialSyntheticMotion();
  testVisualFusionDelayBoundsStalenessAndInvalidation();
  testVisualFusionRandomDelayNeverReplaysOlderSequence();
  testVisualFusionFiniteAttackReleaseAndBacklogAcceleration();
  testVisualPacketGoldenDecodeAndValidation();
  testVisualReceiverSequenceFreshnessAndFailClosedState();
  testVisualReceiverSequenceAndClockWraparound();
  testUartReceiverGoldenPartialBackToBackAndNoise();
  testUartReceiverCorruptionResynchronizesAndRejectsSequenceErrors();
  testUartReceiverTruncationRecoveryFreshnessAndClockWrap();
  testUartReceiverQueueKeepsNewestFour();
  testUartReceiverFaultRevocationAndOneWaySequenceRecovery();
  testPhysicalMotionOverrideUsesTimedWindowAndHysteresis();
  testVisionLmbOneFrameAutoTimingAndRearm();
  testVisionLmbRmbFreshnessAndPhysicalOverlap();
  testVisionLmbConfidenceAndDisableFailClosed();
  testV105DmrKeepsStrictReentry();
  testV104ProfileCommandDecode();
  testDeveloperEngineTuningValidationAndPacketDecode();

  if (g_failures == 0) {
    std::cout << "PASS: " << g_checks << " checks\n";
    return 0;
  }
  std::cerr << "FAIL: " << g_failures << " of " << g_checks
            << " checks failed\n";
  return 1;
}
