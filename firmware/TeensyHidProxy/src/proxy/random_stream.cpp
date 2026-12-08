#include "random_stream.h"

namespace proxy {

RandomStream::RandomStream(std::uint32_t seed_value,
                           std::uint32_t multiplier)
    : multiplier_(multiplier == 0U ? 48271U : multiplier) {
  seed(seed_value);
}

void RandomStream::seed(std::uint32_t seed_value) {
  state_ = seed_value % kModulus;
  if (state_ == 0U) {
    state_ = 1U;
  }
}

std::uint32_t RandomStream::next() {
  state_ = static_cast<std::uint32_t>(
      (static_cast<std::uint64_t>(state_) * multiplier_) % kModulus);
  if (state_ == 0U) {
    state_ = 1U;
  }
  return state_;
}

std::int32_t RandomStream::uniform(std::int32_t minimum,
                                   std::int32_t maximum) {
  if (maximum < minimum) {
    const auto temporary = minimum;
    minimum = maximum;
    maximum = temporary;
  }
  const auto width = static_cast<std::uint32_t>(
      static_cast<std::int64_t>(maximum) - minimum + 1);
  return minimum + static_cast<std::int32_t>(next() % width);
}

std::uint32_t deriveRandomSeed(std::uint32_t base_seed,
                               std::uint32_t stream_tag,
                               std::uint32_t profile_index,
                               std::uint32_t sequence,
                               std::uint32_t now_ms) {
  std::uint64_t mixed = static_cast<std::uint64_t>(base_seed) +
                        static_cast<std::uint64_t>(stream_tag) * 104729ULL +
                        static_cast<std::uint64_t>(profile_index + 1U) *
                            130363ULL +
                        static_cast<std::uint64_t>(sequence + 1U) * 32452843ULL +
                        now_ms;
  auto seed = static_cast<std::uint32_t>(mixed % RandomStream::kModulus);
  return seed == 0U ? 1U : seed;
}

}  // namespace proxy
