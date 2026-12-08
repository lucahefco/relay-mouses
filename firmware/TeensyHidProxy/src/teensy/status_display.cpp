#include "status_display.h"

#if PROXY_ENABLE_ST7796_DISPLAY

#include <Arduino.h>
#include <SPI.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace teensy_proxy {
namespace {

constexpr std::uint16_t kBackground = RGB565_BLACK;
constexpr std::uint16_t kTitle = RGB565_CYAN;
constexpr std::uint16_t kEnabled = RGB565_GREEN;
constexpr std::uint16_t kDisabled = RGB565_RED;
constexpr std::uint16_t kBody = RGB565_WHITE;
constexpr std::uint16_t kSecondary = RGB565_YELLOW;
constexpr std::size_t kLineCharacters = 39;
constexpr std::size_t kDescriptionSegment = 38;

const char* uartStatusText(UartDisplayStatus status) {
  switch (status) {
    case UartDisplayStatus::kNoPacket: return "WAITING";
    case UartDisplayStatus::kFresh: return "FRESH";
    case UartDisplayStatus::kStale: return "STALE";
    case UartDisplayStatus::kBadPacket: return "BAD PACKET";
  }
  return "UNKNOWN";
}

}  // namespace

St7796StatusDisplay::St7796StatusDisplay()
    : bus_(hardware_config::kTftDataCommandPin,
           hardware_config::kTftChipSelectPin, &SPI, true),
      display_(&bus_, hardware_config::kTftResetPin, 1, false) {}

void St7796StatusDisplay::begin(const DisplaySnapshot& snapshot) {
  SPI.setSCK(hardware_config::kTftSckPin);
  SPI.setMOSI(hardware_config::kTftMosiPin);
  display_.begin(hardware_config::kTftSpiHz);
  display_.fillScreen(kBackground);  // Startup only, before the HID hot path.
  pending_ = snapshot;
  prepareDescription(snapshot.profile == nullptr ? "" :
                                                snapshot.profile->description);
  dirty_rows_ = kAllRowsMask;
  initialized_ = true;
}

void St7796StatusDisplay::request(const DisplaySnapshot& snapshot) {
  if (!initialized_) {
    pending_ = snapshot;
    return;
  }
  if (snapshot.enabled != pending_.enabled) {
    markRow(1);
  }
  if (snapshot.receiver_connected != pending_.receiver_connected) {
    markRow(2);
  }
  if (snapshot.uart_status != pending_.uart_status) {
    markRow(3);
  }
  if (snapshot.profile_index != pending_.profile_index ||
      snapshot.profile != pending_.profile) {
    for (std::uint8_t row = 4; row < kRowCount; ++row) {
      markRow(row);
    }
    prepareDescription(snapshot.profile == nullptr ? "" :
                                                  snapshot.profile->description);
  }
  // uart_sequence is retained in the snapshot for diagnostics, but does not
  // repaint the TFT at packet rate. Link state changes remain immediate.
  pending_ = snapshot;
}

void St7796StatusDisplay::service(std::uint32_t now_ms) {
  if (dirty_rows_ == 0U ||
      static_cast<std::int32_t>(now_ms - next_line_at_ms_) < 0) {
    return;
  }
  drawNextDirtyRow();  // At most one changed text row per service window.
  next_line_at_ms_ = now_ms + hardware_config::kTftLineIntervalMs;
}

void St7796StatusDisplay::drawNextDirtyRow() {
  char line[64]{};
  const auto* profile = pending_.profile;
  if (profile == nullptr) {
    dirty_rows_ = 0U;
    return;
  }

  std::uint8_t row = 0;
  while (row < kRowCount &&
         (dirty_rows_ & static_cast<std::uint16_t>(1U << row)) == 0U) {
    ++row;
  }
  if (row >= kRowCount) {
    dirty_rows_ = 0U;
    return;
  }
  dirty_rows_ &= static_cast<std::uint16_t>(~(1U << row));

  switch (row) {
    case 0:
      drawPaddedLine(6, 2, kTitle, "TEENSY HID PROXY V9.3");
      break;
    case 1:
      std::snprintf(line, sizeof(line), "ENGINE: %s",
                    pending_.enabled ? "ON" : "OFF");
      drawPaddedLine(32, 2, pending_.enabled ? kEnabled : kDisabled, line);
      break;
    case 2:
      std::snprintf(line, sizeof(line), "RECEIVER: %s",
                    pending_.receiver_connected ? "CONNECTED" : "WAITING");
      drawPaddedLine(54, 2,
                     pending_.receiver_connected ? kEnabled : kDisabled, line);
      break;
    case 3:
      std::snprintf(line, sizeof(line), "LAPTOP: %s",
                    uartStatusText(pending_.uart_status));
      drawPaddedLine(76, 2,
                     pending_.uart_status == UartDisplayStatus::kFresh
                         ? kEnabled
                         : kSecondary,
                     line);
      break;
    case 4:
      std::snprintf(line, sizeof(line), "PROFILE %u/%u: %s",
                    static_cast<unsigned>(pending_.profile_index + 1),
                    static_cast<unsigned>(proxy::profileCount()), profile->name);
      drawPaddedLine(104, 2, kBody, line);
      break;
    case 5:
      std::snprintf(line, sizeof(line), "MODE: %s",
                    profile->dmr_mode ? "DMR" : "AUTO");
      drawPaddedLine(126, 2, kSecondary, line);
      break;
    case 6:
      std::snprintf(line, sizeof(line), "STRENGTH: %.2f  DMR: %.2f",
                    profile->strength, profile->dmr_strength);
      drawPaddedLine(148, 2, kBody, line);
      break;
    case 7:
      drawPaddedLine(174, 2, kSecondary, "DESCRIPTION:");
      break;
    default:
      drawPaddedLine(static_cast<std::int16_t>(196 + (row - 8U) * 24U),
                     2, kBody, description_lines_[row - 8U]);
      break;
  }
}

void St7796StatusDisplay::prepareDescription(const char* description) {
  std::memset(description_lines_, 0, sizeof(description_lines_));
  const char* cursor = description == nullptr ? "" : description;
  for (std::uint8_t row = 0; row < kDescriptionRows && *cursor != '\0';
       ++row) {
    while (*cursor == ' ') {
      ++cursor;
    }
    const std::size_t remaining = std::strlen(cursor);
    std::size_t take = std::min(kDescriptionSegment, remaining);
    if (remaining > kDescriptionSegment) {
      std::size_t split = take;
      while (split > 0U && cursor[split] != ' ') {
        --split;
      }
      if (split > 0U) {
        take = split;
      }
    }
    std::memcpy(description_lines_[row], cursor, take);
    description_lines_[row][take] = '\0';
    cursor += take;
  }
}

void St7796StatusDisplay::drawPaddedLine(std::int16_t y, std::uint8_t size,
                                        std::uint16_t color,
                                        const char* text) {
  char padded[kLineCharacters + 1];
  std::memset(padded, ' ', kLineCharacters);
  padded[kLineCharacters] = '\0';
  const std::size_t copy_length =
      std::strlen(text) < kLineCharacters ? std::strlen(text) : kLineCharacters;
  std::memcpy(padded, text, copy_length);
  display_.setCursor(8, y);
  display_.setTextSize(size);
  display_.setTextColor(color, kBackground);
  display_.print(padded);
}

}  // namespace teensy_proxy

#endif  // PROXY_ENABLE_ST7796_DISPLAY
