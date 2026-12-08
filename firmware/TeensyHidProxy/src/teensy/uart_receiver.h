#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "../proxy/visual_assist_receiver.h"
#include "../proxy/physical_input_packet.h"

namespace teensy_proxy {

struct ProfileCommand {
  std::uint8_t version = 0U;
  std::uint8_t command_type = 0U;
  std::uint16_t sequence = 0U;
  std::uint8_t profile_index = 0U;
  bool dmr_mode = false;
  bool horizontal_enabled = false;
  bool horizontal_right = true;
  double strength = 0.0;
  double dmr_strength = 0.0;
  double horizontal_strength = 0.0;
  double vision_scale = 1.0;
  std::uint32_t profile_id = 0U;
  std::uint32_t library_hash = 0U;
  std::uint32_t library_revision = 0U;
  bool occupied = true;
  bool activate = false;
  std::uint8_t quick_order = 0xFFU;
  std::uint8_t engine_setting_id = 0U;
  double engine_setting_value = 0.0;
  std::uint32_t engine_tuning_revision = 0U;
};

struct UartReceiverStats {
  std::uint32_t bytes_received = 0U;
  std::uint32_t frames_accepted = 0U;
  std::uint32_t bad_frames = 0U;
  std::uint32_t decode_failures = 0U;
  std::uint32_t checksum_failures = 0U;
  std::uint32_t duplicate_packets = 0U;
  std::uint32_t out_of_order_packets = 0U;
  std::uint32_t already_stale_packets = 0U;
  std::uint32_t queued_packets_expired = 0U;
  std::uint32_t queue_overflows = 0U;
  std::uint32_t framing_resynchronizations = 0U;
  std::uint32_t sequence_baseline_resets = 0U;
  std::uint32_t service_budget_exhaustions = 0U;
};

// Non-blocking Serial1 adapter for the fixed VisualAssistPacketV1 stream.
//
// The queue is safe for the intended single-producer/single-consumer usage
// when service(), hasPacket(), and getPacket() all run from Arduino loop(). It
// is not generally thread- or ISR-safe; explicit synchronization is required
// if an interrupt or another execution context accesses the queue later.
class UartReceiver {
 public:
  static constexpr std::uint32_t kBaud = 921600U;
  static constexpr std::uint32_t kStaleAfterMs = 100U;
  static constexpr std::size_t kQueueCapacity = 4U;
  static constexpr std::size_t kProfileQueueCapacity = 16U;
  static constexpr std::size_t kServiceByteBudget = 256U;
  static constexpr std::uint32_t kSequenceResyncAfterMs = 1000U;

  using PhysicalCallback = void (*)(const relay::PhysicalInput&, std::uint32_t);
  void setPhysicalCallback(PhysicalCallback cb) { physical_callback_ = cb; }
  UartReceiver();

  void begin();
  void reset();

  // Reads only bytes that Serial1 already has buffered, then returns.
  void service(std::uint32_t now_ms);

  bool hasPacket(std::uint32_t now_ms) const;
  bool getPacket(std::uint32_t now_ms,
                 proxy::VisualAssistPacketV1* packet);
  bool getProfileCommand(ProfileCommand* command);
  bool contributionValid(std::uint32_t now_ms) const {
    return !link_faulted_ && receiver_.contributionValid(now_ms);
  }
  std::uint32_t faultEvents() const;

  // Feeds one already-available byte through the same parser used by
  // service(). Public to permit deterministic host tests and alternate byte
  // sources without mocking Arduino's HardwareSerial implementation.
  void ingestByte(std::uint8_t byte, std::uint32_t received_at_ms);

  const UartReceiverStats& stats() const { return stats_; }
  std::size_t queuedPacketCount(std::uint32_t now_ms) const;

 private:
  PhysicalCallback physical_callback_ = nullptr;
  struct QueuedPacket {
    proxy::VisualAssistPacketV1 packet;
    std::uint32_t received_at_ms = 0U;
  };

  void processCompletedFrame(std::uint32_t received_at_ms);
  void processProfileCommand(std::uint32_t received_at_ms);
  void recoverFramingAfterRejectedFrame(std::uint32_t received_at_ms);
  void enqueue(const proxy::VisualAssistPacketV1& packet,
               std::uint32_t received_at_ms);
  void discardExpired(std::uint32_t now_ms) const;
  static bool expired(std::uint32_t now_ms,
                      std::uint32_t received_at_ms);

  proxy::VisualAssistReceiver receiver_;
  std::array<std::uint8_t, proxy::kVisualAssistPacketV1Size> frame_{};
  std::size_t frame_size_ = 0U;
  std::size_t expected_frame_size_ = proxy::kVisualAssistPacketV1Size;
  std::array<ProfileCommand, kProfileQueueCapacity> profile_queue_{};
  std::size_t profile_queue_head_ = 0U;
  std::size_t profile_queue_size_ = 0U;

  mutable std::array<QueuedPacket, kQueueCapacity> queue_{};
  mutable std::size_t queue_head_ = 0U;
  mutable std::size_t queue_size_ = 0U;
  mutable UartReceiverStats stats_{};
  bool link_faulted_ = false;
};

}  // namespace teensy_proxy
