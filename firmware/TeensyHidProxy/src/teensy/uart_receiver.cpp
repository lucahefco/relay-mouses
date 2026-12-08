#include "uart_receiver.h"

#include <algorithm>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace teensy_proxy {
namespace {

constexpr std::uint8_t kMagic0 = 0xA5U;
constexpr std::uint8_t kMagic1 = 0x5AU;
constexpr std::uint8_t kProfileMagic0 = 0xC3U;
constexpr std::uint8_t kProfileMagic1 = 0x3CU;
constexpr std::size_t kProfileCommandSize = 16U;
constexpr std::size_t kProfileCommandV2Size = 32U;

std::uint16_t getU16(const std::uint8_t* data, std::size_t offset) {
  return static_cast<std::uint16_t>(data[offset]) |
         static_cast<std::uint16_t>(data[offset + 1U]) << 8U;
}

std::uint32_t getU32(const std::uint8_t* data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         static_cast<std::uint32_t>(data[offset + 1U]) << 8U |
         static_cast<std::uint32_t>(data[offset + 2U]) << 16U |
         static_cast<std::uint32_t>(data[offset + 3U]) << 24U;
}

std::int32_t getI32(const std::uint8_t* data, std::size_t offset) {
  return static_cast<std::int32_t>(getU32(data, offset));
}

}  // namespace

UartReceiver::UartReceiver()
    : receiver_(proxy::VisualAssistReceiverConfig{kStaleAfterMs}) {}

void UartReceiver::begin() {
  reset();
#if defined(ARDUINO)
  // Serial1's Teensy 4.1 default pins are RX1=0 and TX1=1. Select them
  // explicitly so a future board/configuration change cannot silently reroute
  // this transport.
  Serial1.setRX(0);
  Serial1.setTX(1);
  Serial1.begin(kBaud, SERIAL_8N1);
#endif
}

void UartReceiver::reset() {
  receiver_.reset();
  frame_.fill(0U);
  frame_size_ = 0U;
  expected_frame_size_ = frame_.size();
  profile_queue_.fill({});
  profile_queue_head_ = 0U;
  profile_queue_size_ = 0U;
  queue_.fill({});
  queue_head_ = 0U;
  queue_size_ = 0U;
  stats_ = {};
  link_faulted_ = false;
}

void UartReceiver::service(std::uint32_t now_ms) {
#if defined(ARDUINO)
  // Never wait for a future byte and never let a continuously refilled UART
  // monopolize the 1 kHz HID loop. The budget exceeds two milliseconds of
  // wire traffic at 921600 baud, so normal operation still drains promptly.
  std::size_t serviced = 0U;
  while (serviced < kServiceByteBudget && Serial1.available() > 0) {
    const int value = Serial1.read();
    if (value >= 0) {
      ingestByte(static_cast<std::uint8_t>(value), now_ms);
      ++serviced;
    }
  }
  if (serviced == kServiceByteBudget && Serial1.available() > 0) {
    ++stats_.service_budget_exhaustions;
  }
#else
  (void)now_ms;
#endif
}

bool UartReceiver::hasPacket(std::uint32_t now_ms) const {
  discardExpired(now_ms);
  return queue_size_ != 0U;
}

bool UartReceiver::getPacket(std::uint32_t now_ms,
                             proxy::VisualAssistPacketV1* packet) {
  if (packet == nullptr) {
    return false;
  }
  discardExpired(now_ms);
  if (queue_size_ == 0U) {
    return false;
  }

  *packet = queue_[queue_head_].packet;
  queue_head_ = (queue_head_ + 1U) % kQueueCapacity;
  --queue_size_;
  return true;
}

bool UartReceiver::getProfileCommand(ProfileCommand* command) {
  if (command == nullptr || profile_queue_size_ == 0U) {
    return false;
  }
  *command = profile_queue_[profile_queue_head_];
  profile_queue_head_ = (profile_queue_head_ + 1U) % kProfileQueueCapacity;
  --profile_queue_size_;
  return true;
}

