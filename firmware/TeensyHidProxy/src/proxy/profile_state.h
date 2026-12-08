#pragma once

#include <cstddef>
#include <cstdint>

#include "profile_database.h"

namespace proxy {

class ProfileState {
 public:
  explicit ProfileState(std::size_t initial_profile = 0,
                        bool initially_enabled = false);

  std::size_t index() const { return index_; }
  bool enabled() const { return enabled_; }
  std::uint32_t revision() const { return revision_; }
  const Profile& profile() const { return profileAt(index_); }

  bool changeProfile(int direction);
  bool selectProfile(std::size_t index);
  void toggleEnabled();
  void setEnabled(bool enabled);

 private:
  std::size_t index_ = 0;
  bool enabled_ = false;
  std::uint32_t revision_ = 0;
};

}  // namespace proxy
