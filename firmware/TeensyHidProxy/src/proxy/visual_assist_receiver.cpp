#include "visual_assist_receiver.h"

#include <algorithm>

namespace proxy {
namespace {

constexpr std::uint8_t kMagic0 = 0xA5U;
constexpr std::uint8_t kMagic1 = 0x5AU;
constexpr std::uint8_t kVersion1 = 1U;
constexpr std::uint8_t kVersion2 = 2U;
constexpr std::uint8_t kVersion3 = 3U;
constexpr std::uint8_t kValidFlag = 0x01U;
constexpr std::uint8_t kMagnetCaptureFlag = 0x02U;
constexpr std::uint8_t kVisionEnabledFlag = 0x04U;
constexpr std::uint8_t kFireEnabledFlag = 0x08U;
constexpr std::uint8_t kFireEligibleFlag = 0x10U;
constexpr std::uint8_t kFireRearmFlag = 0x20U;
constexpr std::uint16_t kPayloadSize = 44U;

std::uint16_t getU16(const std::uint8_t* data, std::size_t offset) {
  return static_cast<std::uint16_t>(data[offset]) |
         static_cast<std::uint16_t>(
             static_cast<std::uint16_t>(data[offset + 1U]) << 8U);
}

std::uint32_t getU32(const std::uint8_t* data, std::size_t offset) {
  std::uint32_t value = 0U;
  for (std::size_t i = 0U; i < 4U; ++i) {
    value |= static_cast<std::uint32_t>(data[offset + i]) << (i * 8U);
  }
  return value;
}

std::uint64_t getU64(const std::uint8_t* data, std::size_t offset) {
  std::uint64_t value = 0U;
  for (std::size_t i = 0U; i < 8U; ++i) {
    value |= static_cast<std::uint64_t>(data[offset + i]) << (i * 8U);
  }
  return value;
}

double signedValue(const std::uint8_t* data, std::size_t offset,
                   double scale) {
  const auto raw = static_cast<std::int16_t>(getU16(data, offset));
  return static_cast<double>(raw) / scale;
}

}  // namespace

std::uint16_t visualAssistPacketCrc16(const std::uint8_t* data,
                                     std::size_t size) {
  if (data == nullptr) {
    return 0U;
  }
  std::uint16_t crc = 0xFFFFU;
  for (std::size_t i = 0U; i < size; ++i) {
    crc ^= static_cast<std::uint16_t>(data[i]) << 8U;
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000U) != 0U
                ? static_cast<std::uint16_t>((crc << 1U) ^ 0x1021U)
                : static_cast<std::uint16_t>(crc << 1U);
    }
  }
  return crc;
}

VisualPacketDecodeError decodeVisualAssistPacketV1(
    const std::uint8_t* data, std::size_t size,
    VisualAssistPacketV1* packet) {
  if (data == nullptr || packet == nullptr ||
      size != kVisualAssistPacketV1Size) {
    return VisualPacketDecodeError::kWrongSize;
  }
  if (data[0] != kMagic0 || data[1] != kMagic1) {
    return VisualPacketDecodeError::kBadMagic;
  }
  if (data[2] != kVersion1 && data[2] != kVersion2 &&
      data[2] != kVersion3) {
    return VisualPacketDecodeError::kUnsupportedVersion;
  }
  if (getU16(data, 8U) != kPayloadSize) {
    return VisualPacketDecodeError::kBadPayloadLength;
  }
  if (getU16(data, size - 2U) !=
      visualAssistPacketCrc16(data, size - 2U)) {
    return VisualPacketDecodeError::kBadChecksum;
  }
  const std::uint8_t allowed_flags = data[2] == kVersion3
      ? static_cast<std::uint8_t>(
            kValidFlag | kMagnetCaptureFlag | kVisionEnabledFlag |
            kFireEnabledFlag | kFireEligibleFlag | kFireRearmFlag)
      : (data[2] == kVersion2
             ? static_cast<std::uint8_t>(kValidFlag | kMagnetCaptureFlag)
             : kValidFlag);
  const bool valid = (data[3] & kValidFlag) != 0U;
  const bool vision_enabled = (data[3] & kVisionEnabledFlag) != 0U;
  const bool fire_enabled = (data[3] & kFireEnabledFlag) != 0U;
  const bool fire_signal =
      (data[3] & (kFireEligibleFlag | kFireRearmFlag)) != 0U;
  if ((data[3] & static_cast<std::uint8_t>(~allowed_flags)) != 0U ||
      (data[2] == kVersion1 && (data[10] != 0U || data[11] != 0U)) ||
      (data[2] == kVersion3 && fire_signal &&
       (!valid || !vision_enabled || !fire_enabled)) ||
      data[54] != 0U ||
      data[55] != 0U) {
    return VisualPacketDecodeError::kInvalidFlagsOrReservedData;
  }

  VisualAssistPacketV1 decoded;
  decoded.protocol_version = data[2];
  decoded.sequence = getU32(data, 4U);
  decoded.calculated_at_us = getU64(data, 12U);
  decoded.measured_at_us = getU64(data, 20U);
  decoded.valid = (data[3] & kValidFlag) != 0U;
  decoded.magnet_capture =
      data[2] >= kVersion2 && (data[3] & kMagnetCaptureFlag) != 0U;
  decoded.vision_enabled =
      data[2] == kVersion3 && vision_enabled;
  decoded.fire_enabled = data[2] == kVersion3 && fire_enabled;
  decoded.fire_eligible =
      data[2] == kVersion3 && (data[3] & kFireEligibleFlag) != 0U;
  decoded.fire_rearm =
      data[2] == kVersion3 && (data[3] & kFireRearmFlag) != 0U;
  decoded.track_id = getU64(data, 28U);
  decoded.requested_velocity_x_norm_per_s =
      signedValue(data, 36U, 8192.0);
  decoded.requested_velocity_y_norm_per_s =
      signedValue(data, 38U, 8192.0);
  decoded.direction_x = signedValue(data, 40U, 32767.0);
  decoded.direction_y = signedValue(data, 42U, 32767.0);
  decoded.requested_strength = getU16(data, 44U) / 65535.0;
  decoded.confidence = getU16(data, 46U) / 65535.0;
  decoded.target_distance_norm = getU16(data, 48U) / 32768.0;
  decoded.measurement_age_ms = getU16(data, 50U) / 10.0;
  decoded.processing_latency_ms = getU16(data, 52U) / 10.0;
  decoded.capture_radius_norm =
      data[2] >= kVersion2 ? getU16(data, 10U) / 32768.0 : 0.0;
  *packet = decoded;
  return VisualPacketDecodeError::kNone;
}

