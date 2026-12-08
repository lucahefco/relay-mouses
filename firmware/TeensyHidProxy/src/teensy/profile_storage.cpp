#include "profile_storage.h"

#include <Arduino.h>
#include <cstddef>
#include <EEPROM.h>

#include "../proxy/profile_database.h"
#include "../proxy/visual_assist_receiver.h"

namespace teensy_proxy {
namespace {

constexpr std::uint32_t kMagic = 0x36505254U;  // "TRP6"
constexpr std::uint8_t kVersion = 2U;
constexpr std::uint32_t kEngineMagic = 0x474E4544U;  // "DENG"
constexpr std::uint8_t kEngineVersion = 2U;
constexpr int kEngineTuningAddress = 2048;
constexpr std::size_t kEngineSettingCount = 17U;

struct StoredProfile {
  std::uint16_t strength_x100;
  std::uint16_t dmr_strength_x100;
  std::uint16_t horizontal_strength_x100;
  std::uint16_t vision_scale_x10000;
  std::uint32_t profile_id;
  std::uint8_t flags;
  std::uint8_t quick_order;
};

struct StoredProfiles {
  std::uint32_t magic;
  std::uint8_t version;
  std::uint8_t count;
  std::uint32_t library_hash;
  std::uint32_t library_revision;
  StoredProfile profiles[proxy::kMaximumProfiles];
  std::uint16_t crc;
};

std::uint32_t loaded_hash = 0U;
std::uint32_t loaded_revision = 0U;
std::uint32_t loaded_engine_revision = 0U;

struct StoredEngineTuning {
  std::uint32_t magic;
  std::uint8_t version;
  std::uint8_t count;
  std::uint16_t reserved;
  std::uint32_t revision;
  std::int32_t values_x10000[kEngineSettingCount];
  std::uint16_t crc;
};

std::uint16_t scaled100(double value) {
  value = value < 0.0 ? 0.0 : (value > 100.0 ? 100.0 : value);
  return static_cast<std::uint16_t>(value * 100.0 + 0.5);
}

std::uint16_t scaled10000(double value) {
  value = value < 0.10 ? 0.10 : (value > 4.0 ? 4.0 : value);
  return static_cast<std::uint16_t>(value * 10000.0 + 0.5);
}

std::uint16_t checksum(const StoredProfiles& stored) {
  return proxy::visualAssistPacketCrc16(
      reinterpret_cast<const std::uint8_t*>(&stored),
      offsetof(StoredProfiles, crc));
}

std::uint16_t engineChecksum(const StoredEngineTuning& stored) {
  return proxy::visualAssistPacketCrc16(
      reinterpret_cast<const std::uint8_t*>(&stored),
      offsetof(StoredEngineTuning, crc));
}

}  // namespace

bool loadStoredProfiles() {
  StoredProfiles stored{};
  EEPROM.get(0, stored);
  if (stored.magic != kMagic || stored.version != kVersion ||
      stored.count != proxy::profileCount() ||
      stored.crc != checksum(stored)) return false;
  for (std::size_t index = 0; index < stored.count; ++index) {
    const auto& item = stored.profiles[index];
    if (!proxy::updateProfileSettings(
            index, item.strength_x100 / 100.0, (item.flags & 0x01U) != 0U,
            item.dmr_strength_x100 / 100.0, (item.flags & 0x02U) != 0U,
            item.horizontal_strength_x100 / 100.0,
            (item.flags & 0x04U) != 0U
                ? proxy::HorizontalDirection::kRight
                : proxy::HorizontalDirection::kLeft,
            item.vision_scale_x10000 / 10000.0, item.profile_id,
            (item.flags & 0x08U) != 0U, item.quick_order)) return false;
  }
  loaded_hash = stored.library_hash;
  loaded_revision = stored.library_revision;
  return true;
}

bool saveStoredProfiles(std::uint32_t library_hash,
                        std::uint32_t library_revision) {
  StoredProfiles stored{};
  stored.magic = kMagic;
  stored.version = kVersion;
  stored.count = static_cast<std::uint8_t>(proxy::profileCount());
  stored.library_hash = library_hash;
  stored.library_revision = library_revision;
  for (std::size_t index = 0; index < proxy::profileCount(); ++index) {
    const auto& profile = proxy::profileAt(index);
    auto& item = stored.profiles[index];
    item.strength_x100 = scaled100(profile.strength);
    item.dmr_strength_x100 = scaled100(profile.dmr_strength);
    item.horizontal_strength_x100 = scaled100(profile.horizontal_strength);
    item.vision_scale_x10000 = scaled10000(profile.vision_scale);
    item.profile_id = profile.profile_id;
    item.flags = static_cast<std::uint8_t>(
        (profile.dmr_mode ? 0x01U : 0U) |
        (profile.horizontal_enabled ? 0x02U : 0U) |
        (profile.horizontal_direction == proxy::HorizontalDirection::kRight ? 0x04U : 0U) |
        (profile.occupied ? 0x08U : 0U));
    item.quick_order = profile.quick_order;
  }
  stored.crc = checksum(stored);
  EEPROM.put(0, stored);
  StoredProfiles verified{};
  EEPROM.get(0, verified);
  const bool valid = verified.magic == kMagic && verified.crc == checksum(verified);
  if (valid) { loaded_hash = library_hash; loaded_revision = library_revision; }
  return valid;
}

std::uint32_t storedProfileLibraryHash() { return loaded_hash; }
std::uint32_t storedProfileLibraryRevision() { return loaded_revision; }

bool loadStoredEngineTuning(proxy::DeveloperEngineTuning* tuning,
                            std::uint32_t* revision) {
  if (tuning == nullptr || revision == nullptr) return false;
  StoredEngineTuning stored{};
  EEPROM.get(kEngineTuningAddress, stored);
  if (stored.magic != kEngineMagic || stored.version != kEngineVersion ||
      stored.count != kEngineSettingCount ||
      stored.crc != engineChecksum(stored)) return false;
  proxy::DeveloperEngineTuning candidate{};
  for (std::size_t index = 0U; index < kEngineSettingCount; ++index) {
    if (!proxy::setDeveloperEngineSetting(
            &candidate, static_cast<std::uint8_t>(index + 1U),
            stored.values_x10000[index] / 10000.0)) return false;
  }
  if (!proxy::validateDeveloperEngineTuning(candidate)) return false;
  *tuning = candidate;
  *revision = stored.revision;
  loaded_engine_revision = stored.revision;
  return true;
}

bool saveStoredEngineTuning(const proxy::DeveloperEngineTuning& tuning,
                            std::uint32_t revision) {
  if (!proxy::validateDeveloperEngineTuning(tuning)) return false;
  StoredEngineTuning stored{};
  stored.magic = kEngineMagic;
  stored.version = kEngineVersion;
  stored.count = static_cast<std::uint8_t>(kEngineSettingCount);
  stored.revision = revision;
  for (std::size_t index = 0U; index < kEngineSettingCount; ++index) {
    const double value = proxy::developerEngineSettingValue(
        tuning, static_cast<std::uint8_t>(index + 1U));
    stored.values_x10000[index] = static_cast<std::int32_t>(
        value * 10000.0 + (value >= 0.0 ? 0.5 : -0.5));
  }
  stored.crc = engineChecksum(stored);
  EEPROM.put(kEngineTuningAddress, stored);
  StoredEngineTuning verified{};
  EEPROM.get(kEngineTuningAddress, verified);
  const bool valid = verified.magic == kEngineMagic &&
                     verified.version == kEngineVersion &&
                     verified.crc == engineChecksum(verified);
  if (valid) loaded_engine_revision = revision;
  return valid;
}

std::uint32_t storedEngineTuningRevision() {
  return loaded_engine_revision;
}

}  // namespace teensy_proxy
