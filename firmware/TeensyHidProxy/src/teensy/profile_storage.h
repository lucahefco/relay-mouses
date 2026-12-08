#pragma once

#include <cstdint>

#include "../proxy/movement_engine.h"

namespace teensy_proxy {

// Loads checksum-validated settings saved by an earlier explicit laptop Save.
bool loadStoredProfiles();

// Persists the complete numeric profile table. Names/descriptions remain in
// laptop profiles.json and do not consume Teensy EEPROM.
bool saveStoredProfiles(std::uint32_t library_hash,
                        std::uint32_t library_revision);
std::uint32_t storedProfileLibraryHash();
std::uint32_t storedProfileLibraryRevision();

// Developer-only engine defaults use a separate versioned EEPROM record so a
// tuning experiment can never corrupt the recoil profile library.
bool loadStoredEngineTuning(proxy::DeveloperEngineTuning* tuning,
                            std::uint32_t* revision);
bool saveStoredEngineTuning(const proxy::DeveloperEngineTuning& tuning,
                            std::uint32_t revision);
std::uint32_t storedEngineTuningRevision();

}  // namespace teensy_proxy