void UartReceiver::ingestByte(std::uint8_t byte,
                              std::uint32_t received_at_ms) {
  ++stats_.bytes_received;

  if (frame_size_ == 0U) {
    if (byte == kMagic0 || byte == kProfileMagic0 || byte == 0xD4U) {
      frame_[0] = byte;
      frame_size_ = 1U;
    }
    return;
  }

  if (frame_size_ == 1U) {
    const bool vision_magic = frame_[0] == kMagic0 && byte == kMagic1;
    const bool profile_magic =
        frame_[0] == kProfileMagic0 && byte == kProfileMagic1;
    const bool physical_magic = frame_[0] == 0xD4U && byte == 0x4DU;
    if (vision_magic || profile_magic || physical_magic) {
      frame_[1] = byte;
      frame_size_ = 2U;
      expected_frame_size_ = physical_magic ? relay::kPhysicalPacketSize : (profile_magic ? kProfileCommandSize : frame_.size());
    } else if (byte == kMagic0 || byte == kProfileMagic0 || byte == 0xD4U) {
      // The new byte may itself be the start of the real packet.
      frame_[0] = byte;
      ++stats_.framing_resynchronizations;
    } else {
      frame_size_ = 0U;
      ++stats_.framing_resynchronizations;
    }
    return;
  }

  frame_[frame_size_++] = byte;
  if (frame_[0] == kProfileMagic0 && frame_size_ == 3U && frame_[2] == 2U) {
    expected_frame_size_ = kProfileCommandV2Size;
  }
  if (frame_size_ == expected_frame_size_) {
    if (frame_[0] == 0xD4U) {
      relay::PhysicalInput packet;
      if (relay::decodePhysical(frame_.data(), frame_size_, packet)) {
        if (physical_callback_) physical_callback_(packet, received_at_ms);
      } else {
        ++stats_.bad_frames;
        ++stats_.decode_failures;
        recoverFramingAfterRejectedFrame(received_at_ms);
        return;
      }
      frame_size_ = 0; expected_frame_size_ = frame_.size();
    } else if (frame_[0] == kProfileMagic0) {
      processProfileCommand(received_at_ms);
    } else {
      processCompletedFrame(received_at_ms);
    }
  }
}

void UartReceiver::processProfileCommand(std::uint32_t received_at_ms) {
  const std::size_t payload_size = expected_frame_size_ - 2U;
  const auto received_crc = getU16(frame_.data(), payload_size);
  const auto calculated_crc = proxy::visualAssistPacketCrc16(frame_.data(), payload_size);
  const bool legacy = frame_[2] == 1U && expected_frame_size_ == kProfileCommandSize &&
                      (frame_[3] == 1U || frame_[3] == 2U);
  const bool current = frame_[2] == 2U && expected_frame_size_ == kProfileCommandV2Size &&
                       frame_[3] >= 1U && frame_[3] <= 8U;
  if ((!legacy && !current) ||
      received_crc != calculated_crc) {
    ++stats_.bad_frames;
    ++stats_.decode_failures;
    if (received_crc != calculated_crc) {
      ++stats_.checksum_failures;
    }
    recoverFramingAfterRejectedFrame(received_at_ms);
    return;
  }
  const auto flags = frame_[7];
  ProfileCommand decoded{};
  decoded.version = frame_[2];
  decoded.command_type = frame_[3];
  decoded.sequence = getU16(frame_.data(), 4U);
  decoded.profile_index = frame_[6];
  decoded.dmr_mode = (flags & 0x01U) != 0U;
  decoded.horizontal_enabled = (flags & 0x02U) != 0U;
  decoded.horizontal_right = (flags & 0x04U) != 0U;
  decoded.occupied = legacy || (flags & 0x08U) != 0U;
  decoded.activate = (flags & 0x10U) != 0U;
  decoded.strength = getU16(frame_.data(), 8U) / 100.0;
  decoded.dmr_strength = getU16(frame_.data(), 10U) / 100.0;
  decoded.horizontal_strength = getU16(frame_.data(), 12U) / 100.0;
  if (current) {
    decoded.vision_scale = getU16(frame_.data(), 14U) / 10000.0;
    decoded.profile_id = getU32(frame_.data(), 16U);
    decoded.library_hash = getU32(frame_.data(), 20U);
    decoded.library_revision = getU32(frame_.data(), 24U);
    decoded.quick_order = frame_[28];
    if (decoded.command_type == 6U) {
      decoded.engine_setting_id = frame_[6];
      decoded.engine_setting_value = getI32(frame_.data(), 8U) / 10000.0;
      decoded.engine_tuning_revision = getU32(frame_.data(), 12U);
    }
  }
  if (profile_queue_size_ == kProfileQueueCapacity) {
    profile_queue_head_ = (profile_queue_head_ + 1U) % kProfileQueueCapacity;
    --profile_queue_size_;
    ++stats_.queue_overflows;
  }
  const std::size_t tail = (profile_queue_head_ + profile_queue_size_) % kProfileQueueCapacity;
  profile_queue_[tail] = decoded;
  ++profile_queue_size_;
  frame_size_ = 0U;
  expected_frame_size_ = frame_.size();
}

std::size_t UartReceiver::queuedPacketCount(std::uint32_t now_ms) const {
  discardExpired(now_ms);
  return queue_size_;
}

