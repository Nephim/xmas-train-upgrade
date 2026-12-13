#include "../main/motion.h"
#include <cassert>
int main() {
  // Linear ramp reaches 92% in 1 s and maps 1..100% to 160..800/1024 duty.
  float ramp = 0;
  for (int tick = 0; tick < 50; ++tick)
    ramp = advance(ramp, 92, 100, 100, 0);
  assert(ramp == 92 && duty(0) == 0 && duty(ramp) == 748 && duty(100) == 800);
  assert(!supplyPresent(0) && !supplyPresent(2999));
  assert(supplyPresent(3000) && supplyPresent(4230) && !supplyPresent(4301));
  SwitchMonitor power;
  for (int i=0;i<9;++i) assert(!power.off(0));
  assert(!power.off(3800));
  for (int i=0;i<9;++i) assert(!power.off(0));
  assert(power.off(0));
  Drive d;
  d.connected=true;
  assert(!d.command(30,0,false,0));
  assert(d.command(0,0,false,1));
  d.emergency=false;
  assert(d.command(-100,1,false,2));
  assert(d.lamp && d.target==-100);
  d.watchdog(false,800001);
  assert(d.armed);
  assert(!d.command(50,0,false,800002));
  assert(!d.armed && !d.lamp && !d.target && !d.emergency);
  assert(d.command(0,0,false,800003));
  assert(!d.command(101,0,false,800004));
  assert(d.command(80,2,false,800005));
  assert(d.emergency && !d.armed && !d.target);
  assert(!d.command(0,0,true,800006));
  assert(d.command(0,0,false,800007));
  d.connected=false;
  d.watchdog(false,800008);
  assert(!d.armed);
  for(int curve=0;curve<3;++curve){
    float v=100;
    for(int i=0;i<500 && v>0;++i){
      v=advance(v,-100,100,100,curve);
      assert(v>=0);
    }
    assert(v==0 && advance(v,-100,100,100,curve)<0);
  }
  float speed=-100;
  for(int i=0;i<20;++i) speed=advance(speed,0,1,250,0);
  assert(speed==0);
  for(int i=-100;i<=100;++i){
    assert(duty(i)==duty(-i));
    assert(duty(i)>=0 && duty(i)<=800);
  }
}
