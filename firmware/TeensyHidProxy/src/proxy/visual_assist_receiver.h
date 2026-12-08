#pragma once

#include <cstddef>
#include <cstdint>

namespace proxy {

constexpr std::size_t kVisualAssistPacketV1Size = 58U;

struct VisualAssistPacketV1 {
  std::uint8_t protocol_version = 1U;
  std::uint32_t sequence = 0U;
  std::uint64_t calculated_at_us = 0U;
  std::uint64_t measured_at_us = 0U;
  bool valid = false;
  bool magnet_capture = false;
  bool vision_enabled = false;
  bool fire_enabled = false;
  bool fire_eligible = false;
  bool fire_rearm = false;
  std::uint64_t track_id = 0U;
  double requested_velocity_x_norm_per_s = 0.0;
  double requested_velocity_y_norm_per_s = 0.0;
  double direction_x = 0.0;
  double direction_y = 0.0;
  double requested_strength = 0.0;
  double confidence = 0.0;
  double target_distance_norm = 0.0;
  double measurement_age_ms = 0.0;
  double processing_latency_ms = 0.0;
  double capture_radius_norm = 0.0;
};

enum class VisualPacketDecodeError : std::uint8_t {
  kNone,
  kWrongSize,
  kBadMagic,
  kUnsupportedVersion,
  kBadPayloadLength,
  kBadChecksum,
  kInvalidFlagsOrReservedData,
};

std::uint16_t visualAssistPacketCrc16(const std::uint8_t* data,
                                     std::size_t size);
VisualPacketDecodeError decodeVisualAssistPacketV1(
    const std::uint8_t* data, std::size_t size, VisualAssistPacketV1* packet);

enum class VisualLinkStatus : std::uint8_t {
  kNoPacketYet,
  kFresh,
  kStaleExpired,
  kRejectedBadPacket,
  kDuplicateOrOutOfOrder,
};

enum class VisualIngestResult : std::uint8_t {
  kAccepted,
  kRejectedBadPacket,
  kRejectedDuplicate,
  kRejectedOutOfOrder,
};

struct VisualAssistReceiverConfig {
  std::uint32_t stale_after_ms = 100U;
};

// Transport-neutral state holder. A future serial/UART/USB transport feeds
// complete packet bytes here; this class never creates movement or HID reports.
class VisualAssistReceiver {
 public:
  explicit VisualAssistReceiver(VisualAssistReceiverConfig config = {});

  VisualIngestResult ingest(const std::uint8_t* data, std::size_t size,
                            std::uint32_t received_at_ms);
  void reset();

  VisualLinkStatus status(std::uint32_t now_ms) const;
  VisualAssistPacketV1 state(std::uint32_t now_ms) const;
  bool contributionValid(std::uint32_t now_ms) const;
  bool hasAcceptedPacket() const { return has_packet_; }
  std::uint32_t latestSequence() const { return latest_.sequence; }
  std::uint32_t lastAcceptedAtMs() const { return last_accepted_at_ms_; }
  VisualPacketDecodeError lastDecodeError() const {
    return last_decode_error_;
  }

 private:
  static bool sequenceIsNewer(std::uint32_t candidate,
                              std::uint32_t reference);

  VisualAssistReceiverConfig config_;
  VisualAssistPacketV1 latest_;
  std::uint32_t last_accepted_at_ms_ = 0U;
  bool has_packet_ = false;
  VisualLinkStatus last_status_ = VisualLinkStatus::kNoPacketYet;
  VisualPacketDecodeError last_decode_error_ =
      VisualPacketDecodeError::kNone;
};

const char* toString(VisualPacketDecodeError error);
const char* toString(VisualLinkStatus status);

}  // namespace proxy
