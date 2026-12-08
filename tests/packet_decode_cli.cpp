#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "visual_assist_receiver.h"

namespace {

int hexDigit(char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  return -1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string hex = argv[1];
  if (hex.size() != proxy::kVisualAssistPacketV1Size * 2U) return 3;
  std::vector<std::uint8_t> bytes(proxy::kVisualAssistPacketV1Size);
  for (std::size_t index = 0; index < bytes.size(); ++index) {
    const int high = hexDigit(hex[index * 2U]);
    const int low = hexDigit(hex[index * 2U + 1U]);
    if (high < 0 || low < 0) return 4;
    bytes[index] = static_cast<std::uint8_t>((high << 4) | low);
  }

  proxy::VisualAssistPacketV1 packet;
  const auto result = proxy::decodeVisualAssistPacketV1(
      bytes.data(), bytes.size(), &packet);
  if (result != proxy::VisualPacketDecodeError::kNone) {
    std::cout << "error=" << proxy::toString(result) << '\n';
    return 5;
  }
  std::cout << std::setprecision(17)
            << "sequence=" << packet.sequence << '\n'
            << "calculated_at_us=" << packet.calculated_at_us << '\n'
            << "measured_at_us=" << packet.measured_at_us << '\n'
            << "version=" << static_cast<int>(packet.protocol_version) << '\n'
            << "valid=" << packet.valid << '\n'
            << "magnet_capture=" << packet.magnet_capture << '\n'
            << "vision_enabled=" << packet.vision_enabled << '\n'
            << "fire_enabled=" << packet.fire_enabled << '\n'
            << "fire_eligible=" << packet.fire_eligible << '\n'
            << "fire_rearm=" << packet.fire_rearm << '\n'
            << "track_id=" << packet.track_id << '\n'
            << "velocity_x=" << packet.requested_velocity_x_norm_per_s << '\n'
            << "velocity_y=" << packet.requested_velocity_y_norm_per_s << '\n'
            << "direction_x=" << packet.direction_x << '\n'
            << "direction_y=" << packet.direction_y << '\n'
            << "capture_radius=" << packet.capture_radius_norm << '\n'
            << "strength=" << packet.requested_strength << '\n'
            << "confidence=" << packet.confidence << '\n'
            << "distance=" << packet.target_distance_norm << '\n'
            << "age_ms=" << packet.measurement_age_ms << '\n'
            << "latency_ms=" << packet.processing_latency_ms << '\n';
  return 0;
}
