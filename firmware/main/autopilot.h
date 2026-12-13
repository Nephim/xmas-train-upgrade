#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Autonomous Show Mode state machine (runs on ESP32-S3 at 50 Hz / 20 ms ticks).
// Pure C++ with no hardware dependencies so native tests can verify it
// directly.
struct Journey {
  uint8_t preset = 0, minutes = 0, pause = 0, reverse = 0;
  bool valid() const {
    return preset <= 4 &&
           (minutes == 0 || minutes == 15 || minutes == 30 || minutes == 60) &&
           (!pause || (pause >= 5 && pause <= 60)) && reverse <= 1;
  }
};

struct AutopilotAction {
  int targetSpeed = 0;
  uint8_t sfxClip = 0;      // 0=none, 1=whistle, 2=bell
  bool ensureMusic = false; // start jukebox if music isn't already playing
};

struct Autopilot {
  enum class Phase { Off, Departing, Cruising, Stopping, StationPause };
  Phase phase = Phase::Off;
  Journey options{};
  int direction = 1;
  int64_t deadline = 0;
  int legDuration() {
    switch (options.preset) {
    case 1:
      return randRange(20000, 30000);
    case 2:
      return randRange(40000, 60000);
    case 3:
      return randRange(15000, 25000);
    case 4:
      return 20000;
    default:
      return randRange(25000, 45000);
    }
  }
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

  AutopilotAction start(int64_t nowMs, uint32_t seed, Journey config = {}) {
    options = config;
    direction = 1;
    deadline = options.minutes ? nowMs + options.minutes * 60000 : 0;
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
    AutopilotAction out{0, 0, false};
    if (phase == Phase::Off)
      return out;
    if (deadline && nowMs >= deadline) {
      stop();
      return out;
    }
    const int offset[] = {0, -12, -6, 12, 0};
    const int safeBase = std::clamp(baseSpeed + offset[options.preset],
                                    std::min(25, cap), std::min(cap, 70));
    const int gentle = std::clamp(safeBase - 15, 20, cap);
    const int brisk = std::clamp(safeBase + 15, safeBase, std::min(cap, 70));

    switch (phase) {
    case Phase::Departing:
      target = 0;
      if (nowMs >= phaseEndMs) {
        phase = Phase::Cruising;
        target = safeBase;
        cruiseLegs = 1;
        phaseEndMs = nowMs + legDuration();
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
          if (options.preset == 4)
            out.sfxClip = 1;
          // Shift smoothly to a different gentle/cruise/brisk tier.
          const int tiers[3] = {gentle, safeBase, brisk};
          int pick = tiers[nextRand() % 3];
          if (pick == target)
            pick = (target == safeBase) ? gentle : safeBase;
          target = pick;
          phaseEndMs = nowMs + legDuration();
        }
      }
      break;

    case Phase::Stopping:
      target = 0;
      if (std::abs(currentSpeed) < 0.5f) {
        phase = Phase::StationPause;
        phaseEndMs = nowMs + (options.pause ? options.pause * 1000
                                            : randRange(6000, 10000));
      }
      break;

    case Phase::StationPause:
      target = 0;
      if (nowMs >= phaseEndMs) {
        if (options.reverse)
          direction *= -1;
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
    out.targetSpeed = direction * std::min(target, cap);
    return out;
  }
};
