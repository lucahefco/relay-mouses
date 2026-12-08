#pragma once

#include <cstddef>
#include <cstdint>

namespace proxy {

enum class HorizontalDirection : std::int8_t {
  kLeft = -1,
  kRight = 1,
};

struct Profile {
  const char* name;
  const char* description;
  double strength;
  bool dmr_mode;
  double dmr_strength;
  bool horizontal_enabled;
  double horizontal_strength;
  HorizontalDirection horizontal_direction;
  double vision_scale = 1.0;
  std::uint32_t profile_id = 0U;
  bool occupied = true;
  std::uint8_t quick_order = 0xFFU;
};

constexpr std::size_t kMaximumProfiles = 48U;
constexpr std::uint8_t kNotInQuickRotation = 0xFFU;

std::size_t profileCount();
const Profile& profileAt(std::size_t index);
bool profileOccupied(std::size_t index);
bool updateProfileSettings(std::size_t index, double strength, bool dmr_mode,
                           double dmr_strength, bool horizontal_enabled,
                           double horizontal_strength,
                           HorizontalDirection horizontal_direction);
bool updateProfileSettings(std::size_t index, double strength, bool dmr_mode,
                           double dmr_strength, bool horizontal_enabled,
                           double horizontal_strength,
                           HorizontalDirection horizontal_direction,
                           double vision_scale, std::uint32_t profile_id,
                           bool occupied, std::uint8_t quick_order);
std::size_t nextQuickProfile(std::size_t current, int direction);
std::size_t wrapProfileIndex(std::int64_t index);

}  // namespace proxy
