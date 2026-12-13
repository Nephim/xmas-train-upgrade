#include "../live/main/session.h"
#include <cassert>
using namespace check;

static void tick(Session &s, int now, int mv = 3800) {
  s.command(".", now);
  s.sample(now, mv, false);
}
static Session ready() {
  Session s;
  for (int i = 0; i <= 500; i += 100) tick(s, i, 0);
  assert(s.sawOff && !s.ready(500));
  for (int i = 600; i <= 1200; i += 100) tick(s, i);
  assert(s.ready(1200));
  return s;
}
int main() {
  Session boot;
  for (int i = 0; i < 2000; i += 100) tick(boot, i);
  assert(!boot.ready(1900));
  assert(duration(Test::Kick) == 300 && duration(Test::Beep) == 500);
  assert(duration(Test::Run) == 5000);
  for (auto t : {Test::Kick, Test::Hz2, Test::Hz4, Test::Hz8, Test::Hz20}) {
    auto test = ready();
    test.command("arm", 1200);
    test.command(name(t), 1200);
    assert(test.active == t && test.end == 1500);
    tick(test, 1500);
    assert(test.active == Test::None);
  }
  assert(motorHz(Test::Run) == 1000 && motorHz(Test::Kick) == 1000);
  assert(motorHz(Test::Hz2) == 2000 && motorHz(Test::Hz4) == 4000);
  assert(motorHz(Test::Hz8) == 8000 && motorHz(Test::Hz20) == 20000);
  for (Test t : {Test::Wake, Test::Tone, Test::Forward, Test::Reverse, Test::Kick, Test::Beep, Test::Run}) {
    Session s = ready();
    s.command(name(t), 1200);
    assert(s.active == Test::None);
    s.command("arm", 1200);
    s.command(name(t), 1201);
    assert(s.active == t && !s.armedUntil);
    for (int i = 1201; i < 1201 + duration(t); i += 50) {
      tick(s, i);
      assert(s.active == t);
    }
    tick(s, 1201 + duration(t));
    assert(s.active == Test::None && !s.ready(1201 + duration(t)));
  }
  for (int fail = 0; fail < 8; ++fail) {
    auto s = ready();
    s.command("arm", 1200);
    s.command("wake", 1200);
    switch (fail) {
      case 0: tick(s, 1250, 3499); break;
      case 1: tick(s, 1250, 4251); break;
      case 2: tick(s, 1250, 0); break;
      case 3: s.sample(1250, 3800, true); break;
      case 4: s.sample(1550, 3800, false); break;
      case 5: s.command("stop", 1250); break;
      case 6: s.command("reverse", 1250); break;
      case 7: tick(s, 1250, -1); break;
    }
    assert(s.active == Test::None && !s.armedUntil);
    if (fail == 4) {
      assert(s.sawOff && !strcmp(s.guard, "heartbeat"));
      for (int i = 1600; i <= 4200; i += 100) tick(s, i);
      assert(s.ready(4200) && !strcmp(s.guard, "ok"));
      s.command("wake", 4200);
      assert(s.active == Test::None);
    }
  }
  auto s = ready();
  s.command("arm", 1200);
  for (int i = 1300; i <= 11200; i += 100) tick(s, i);
  s.command("forward", 11200);
  assert(s.active == Test::None);
  s.command("arm", 11201);
  s.command("mistyped", 11202);
  assert(!s.armedUntil);
}
