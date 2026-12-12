#pragma once
#include <algorithm>
#include <cmath>

// Rates are percentage points per second. Reverse always visits zero.
inline float advance(float speed, int target, int accel, int decel, int curve) {
  if (speed * target < 0)
    target = 0;
  const bool rising = std::abs(target) > std::abs(speed);
  float delta = (rising ? accel : decel) * 0.02f;
  const float x = std::abs(speed) / 100.f;
  if (curve == 1)
    delta *= 0.35f + 2.6f * x * (1 - x);
  if (curve == 2 && rising)
    delta *= 0.3f + 0.7f * x;
  return speed + std::clamp(target - speed, -delta, delta);
}
inline int duty(float speed) {
  return static_cast<int>(std::min(std::abs(speed), 100.f) *
                          5.f); // 500/1024 peak
}
