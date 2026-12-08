#pragma once

#include <cstdint>

namespace proxy {

// Small deterministic PRNG used to give every movement subsystem its own
// stream. Advancing one stream can therefore never perturb another.
class RandomStream {
 public:
  static constexpr std::uint32_t kModulus = 2147483647U;

  explicit RandomStream(std::uint32_t seed = 1U,
                        std::uint32_t multiplier = 48271U);

  void seed(std::uint32_t seed_value);
  std::uint32_t next();
  std::int32_t uniform(std::int32_t minimum, std::int32_t maximum);

  std::uint32_t state() const { return state_; }

 private:
  std::uint32_t state_ = 1U;
  std::uint32_t multiplier_ = 48271U;
};

std::uint32_t deriveRandomSeed(std::uint32_t base_seed,
                               std::uint32_t stream_tag,
                               std::uint32_t profile_index,
                               std::uint32_t sequence,
                               std::uint32_t now_ms);

}  // namespace proxy
