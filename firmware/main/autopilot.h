#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Autonomous Show Mode state machine (runs on ESP32-S3 at 50 Hz / 20 ms ticks).
// Pure C++ with no hardware dependencies so native tests can verify it directly.
struct AutopilotAction {
  int targetSpeed = 0;
  uint8_t sfxClip = 0;     // 0=none, 1=whistle, 2=bell
  bool ensureMusic = false; // start jukebox if music isn't already playing
};

struct Autopilot {
  enum class Phase { Off, Departing, Cruising, Stopping, StationPause };
  Phase phase = Phase::Off;
  int target = 0;
  int cruiseLegs = 0;
  int legsBeforeStop = 2;
  uint8_t lastAmbient = 0;
  int64_t phaseEndMs = 0;
  int64_t nextAmbientMs = 0;
  uint32_t rng = 0x12345678u;

  uint32_t nextRand() {
    rng = rng * 1664525u + 1013904223u;
    return rng >> 8;
  }
  int randRange(int lo, int hi) {
    return lo + int(nextRand() % uint32_t(hi - lo + 1));
  }

  void stop() {
    phase = Phase::Off;
    target = 0;
  }

  AutopilotAction start(int64_t nowMs, uint32_t seed) {
    rng = seed ? seed : 0x20261224u;
    phase = Phase::Departing;
    target = 0;
    cruiseLegs = 0;
    legsBeforeStop = randRange(2, 3);
    lastAmbient = 1;
    phaseEndMs = nowMs + 900;
    nextAmbientMs = nowMs + randRange(30000, 50000);
    return {0, 1, true}; // departure whistle + start jukebox
  }

  AutopilotAction tick(int64_t nowMs, float currentSpeed, int baseSpeed,
                       int cap) {
    AutopilotAction out{target, 0, false};
    if (phase == Phase::Off)
      return out;
    const int safeBase = std::clamp(baseSpeed, 25, std::min(cap, 65));
    const int gentle = std::clamp(safeBase - 15, 20, cap);
    const int brisk = std::clamp(safeBase + 15, safeBase, std::min(cap, 70));

    switch (phase) {
    case Phase::Departing:
      target = 0;
      if (nowMs >= phaseEndMs) {
        phase = Phase::Cruising;
        target = safeBase;
        cruiseLegs = 1;
        phaseEndMs = nowMs + randRange(25000, 45000);
      }
      break;

    case Phase::Cruising:
      if (nowMs >= nextAmbientMs) {
        uint8_t pick = (lastAmbient == 1) ? 2 : ((nextRand() % 10 < 6) ? 1 : 2);
        lastAmbient = pick;
        out.sfxClip = pick;
        nextAmbientMs = nowMs + randRange(35000, 65000);
      }
      if (nowMs >= phaseEndMs) {
        if (cruiseLegs >= legsBeforeStop) {
          phase = Phase::Stopping;
          target = 0;
          out.sfxClip = 2; // arrival bell
        } else {
          ++cruiseLegs;
          // Shift smoothly to a different gentle/cruise/brisk tier.
          const int tiers[3] = {gentle, safeBase, brisk};
          int pick = tiers[nextRand() % 3];
          if (pick == target)
            pick = (target == safeBase) ? gentle : safeBase;
          target = pick;
          phaseEndMs = nowMs + randRange(25000, 45000);
        }
      }
      break;

    case Phase::Stopping:
      target = 0;
      if (std::abs(currentSpeed) < 0.5f) {
        phase = Phase::StationPause;
        phaseEndMs = nowMs + randRange(6000, 10000);
      }
      break;

    case Phase::StationPause:
      target = 0;
      if (nowMs >= phaseEndMs) {
        phase = Phase::Departing;
        cruiseLegs = 0;
        legsBeforeStop = randRange(2, 3);
        phaseEndMs = nowMs + 900;
        out.sfxClip = 1; // departure whistle
        lastAmbient = 1;
        nextAmbientMs = nowMs + randRange(35000, 60000);
      }
      break;

    case Phase::Off:
      break;
    }
    out.targetSpeed = target;
    return out;
  }
};
