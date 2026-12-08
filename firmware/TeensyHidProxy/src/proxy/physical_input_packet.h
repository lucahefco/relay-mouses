#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace relay {
constexpr std::size_t kPhysicalPacketSize = 22;
enum class InputKind : std::uint8_t { Motion=1, Heartbeat=2, Release=3, SessionStart=4 };
struct PhysicalInput {
  InputKind kind = InputKind::Release;
  std::uint32_t sequence = 0;
  std::int32_t x = 0, y = 0;
  std::int16_t wheel = 0;
  std::uint8_t buttons = 0;
};
inline std::uint16_t crc16(const std::uint8_t* bytes, std::size_t size) {
  std::uint16_t crc = 0xFFFF;
  for (std::size_t i=0; i<size; ++i) {
    crc ^= static_cast<std::uint16_t>(bytes[i]) << 8;
    for (unsigned bit=0; bit<8; ++bit)
      crc = static_cast<std::uint16_t>((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
  }
  return crc;
}
inline std::uint32_t read32(const std::uint8_t* p) {
  return std::uint32_t(p[0]) | (std::uint32_t(p[1])<<8) |
         (std::uint32_t(p[2])<<16) | (std::uint32_t(p[3])<<24);
}
inline bool decodePhysical(const std::uint8_t* p, std::size_t size, PhysicalInput& output) {
  if (size != kPhysicalPacketSize || p[0]!=0xD4 || p[1]!=0x4D || p[2]!=1 ||
      p[3]<1 || p[3]>4 || p[18]>31 || p[19]!=0) return false;
  const auto expected = std::uint16_t(p[20]) | (std::uint16_t(p[21])<<8);
  if (crc16(p,20)!=expected) return false;
  PhysicalInput candidate;
  candidate.kind = static_cast<InputKind>(p[3]);
  candidate.sequence = read32(p+4);
  auto x=read32(p+8), y=read32(p+12);
  std::memcpy(&candidate.x,&x,sizeof(x));
  std::memcpy(&candidate.y,&y,sizeof(y));
  const std::uint16_t wheel = std::uint16_t(p[16]) | (std::uint16_t(p[17])<<8);
  std::memcpy(&candidate.wheel,&wheel,sizeof(wheel));
  candidate.buttons=p[18];
  if (candidate.kind != InputKind::Motion && (candidate.x || candidate.y || candidate.wheel)) return false;
  if ((candidate.kind == InputKind::Release || candidate.kind == InputKind::SessionStart) && candidate.buttons) return false;
  output=candidate;
  return true;
}

// Connection gate: an explicit start is required after timeout or release.
// Duplicate/out-of-order records never refresh the watchdog or replay motion.
class PhysicalSession {
 public:
  static constexpr std::uint32_t kTimeoutMs=100;
  bool accept(const PhysicalInput& packet, std::uint32_t now) {
    expire(now);
    if (packet.kind == InputKind::SessionStart) {
      if (active_) return false;
      active_=true; sequence_=packet.sequence; last_=now; return true;
    }
    if (!active_) return false;
    const auto delta=packet.sequence-sequence_;
    if (delta==0 || delta>=0x80000000U) return false;
    sequence_=packet.sequence; last_=now;
    if (packet.kind == InputKind::Release) active_=false;
    return true;
  }
  bool expire(std::uint32_t now) {
    if (active_ && std::uint32_t(now-last_)>=kTimeoutMs) {
      active_=false; return true;
    }
    return false;
  }
  bool active() const { return active_; }
 private:
  bool active_=false;
  std::uint32_t sequence_=0, last_=0;
};
}  // namespace relay
