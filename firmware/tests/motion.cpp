#include "../main/motion.h"
#include "../main/autopilot.h"
#include "../main/library.h"
#include <cassert>
int main() {
  uint16_t durations[8] = {10, 11, 12, 13};
  Playlist list{1, 2, {7, 5}};
  assert(list.valid(durations));
  int song = 0;
  auto play = [&](int id) {
    song = id;
    return true;
  };
  assert(list.next(7, true, play) && song == 5);
  assert(list.next(5, true, play) && song == 7);
  list.mode = 0;
  assert(!list.next(5, true, play));
  assert(list.next(5, false, play) && song == 7);
  list.mode = 2;
  assert(list.next(7, true, play) && song == 7);
  list.ids[1] = 7;
  assert(!list.valid(durations));
  list.ids[1] = 11;
  assert(!list.valid(durations));
  assert(!fadeMusic(20000, 0, 32000) && !fadeMusic(-20000, 32000, 32000));
  assert(fadeMusic(-20000, 400, 32000) == -10000 &&
         fadeMusic(20000, 31600, 32000) == 10000);
  assert(fadeMusic(20000, 16000, 32000) == 20000);
  // Linear ramp reaches 92% in 1 s and maps 1..100% to 160..800/1024 duty.
  float ramp = 0;
  for (int tick = 0; tick < 50; ++tick)
    ramp = advance(ramp, 92, 100, 100, 0);
  assert(ramp == 92 && duty(0) == 0 && duty(ramp) == 748 && duty(100) == 800);
  assert(!supplyPresent(0) && !supplyPresent(2999));
  assert(supplyPresent(3000) && supplyPresent(4230) && !supplyPresent(4301));
  Supply power(3900);
  for (int i = 0; i < 500; i++) {
    int mv = i % 8 == 0 ? 2400 : (i % 3 ? 3600 : 3100);
    assert(!power.sample(mv, true, i % 2));
    assert(!power.fault);
  }
  for (int i = 0; i < 30; i++)
    power.sample(2700, true, true);
  assert(power.fault);
  for (int i = 0; i < 50; i++)
    power.sample(3900, false, false);
  assert(!power.fault);
  assert(!power.sample(0, false, false));
  assert(!power.sample(3800, false, false));
  for (int i = 0; i < 3; i++)
    assert(power.sample(0, false, false) == (i == 2));
  for (int cap = 20; cap <= 100; cap++) {
    Autopilot test;
    test.start(0, cap);
    test.tick(1000, 0, 70, 100);
    assert(test.tick(1020, 70, 70, cap).targetSpeed == std::min(cap, 70));
  }
  for (uint8_t preset = 0; preset < 5; preset++) {
    Autopilot test;
    test.start(0, 42, {preset, 15, 5, 1});
    float v = 0;
    bool reverse = false;
    for (int ms = 0; ms < 900000; ms += 20) {
      int target = test.tick(ms, v, 60, 55).targetSpeed;
      assert(std::abs(target) <= 55 && v * target >= 0);
      reverse |= target < 0;
      v = advance(v, target, 28, 45, 2);
    }
    assert(reverse && !test.tick(900000, v, 60, 55).targetSpeed);
    assert(test.phase == Autopilot::Phase::Off);
  }
  Drive d;
  d.connected = true;
  assert(!d.command(30, 0, false, 0));
  assert(d.command(0, 0, false, 1));
  d.emergency = false;
  assert(d.command(-100, 1, false, 2));
  assert(d.lamp && d.target == -100);
  d.watchdog(false, 800001);
  assert(d.armed);
  assert(!d.command(50, 0, false, 800002));
  assert(!d.armed && !d.lamp && !d.target && !d.emergency);
  assert(d.command(0, 0, false, 800003));
  assert(!d.command(101, 0, false, 800004));
  assert(d.command(80, 2, false, 800005));
  assert(d.emergency && !d.armed && !d.target);
  assert(!d.command(0, 0, true, 800006));
  assert(d.command(0, 0, false, 800007));
  d.connected = false;
  d.watchdog(false, 800008);
  assert(!d.armed);
  for (int curve = 0; curve < 3; ++curve) {
    float v = 100;
    for (int i = 0; i < 500 && v > 0; ++i) {
      v = advance(v, -100, 100, 100, curve);
      assert(v >= 0);
    }
    assert(v == 0 && advance(v, -100, 100, 100, curve) < 0);
  }
  float speed = -100;
  for (int i = 0; i < 20; ++i)
    speed = advance(speed, 0, 1, 250, 0);
  assert(speed == 0);
  for (int i = -100; i <= 100; ++i) {
    assert(duty(i) == duty(-i));
    assert(duty(i) >= 0 && duty(i) <= 800);
  }
  // Keep-running mode survives watchdog silence/disconnect, but still stops on
  // fault.
  d.connected = true;
  assert(d.command(0, 0, false, 900000, true));
  assert(d.command(50, 0, false, 900001, true));
  d.connected = false;
  d.watchdog(false, 2000000, true);
  assert(d.armed && d.target == 50);
  d.watchdog(true, 2000001, true);
  assert(!d.armed && d.target == 0 && d.emergency);
  // Autopilot departs with whistle, cruises, then eventually stops at a
  // station.
  Autopilot ap;
  auto init = ap.start(0, 42);
  assert(init.sfxClip == 1 && init.ensureMusic);
  bool sawCruise = false, sawStation = false;
  float spd = 0;
  for (int64_t t = 0; t < 180000; t += 20) {
    auto a = ap.tick(t, spd, 45, 80);
    spd = advance(spd, a.targetSpeed, 28, 45, 2);
    if (ap.phase == Autopilot::Phase::Cruising && spd > 20)
      sawCruise = true;
    if (ap.phase == Autopilot::Phase::StationPause)
      sawStation = true;
  }
  assert(sawCruise && sawStation);
}
