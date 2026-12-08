#include "profile_state.h"

namespace proxy {

ProfileState::ProfileState(std::size_t initial_profile, bool initially_enabled)
    : index_(wrapProfileIndex(static_cast<std::int64_t>(initial_profile))),
      enabled_(initially_enabled) {
  if (!profileOccupied(index_)) index_ = nextQuickProfile(index_, 1);
}

bool ProfileState::changeProfile(int direction) {
  if (direction == 0) {
    return false;
  }
  const auto next = nextQuickProfile(index_, direction);
  if (next == index_) {
    return false;
  }
  index_ = next;
  ++revision_;
  return true;
}

bool ProfileState::selectProfile(std::size_t index) {
  if (index >= profileCount() || !profileOccupied(index)) return false;
  const auto next = index;
  if (next == index_) {
    return false;
  }
  index_ = next;
  ++revision_;
  return true;
}

void ProfileState::toggleEnabled() {
  enabled_ = !enabled_;
  ++revision_;
}

void ProfileState::setEnabled(bool enabled) {
  if (enabled_ != enabled) {
    enabled_ = enabled;
    ++revision_;
  }
}

}  // namespace proxy
