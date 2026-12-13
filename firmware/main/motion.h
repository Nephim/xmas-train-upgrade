#pragma once
// Battery readings are already scaled back to pack mV. Drive has tighter
// limits.
inline bool supplyPresent(int mv) { return mv >= 3000 && mv <= 4300; }

#include <algorithm>
#include <cmath>
#include <cstdint>

struct Drive {
  int target = 0;
  bool lamp = false, armed = false, emergency = true, connected = false;
  int64_t lastControl = 0;
  void stop(bool immediate) {
    armed = false;
    target = 0;
    lamp = false;
    emergency |= immediate;
  }
  void watchdog(bool fault, int64_t now, bool keepRunning = false) {
    if (fault) {
      stop(true);
      return;
    }
    if (!keepRunning && (!connected || now - lastControl >= 800000))
      stop(false);
  }
  bool command(int speed, int flags, bool fault, int64_t now,
               bool keepRunning = false) {
    watchdog(fault, now, keepRunning);
    if (flags & 2) {
      stop(true);
      return true;
    }
    if (!connected || fault || speed < -100 || speed > 100 || flags > 1 ||
        (!armed && !keepRunning && speed != 0))
      return false;
    armed = true;
    target = speed;
    lamp = flags & 1;
    lastControl = now;
    return true;
  }
};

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
  const float mag = std::min(std::abs(speed), 100.f);
  if (mag < 1.f)
    return 0;
  // Map 1..100% throttle to 160..800/1024 so low throttle immediately clears
  // motor stiction instead of stalling and whining.
  return static_cast<int>(160.f + mag * 6.4f);
}

struct Supply {
  float filtered, anchor;
  int idle = 0, absent = 0, badCount = 0;
  bool fault = false;
  explicit Supply(int mv)
      : filtered(supplyPresent(mv) ? mv : 3700), anchor(filtered) {}
  bool sample(int raw, bool motor, bool playing) {
    if (raw < 1500) {
      if (++absent >= 3)
        return true;
    } else {
      absent = 0;
      if (!motor && !playing) {
        if (idle < 10)
          ++idle;
        else {
          filtered += .10f * (raw - filtered);
          anchor = filtered;
        }
      } else {
        idle = 0;
        float comp = std::min(anchor, raw + (motor ? 90.f : 0.f) +
                                          (playing ? 30.f : 0.f));
        filtered += .004f * (comp - filtered);
      }
    }
    if (filtered < (fault ? 3450.f : 3300.f) || (raw > 0 && raw < 2950) ||
        raw > 4350) {
      if (badCount < 30)
        ++badCount;
      fault = badCount >= 30;
    } else {
      badCount = 0;
      fault = false;
    }
    return false;
  }
};
