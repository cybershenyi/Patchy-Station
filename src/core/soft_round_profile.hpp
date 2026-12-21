#pragma once
#include <algorithm>
#include <cmath>

namespace patchy {
// Hardness zero: combine a small core with a broad, low-density halo.
// Both Metal kernels use the same powers and fused final addition.
inline constexpr float kSoftRoundShoulder = .664f;
inline constexpr float kSoftRoundReach = 2.6f * kSoftRoundShoulder;
inline float soft_round_scale(int radius) noexcept {
  const float shoulder = radius * kSoftRoundShoulder;
  return 1.f / (64.f * shoulder * shoulder);
}
// PhotoCraft Soft Round deposits overlapping stamps at 25% of diameter.
inline float spaced_round_profile(float distance_squared, float scale) noexcept {
  float f = std::max(0.f, std::fma(-distance_squared, scale, 1.f));
  for (int i = 0; i < 6; ++i) f *= f;
  return f;
}
inline float soft_round_profile(float distance_squared, float scale) noexcept {
  float f = std::max(0.f, std::fma(-distance_squared, scale, 1.f));
  for (int i = 0; i < 4; ++i) f *= f;
  const float halo = (f * f) * f;  // power 48
  const float middle = halo * halo;
  return std::fma(.6f, middle * middle, .4f * halo);
}
}
