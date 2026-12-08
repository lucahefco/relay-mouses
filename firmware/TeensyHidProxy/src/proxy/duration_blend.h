#pragma once

#include <cmath>
#include <cstdint>

namespace proxy {

// Exact first-order decay over elapsed time. alpha_reference describes one
// nominal interval, not one arbitrarily sized planning chunk. This is time
// normalization, not a claim that recoil is a model of human movement.
inline double durationAdjustedBlend(double alpha_reference,
                                    std::uint32_t elapsed_ms,
                                    std::uint32_t nominal_ms) {
  if (elapsed_ms == 0U || nominal_ms == 0U ||
      !std::isfinite(alpha_reference) || alpha_reference <= 0.0) return 0.0;
  if (alpha_reference >= 1.0) return 1.0;
  if (elapsed_ms == nominal_ms) return alpha_reference;
  // expm1/log1p preserve precision for small reference blends and intervals.
  return -std::expm1(std::log1p(-alpha_reference) *
                    (static_cast<double>(elapsed_ms) / nominal_ms));
}

}  // namespace proxy
