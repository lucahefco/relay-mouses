#pragma once

#include <cstddef>
#include <cstdint>

#include "../../HardwareConfig.h"
#include "../proxy/profile_state.h"

#if PROXY_ENABLE_ST7796_DISPLAY
#include <Arduino_GFX_Library.h>
#endif

namespace teensy_proxy {

enum class UartDisplayStatus : std::uint8_t {
  kNoPacket,
  kFresh,
  kStale,
  kBadPacket,
};

struct DisplaySnapshot {
  const proxy::Profile* profile = nullptr;
  std::size_t profile_index = 0;
  bool enabled = false;
  bool receiver_connected = false;
  UartDisplayStatus uart_status = UartDisplayStatus::kNoPacket;
  std::uint32_t uart_sequence = 0U;
};

inline DisplaySnapshot makeDisplaySnapshot(const proxy::ProfileState& state,
                                           bool receiver_connected,
                                           UartDisplayStatus uart_status =
                                               UartDisplayStatus::kNoPacket,
                                           std::uint32_t uart_sequence = 0U) {
  return {&state.profile(), state.index(), state.enabled(),
          receiver_connected, uart_status, uart_sequence};
}

class NullStatusDisplay {
 public:
  void begin(const DisplaySnapshot&) {}
  void request(const DisplaySnapshot&) {}
  void service(std::uint32_t) {}
};

#if PROXY_ENABLE_ST7796_DISPLAY
class St7796StatusDisplay {
 public:
  St7796StatusDisplay();
  void begin(const DisplaySnapshot& snapshot);
  void request(const DisplaySnapshot& snapshot);
  void service(std::uint32_t now_ms);

 private:
  static constexpr std::uint8_t kRowCount = 13;
  static constexpr std::uint8_t kDescriptionRows = 5;
  static constexpr std::uint16_t kAllRowsMask =
      static_cast<std::uint16_t>((1U << kRowCount) - 1U);

  void drawNextDirtyRow();
  void drawPaddedLine(std::int16_t y, std::uint8_t size, std::uint16_t color,
                      const char* text);
  void prepareDescription(const char* description);
  void markRow(std::uint8_t row) {
    dirty_rows_ |= static_cast<std::uint16_t>(1U << row);
  }

  Arduino_HWSPI bus_;
  Arduino_ST7796 display_;
  DisplaySnapshot pending_{};
  char description_lines_[kDescriptionRows][40]{};
  std::uint32_t next_line_at_ms_ = 0;
  std::uint16_t dirty_rows_ = 0U;
  bool initialized_ = false;
};

using ActiveStatusDisplay = St7796StatusDisplay;
#else
using ActiveStatusDisplay = NullStatusDisplay;
#endif

}  // namespace teensy_proxy