std::uint32_t UartReceiver::faultEvents() const {
  return stats_.bad_frames + stats_.duplicate_packets +
         stats_.out_of_order_packets + stats_.already_stale_packets;
}

void UartReceiver::processCompletedFrame(std::uint32_t received_at_ms) {
  proxy::VisualAssistPacketV1 decoded;
  const auto decode_result = proxy::decodeVisualAssistPacketV1(
      frame_.data(), frame_.size(), &decoded);
  if (decode_result != proxy::VisualPacketDecodeError::kNone) {
    link_faulted_ = true;
    ++stats_.bad_frames;
    ++stats_.decode_failures;
    if (decode_result == proxy::VisualPacketDecodeError::kBadChecksum) {
      ++stats_.checksum_failures;
    }
    recoverFramingAfterRejectedFrame(received_at_ms);
    return;
  }

  // The link is one-way, so a restarted laptop cannot negotiate a new
  // sequence epoch. After one second without an accepted packet, accept the
  // next structurally valid frame as the new baseline. Normal sequence and
  // duplicate protection remains strict while the stream is healthy.
  if (receiver_.hasAcceptedPacket() &&
      static_cast<std::uint32_t>(received_at_ms -
                                 receiver_.lastAcceptedAtMs()) >=
          kSequenceResyncAfterMs) {
    receiver_.reset();
    queue_.fill({});
    queue_head_ = 0U;
    queue_size_ = 0U;
    ++stats_.sequence_baseline_resets;
  }

  const auto result = receiver_.ingest(frame_.data(), frame_.size(),
                                       received_at_ms);
  frame_size_ = 0U;
  switch (result) {
    case proxy::VisualIngestResult::kAccepted:
      // Laptop and Teensy clocks have no synchronization contract. The
      // encoded measurement age can reject data that arrived stale, while
      // post-reception expiry below uses only Teensy-local millis(). Sequence
      // state is intentionally advanced first so replaying an older packet
      // cannot bypass freshness rejection.
      if (decoded.measurement_age_ms >=
          static_cast<double>(kStaleAfterMs)) {
        ++stats_.already_stale_packets;
        link_faulted_ = true;
        return;
      }
      enqueue(decoded, received_at_ms);
      ++stats_.frames_accepted;
      link_faulted_ = false;
      return;
    case proxy::VisualIngestResult::kRejectedDuplicate:
      ++stats_.duplicate_packets;
      link_faulted_ = true;
      return;
    case proxy::VisualIngestResult::kRejectedOutOfOrder:
      ++stats_.out_of_order_packets;
      link_faulted_ = true;
      return;
    case proxy::VisualIngestResult::kRejectedBadPacket:
      // The direct decode above should make this unreachable, but preserve a
      // fail-closed count if validation rules diverge in the future.
      ++stats_.bad_frames;
      ++stats_.decode_failures;
      link_faulted_ = true;
      return;
  }
}

void UartReceiver::recoverFramingAfterRejectedFrame(std::uint32_t received_at_ms) {
  // Replay the bounded rejected suffix, excluding its first byte. This handles
  // all packet types and even a complete shorter frame inside a damaged long
  // frame. Each nested rejection is strictly shorter than its parent (max 58
  // bytes); replay never reads Serial1 and never counts wire bytes twice.
  const auto rejected = frame_;
  const auto rejected_size = frame_size_;
  frame_size_ = 0U;
  expected_frame_size_ = frame_.size();
  ++stats_.framing_resynchronizations;
  for (std::size_t i = 1U; i < rejected_size; ++i) {
    --stats_.bytes_received;
    ingestByte(rejected[i], received_at_ms);
  }
}

void UartReceiver::enqueue(const proxy::VisualAssistPacketV1& packet,
                           std::uint32_t received_at_ms) {
  if (queue_size_ == kQueueCapacity) {
    queue_head_ = (queue_head_ + 1U) % kQueueCapacity;
    --queue_size_;
    ++stats_.queue_overflows;
  }
  const std::size_t tail = (queue_head_ + queue_size_) % kQueueCapacity;
  queue_[tail] = {packet, received_at_ms};
  ++queue_size_;
}

void UartReceiver::discardExpired(std::uint32_t now_ms) const {
  while (queue_size_ != 0U &&
         expired(now_ms, queue_[queue_head_].received_at_ms)) {
    queue_head_ = (queue_head_ + 1U) % kQueueCapacity;
    --queue_size_;
    ++stats_.queued_packets_expired;
  }
}

bool UartReceiver::expired(std::uint32_t now_ms,
                           std::uint32_t received_at_ms) {
  return static_cast<std::uint32_t>(now_ms - received_at_ms) >=
         kStaleAfterMs;
}

}  // namespace teensy_proxy

