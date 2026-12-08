#include "nonblocking_usb_mouse_sink.h"

#include <Arduino.h>
#include <cstring>
#include <usb_desc.h>
#include <usb_dev.h>
#include <usb_mouse.h>

#include "../proxy/generic_mouse16_report.h"

#if !defined(MOUSE_INTERFACE)
#error "TeensyHidProxy requires a USB Type that includes Mouse. Recommended now: Tools > USB Type > Keyboard + Mouse + Joystick. Optional later: custom Mouse Only."
#elif defined(USB_GENERIC_MOUSE16)
#pragma message("TeensyHidProxy: generic five-button 16-bit mouse USB mode")
#elif defined(USB_HID)
#pragma message("TeensyHidProxy: stock Keyboard + Mouse + Joystick USB mode")
#elif defined(USB_MOUSEONLY)
#pragma message("TeensyHidProxy: optional custom Mouse Only USB mode")
#else
#pragma message("TeensyHidProxy: compatible USB mode with Mouse interface")
#endif

namespace teensy_proxy {
namespace {

// Keep at most one report in flight. Host backpressure leaves counts in the
// accumulator instead of pre-queuing four dated reports in the USB controller.
constexpr std::uint8_t kTransferCount = 1;
constexpr std::uint8_t kReportSize = 6;
constexpr std::uint8_t kTransferBufferSize = 32;
#if defined(USB_GENERIC_MOUSE16)
static_assert(sizeof(proxy::OutputMouseAxis) == 2,
              "Generic Mouse 16-bit requires 16-bit output axes");
#else
static_assert(sizeof(proxy::OutputMouseAxis) == 1,
              "Stock Teensy mouse reports require 8-bit output axes");
#endif
static_assert(MOUSE_SIZE >= kReportSize,
              "Selected Teensy mouse endpoint is smaller than proxy report");

transfer_t g_transfers[kTransferCount]
    __attribute__((used, aligned(32)));
DMAMEM std::uint8_t g_buffers[kTransferCount][kTransferBufferSize]
    __attribute__((aligned(32)));
std::uint8_t g_head = 0;

}  // namespace

void NonblockingUsbMouseSink::begin() {
  std::memset(g_transfers, 0, sizeof(g_transfers));
  g_head = 0;
}

bool NonblockingUsbMouseSink::send(
    const proxy::OutputMouseReport& report) {
  if (!usb_configuration) {
    return false;
  }

  auto* transfer = &g_transfers[g_head];
  if ((usb_transfer_status(transfer) & 0x80U) != 0) {
    return false;  // Endpoint backpressure; accumulator retains the report.
  }

  auto* buffer = g_buffers[g_head];
#if defined(USB_GENERIC_MOUSE16)
  // Descriptor layout: five buttons + padding, int16 X, int16 Y, int8 wheel.
  // No report ID is present in the dedicated single-report interface.
  const auto bytes = proxy::packGenericMouse16Report(
      report.buttons, report.x, report.y, report.wheel);
  std::memcpy(buffer, bytes.data(), bytes.size());
#else
  buffer[0] = 1;  // Teensy generic mouse relative-report ID.
  buffer[1] = report.buttons & proxy::kSupportedButtons;
  buffer[2] = static_cast<std::uint8_t>(report.x);
  buffer[3] = static_cast<std::uint8_t>(report.y);
  buffer[4] = static_cast<std::uint8_t>(report.wheel);
  buffer[5] = 0;  // Horizontal wheel is intentionally not in the requirements.
#endif

  usb_prepare_transfer(transfer, buffer, kReportSize, 0);
  arm_dcache_flush_delete(buffer, kTransferBufferSize);
  usb_transmit(MOUSE_ENDPOINT, transfer);
  g_head = static_cast<std::uint8_t>((g_head + 1) % kTransferCount);
  return true;
}

}  // namespace teensy_proxy
