#pragma once

#include "../proxy/output_scheduler.h"

namespace teensy_proxy {

// Directly queues a standard Teensy mouse report when a TX descriptor is free.
// Unlike Mouse.move()/usb_mouse_move(), send() never waits for the PC.
class NonblockingUsbMouseSink final : public proxy::MouseReportSink {
 public:
  void begin();
  bool send(const proxy::OutputMouseReport& report) override;
};

}  // namespace teensy_proxy
