#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace check {
enum class Test { None, Wake, Tone, Forward, Reverse, Beep, Kick, Run, Hz2, Hz4, Hz8, Hz20 };
inline unsigned motorHz(Test t) {
  switch (t) {
    case Test::Hz2: return 2000;
    case Test::Hz4: return 4000;
    case Test::Hz8: return 8000;
    case Test::Hz20: return 20000;
    default: return 1000;
  }
}
inline const char *name(Test t) {
  switch (t) {
    case Test::Wake: return "wake";
    case Test::Tone: return "tone";
    case Test::Forward: return "forward";
    case Test::Reverse: return "reverse";
    case Test::Beep: return "beep";
    case Test::Kick: return "kick";
    case Test::Run: return "run";
    case Test::Hz2: return "kick2";
    case Test::Hz4: return "kick4";
    case Test::Hz8: return "kick8";
    case Test::Hz20: return "kick20";
    default: return "idle";
  }
}
inline int duration(Test t) {
  switch (t) {
    case Test::Wake: return 3000;
    case Test::Tone: return 250;
    case Test::Beep: return 500;
    case Test::Hz2:
    case Test::Hz4:
    case Test::Hz8:
    case Test::Hz20:
    case Test::Kick: return 300;
    case Test::Run: return 5000;
    case Test::Forward:
    case Test::Reverse: return 160;
    default: return 0;
  }
}

// All timestamps are monotonic milliseconds. No commands are queued.
struct Session {
  Test active = Test::None;
  int64_t heartbeat = -10000, offSince = -1, runSince = -1;
  int64_t armedUntil = 0, end = 0, cooldown = 0;
  bool sawOff = false, fault = false;
  const char *guard = "boot";

  bool linked(int64_t now) const { return now - heartbeat < 350; }
  bool ready(int64_t now) const {
    return linked(now) && sawOff && !fault && runSince >= 0 &&
           now - runSince >= 600 && now >= cooldown && active == Test::None;
  }
  void stop(int64_t now) {
    if (active != Test::None) cooldown = now + 2500;
    active = Test::None;
    armedUntil = 0;
  }
  void sample(int64_t now, int mv, bool pinFault) {
    fault = pinFault;
    if (!linked(now)) {
      if (sawOff || offSince >= 0) guard = "heartbeat";
      offSince = runSince = -1;
      stop(now);
      return;
    }
    if (mv >= 0 && mv <= 200 && !fault) {
      if (offSince < 0) offSince = now;
      if (now - offSince >= 500) {
        sawOff = true;
        guard = "ok";
      }
    } else offSince = -1;
    if (mv < 3500 || mv > 4250 || fault) {
      runSince = -1;
      stop(now);
      return;
    }
    if (runSince < 0) runSince = now;
    if (sawOff && now - runSince >= 600) guard = "ok";
    if (active != Test::None && now >= end) stop(now);
    if (now >= armedUntil) armedUntil = 0;
  }
  const char *command(const char *line, int64_t now) {
    if (!strcmp(line, ".")) {
      heartbeat = now;
      return nullptr;
    }
    if (!strcmp(line, "status")) return "READ";
    if (!strcmp(line, "stop")) {
      stop(now);
      return "STOPPED";
    }
    if (!ready(now)) {
      stop(now);
      return "BLOCKED - check OFF first, stable RUN voltage, pins and cooldown";
    }
    if (!strcmp(line, "arm")) {
      armedUntil = now + 10000;
      return "ARMED for one test within 10 seconds";
    }
    Test request = Test::None;
    for (Test t : {Test::Wake, Test::Tone, Test::Forward, Test::Reverse, Test::Beep,
                   Test::Kick, Test::Run, Test::Hz2, Test::Hz4, Test::Hz8, Test::Hz20})
      if (!strcmp(line, name(t))) request = t;
    if (request == Test::None || armedUntil <= now) {
      stop(now);
      return "REJECTED - enter arm then one valid test";
    }
    armedUntil = 0;
    active = request;
    end = now + duration(active);
    return "START";
  }
};
} // namespace check
