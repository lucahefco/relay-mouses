#include "profile_database.h"

namespace proxy {
namespace {

#define P(name, desc, strength, dmr, dmr_strength, quick) \
  {name, desc, strength, dmr, dmr_strength, false, 0.0, \
   HorizontalDirection::kRight, 1.0, quick + 1U, true, quick}

Profile kProfiles[kMaximumProfiles] = {
    P("TCSG", "Original Profile 1 settings.", 30.0, true, 32.0, 0U),
    P("DMR 2", "417 | CAMRS | SR-25 | Mk 14 EBR | AR-15.50 | OTs-03", 5.0, true, 5.0, 1U),
    P("Lowest", "DP27", 4.0, false, 0.0, 2U),
    P("Very Low", "UMP45 | 9mm C1 | M12", 5.0, false, 0.0, 3U),
    P("Low", "Mk17 CQB", 6.0, false, 0.0, 4U),
    P("Low-Medium", "Commando 9 | PCX-33", 7.0, false, 0.0, 5U),
    P("Medium-Low", "M249 | AK-74M | MP5 | P90 | MP5SD | AUG A3", 8.0, false, 0.0, 6U),
    P("Medium", "556xi | AUG A2 ACOG | 552 Commando | PARA-308 | XK23 | SPSMG9 | FMG-9 | MP5K | 9x19VSN | MP7 | K1A | P10 RONI | AUG A2 | Spear .308", 9.0, false, 0.0, 7U),
    P("Medium-High", "6P41 | 416-C Carbine", 10.0, false, 0.0, 8U),
    P("High", "L85A2 | Reaper MK2 | G36C | G8A1 | PDW9 | T-95 LSW | C75 Auto | V308 | ARX200 | F90 | POF-9 | MPX | Vector .45 ACP | Scorpion EVO 3 A1 | ALDA 5.56 | Mx4 Storm | UZK50GI", 11.0, false, 0.0, 9U),
    P("Very High", "M4 | AR33 | Bearing 9 | AK-12 | C8-SFW | Type-89 | C7E | LMG-E | M762 | Spear .308 ACOG | M249 SAW | FMG-9 ACOG | MP7 ACOG | SC3000K | T-5 SMG", 12.0, false, 0.0, 10U),
    P("Extreme", "F2 | SMG-11 | R4-C", 13.0, false, 0.0, 11U),
    P("Highest", "SMG-12", 14.0, false, 0.0, 12U),
};
#undef P

void ensureDefaults() {
  static bool initialized = false;
  if (initialized) return;
  initialized = true;
  for (std::size_t index = 13U; index < kMaximumProfiles; ++index) {
    kProfiles[index] = {"Empty", "", 0.0, false, 0.0, false, 0.0,
                        HorizontalDirection::kRight, 1.0, 0U, false,
                        kNotInQuickRotation};
  }
}

}  // namespace

std::size_t profileCount() { return kMaximumProfiles; }

const Profile& profileAt(std::size_t index) {
  ensureDefaults();
  return kProfiles[index % kMaximumProfiles];
}

bool profileOccupied(std::size_t index) {
  ensureDefaults();
  return index < kMaximumProfiles && kProfiles[index].occupied;
}

bool updateProfileSettings(std::size_t index, double strength, bool dmr_mode,
                           double dmr_strength, bool horizontal_enabled,
                           double horizontal_strength,
                           HorizontalDirection horizontal_direction) {
  if (index >= kMaximumProfiles) return false;
  const auto& current = profileAt(index);
  return updateProfileSettings(index, strength, dmr_mode, dmr_strength,
                               horizontal_enabled, horizontal_strength,
                               horizontal_direction, current.vision_scale,
                               current.profile_id, current.occupied,
                               current.quick_order);
}

bool updateProfileSettings(std::size_t index, double strength, bool dmr_mode,
                           double dmr_strength, bool horizontal_enabled,
                           double horizontal_strength,
                           HorizontalDirection horizontal_direction,
                           double vision_scale, std::uint32_t profile_id,
                           bool occupied, std::uint8_t quick_order) {
  ensureDefaults();
  if (index >= kMaximumProfiles || strength < 0.0 || strength > 100.0 ||
      dmr_strength < 0.0 || dmr_strength > 100.0 ||
      horizontal_strength < 0.0 || horizontal_strength > 100.0 ||
      vision_scale < 0.10 || vision_scale > 4.0) return false;
  auto& profile = kProfiles[index];
  profile.strength = strength;
  profile.dmr_mode = dmr_mode;
  profile.dmr_strength = dmr_strength;
  profile.horizontal_enabled = horizontal_enabled;
  profile.horizontal_strength = horizontal_strength;
  profile.horizontal_direction = horizontal_direction;
  profile.vision_scale = vision_scale;
  profile.profile_id = profile_id;
  profile.occupied = occupied;
  profile.quick_order = occupied ? quick_order : kNotInQuickRotation;
  return true;
}

std::size_t nextQuickProfile(std::size_t current, int direction) {
  ensureDefaults();
  std::size_t forward = current, fallback = current;
  int forward_order = direction > 0 ? 256 : -1;
  int fallback_order = direction > 0 ? 256 : -1;
  const int current_order = current < kMaximumProfiles &&
                                    kProfiles[current].quick_order != kNotInQuickRotation
                                ? kProfiles[current].quick_order
                                : (direction > 0 ? -1 : 256);
  for (std::size_t i = 0; i < kMaximumProfiles; ++i) {
    const auto& p = kProfiles[i];
    if (!p.occupied || p.quick_order == kNotInQuickRotation) continue;
    const int order = p.quick_order;
    if (direction > 0) {
      if (order > current_order && order < forward_order) { forward_order = order; forward = i; }
      if (order < fallback_order) { fallback_order = order; fallback = i; }
    } else {
      if (order < current_order && order > forward_order) { forward_order = order; forward = i; }
      if (order > fallback_order) { fallback_order = order; fallback = i; }
    }
  }
  return forward_order == (direction > 0 ? 256 : -1) ? fallback : forward;
}

std::size_t wrapProfileIndex(std::int64_t index) {
  const auto count = static_cast<std::int64_t>(kMaximumProfiles);
  return static_cast<std::size_t>(((index % count) + count) % count);
}

}  // namespace proxy
