#pragma once

#include <cstddef>
#include <cstdint>

// Vision: Revamped developer engine central edit point for hardware assumptions and feature
// gates. The packaged build targets the confirmed XIITIA ST7796 display.
#ifndef PROXY_ENABLE_ST7796_DISPLAY
#define PROXY_ENABLE_ST7796_DISPLAY 0
#endif
#ifndef PROXY_ENABLE_SERIAL_DIAGNOSTICS
#define PROXY_ENABLE_SERIAL_DIAGNOSTICS 0
#endif

namespace hardware_config {

constexpr std::uint32_t kPcOutputIntervalUs = 1000;  // 1 kHz baseline.
constexpr std::uint32_t kMovementUpdateIntervalUs = 1000;
constexpr std::size_t kMaximumHostReportsPerLoop = 8U;
constexpr std::uint32_t kMmbCompensateAfterMs = 1000;
constexpr std::uint32_t kMmbBackwardRepeatMs = 333;
constexpr std::uint32_t kMmbToggleAfterMs = 0;  // Laptop key 1 owns toggle.
constexpr std::size_t kDefaultProfileIndex = 0;       // UI profile 1.
constexpr bool kInitiallyEnabled = false;

// V8.2 movement translation. User-facing profile values remain unchanged;
// these are only global calibration scales.
constexpr double kVerticalStrengthMultiplier = 1.0;
constexpr double kHorizontalStrengthMultiplier = 1.0;
constexpr double kDmrStrengthMultiplier = 1.0;
constexpr std::uint32_t kBaseDelayMs = 7;
constexpr bool kEnableMovementEngine = true;
constexpr std::uint32_t kMovementRandomSeed = 0x6D4F5645U;
// If loop service is delayed beyond this bound, movement fails closed instead
// of replaying stale button state or blocking USB host service.
constexpr std::uint32_t kMovementMaximumCatchupMs = 64;

// Laptop UART transport and response. These settings affect only laptop/UART
// assistance; natural mouse input and both recoil engines receive no added
// artificial delay. With an estimated 30 ms laptop pipeline plus 40 ms of
// physical/transport latency, 0..15 ms gives an estimated 70..85 ms total.
// Actual capture/USB buffering can raise that value; measure the assembled
// hardware rather than treating this estimate as a guarantee.
constexpr std::uint32_t kLaptopUartStaleAfterMs = 100;
constexpr std::uint32_t kUartArtificialDelayMinimumMs = 0;
constexpr std::uint32_t kUartArtificialDelayMaximumMs = 0;
constexpr std::uint32_t kUartAttackDurationMs = 2;
constexpr std::uint32_t kUartReleaseDurationMs = 1;
constexpr std::uint32_t kUartBacklogAttackDurationMs = 1;
// Keep the newest unique camera measurement as the local reference until the
// next measurement arrives. The separate 100 ms stale-link limit above is the
// fail-closed backstop if frames stop arriving altogether.
constexpr std::uint32_t kUartMaximumMeasurementHoldMs =
    kLaptopUartStaleAfterMs;
constexpr double kUartMinimumConfidence = 0.30;
// V9.3 used 150, which could produce only 330 counts/s with its 2.2-unit
// laptop cap. V9.4 uses the packet's full 3.95-unit range and a 600-count
// scale (2370 counts/s maximum); closed-loop laptop updates replace the plan
// continuously, while the 8-count/tick limiter remains the final bound.
constexpr double kUartCountsPerSecondPerNormalizedUnit = 600.0;
constexpr double kUartMaximumCountsPerTick = 8.0;
constexpr std::uint32_t kUartDelayRandomSeed = 0x091A7D31U;

// Intentional physical movement temporarily owns the pointer. Distance is the
// sum of natural HID motion over a real 10 ms window, never generated motion.
constexpr std::uint32_t kPhysicalOverrideWindowMs = 10U;
constexpr double kPhysicalOverrideSuppressDistance = 28.0;
constexpr double kPhysicalOverrideReleaseDistance = 8.0;
constexpr std::uint32_t kPhysicalOverrideReleaseQuietMs = 40U;

// Proposed Teensy 4.1 SPI0 wiring. Confirm the XIITIA board silk-screen before
// enabling the display: its SCL label means SPI SCK, and SDA means SPI MOSI.
constexpr std::uint8_t kTftSckPin = 13;
constexpr std::uint8_t kTftMosiPin = 11;
constexpr std::uint8_t kTftChipSelectPin = 10;
constexpr std::uint8_t kTftDataCommandPin = 9;
constexpr std::uint8_t kTftResetPin = 8;

// BL is intentionally not GPIO-driven until the module's backlight circuit
// and current draw are confirmed. Use a suitable resistor/transistor or the
// module's documented 3.3 V backlight connection.
constexpr std::int8_t kTftBacklightPin = -1;
constexpr std::uint32_t kTftSpiHz = 30000000;
constexpr std::uint32_t kTftLineIntervalMs = 8;
// TFT work is optional and only runs after the physical input path has been
// quiet for this long. A pending HID report always has priority.
constexpr std::uint32_t kTftInputQuietTimeMs = 5;

static_assert(kPcOutputIntervalUs > 0U, "HID interval must be non-zero");
static_assert(kMmbToggleAfterMs == 0U ||
                  kMmbCompensateAfterMs < kMmbToggleAfterMs,
              "MMB compensation must occur before the long-hold toggle");
static_assert(kMmbBackwardRepeatMs > 0U,
              "MMB backward repeat interval must be non-zero");
static_assert(kUartArtificialDelayMinimumMs <=
                  kUartArtificialDelayMaximumMs,
              "UART delay range is reversed");
static_assert(kUartArtificialDelayMaximumMs < kLaptopUartStaleAfterMs,
              "UART delay must leave time before packet expiry");
static_assert(kUartReleaseDurationMs <= kUartAttackDurationMs,
              "UART release should not feel slower than attack");

}  // namespace hardware_config