VisualAssistReceiver::VisualAssistReceiver(VisualAssistReceiverConfig config)
    : config_(config) {
  config_.stale_after_ms =
      std::max<std::uint32_t>(1U, config_.stale_after_ms);
}

VisualIngestResult VisualAssistReceiver::ingest(const std::uint8_t* data,
                                                std::size_t size,
                                                std::uint32_t received_at_ms) {
  VisualAssistPacketV1 decoded;
  last_decode_error_ = decodeVisualAssistPacketV1(data, size, &decoded);
  if (last_decode_error_ != VisualPacketDecodeError::kNone) {
    last_status_ = VisualLinkStatus::kRejectedBadPacket;
    return VisualIngestResult::kRejectedBadPacket;
  }

  if (has_packet_) {
    if (decoded.sequence == latest_.sequence) {
      last_status_ = VisualLinkStatus::kDuplicateOrOutOfOrder;
      return VisualIngestResult::kRejectedDuplicate;
    }
    if (!sequenceIsNewer(decoded.sequence, latest_.sequence)) {
      last_status_ = VisualLinkStatus::kDuplicateOrOutOfOrder;
      return VisualIngestResult::kRejectedOutOfOrder;
    }
  }

  latest_ = decoded;
  last_accepted_at_ms_ = received_at_ms;
  has_packet_ = true;
  last_status_ = VisualLinkStatus::kFresh;
  last_decode_error_ = VisualPacketDecodeError::kNone;
  return VisualIngestResult::kAccepted;
}

void VisualAssistReceiver::reset() {
  latest_ = {};
  last_accepted_at_ms_ = 0U;
  has_packet_ = false;
  last_status_ = VisualLinkStatus::kNoPacketYet;
  last_decode_error_ = VisualPacketDecodeError::kNone;
}

VisualLinkStatus VisualAssistReceiver::status(std::uint32_t now_ms) const {
  if (has_packet_ && now_ms - last_accepted_at_ms_ >= config_.stale_after_ms) {
    return VisualLinkStatus::kStaleExpired;
  }
  return last_status_;
}

VisualAssistPacketV1 VisualAssistReceiver::state(std::uint32_t now_ms) const {
  VisualAssistPacketV1 result = latest_;
  if (!contributionValid(now_ms)) {
    result.valid = false;
  }
  return result;
}

bool VisualAssistReceiver::contributionValid(std::uint32_t now_ms) const {
  return has_packet_ && latest_.valid &&
         status(now_ms) == VisualLinkStatus::kFresh;
}

bool VisualAssistReceiver::sequenceIsNewer(std::uint32_t candidate,
                                           std::uint32_t reference) {
  return static_cast<std::int32_t>(candidate - reference) > 0;
}

const char* toString(VisualPacketDecodeError error) {
  switch (error) {
    case VisualPacketDecodeError::kNone: return "none";
    case VisualPacketDecodeError::kWrongSize: return "wrong_size";
    case VisualPacketDecodeError::kBadMagic: return "bad_magic";
    case VisualPacketDecodeError::kUnsupportedVersion:
      return "unsupported_version";
    case VisualPacketDecodeError::kBadPayloadLength:
      return "bad_payload_length";
    case VisualPacketDecodeError::kBadChecksum: return "bad_checksum";
    case VisualPacketDecodeError::kInvalidFlagsOrReservedData:
      return "invalid_flags_or_reserved_data";
  }
  return "unknown";
}

const char* toString(VisualLinkStatus status) {
  switch (status) {
    case VisualLinkStatus::kNoPacketYet: return "no_packet_yet";
    case VisualLinkStatus::kFresh: return "fresh";
    case VisualLinkStatus::kStaleExpired: return "stale_expired";
    case VisualLinkStatus::kRejectedBadPacket:
      return "rejected_bad_packet";
    case VisualLinkStatus::kDuplicateOrOutOfOrder:
      return "duplicate_or_out_of_order";
  }
  return "unknown";
}

}  // namespace proxy
