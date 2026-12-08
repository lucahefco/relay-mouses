#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>
#include "movement_engine.h"
#include "mouse_accumulator.h"
using namespace proxy;
int failures=0;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " << #x << "\n"; ++failures; } } while(0)
MovementConfig config() { MovementConfig c; c.dmr_hold_to_repeat=true; return c; }
int main() {
  ProfileState state(1, true);
  MovementEngine e(config());
  MouseAccumulator out;
  std::vector<unsigned> downs, ups;
  unsigned last=0; double totalY=0;
  // Actual ingress and timer routes: continued motion must not fill click gaps.
  for (unsigned ms=0; ms<10000; ++ms) {
    e.observePhysicalButtons(ms*1000, kButtonLeft|kButtonRight, state);
    out.ingestPhysical({1,-1,0,e.outputButtons(kButtonLeft|kButtonRight,state)});
    auto d=e.update(ms*1000,kButtonLeft|kButtonRight,state); totalY+=d.y;
    out.addRecoilMovement(d);
    out.observeButtons(e.outputButtons(kButtonLeft|kButtonRight,state));
    auto r=out.peekReport();
    if ((r.buttons&kButtonLeft) && !(last&kButtonLeft)) downs.push_back(ms);
    if (!(r.buttons&kButtonLeft) && (last&kButtonLeft)) ups.push_back(ms);
    CHECK(r.buttons&kButtonRight); last=r.buttons; out.commitReport(r);
  }
  CHECK(downs.size()>=120 && downs.size()<=121);
  CHECK(downs.front()==0);
  bool varied=false;
  for(size_t i=1;i<downs.size();++i) {
    auto dt=downs[i]-downs[i-1]; CHECK(dt>=79 && dt<=88);
    if(dt!=83) varied=true;
  }
  CHECK(varied);
  CHECK(e.dmrSnapshot().corrections_started==downs.size());
  CHECK(out.buttonQueueOverflows()==0);
  // All but possibly the final shot have fully drained in 24 ms.
  CHECK(totalY>=1200 && totalY<=1210);
  e.observePhysicalButtons(10000000,0,state);
  CHECK(e.outputButtons(0,state)==0);
  auto shots=e.dmrSnapshot().corrections_started;
  for(unsigned ms=10000;ms<10500;++ms) e.update(ms*1000,0,state);
  CHECK(e.dmrSnapshot().corrections_started==shots);
  CHECK(e.syntheticButtons()==0);

  // Sub-ms physical tap survives ingress, even before the first timed update.
  MovementEngine tap(config()); MouseAccumulator q;
  tap.observePhysicalButtons(100, kButtonLeft, state);
  q.ingestPhysical({0,0,0,tap.outputButtons(kButtonLeft,state)});
  tap.observePhysicalButtons(200,0,state);
  q.ingestPhysical({0,0,0,tap.outputButtons(0,state)});
  CHECK(q.queuedButtonTransitions()==2);
  auto r=q.peekReport(); CHECK(r.buttons&kButtonLeft); q.commitReport(r);
  r=q.peekReport(); CHECK(r.buttons==0); q.commitReport(r);
  CHECK(tap.dmrSnapshot().corrections_started==1);

  // Hipfire, disable, profile changes, transport reset and long stall.
  MovementEngine stop(config());
  stop.update(0,kButtonLeft,state); CHECK(stop.syntheticButtons()==kButtonLeft);
  state.setEnabled(false); stop.observePhysicalButtons(1000,kButtonLeft,state);
  stop.update(1000,kButtonLeft,state); CHECK(stop.syntheticButtons()==0);
  CHECK(stop.outputButtons(kButtonLeft,state)==kButtonLeft);
  state.setEnabled(true); stop.update(2000,kButtonLeft,state);
  state.selectProfile(2); stop.observePhysicalButtons(3000,kButtonLeft,state);
  stop.update(3000,kButtonLeft,state); CHECK(stop.syntheticButtons()==0);
  CHECK(stop.outputButtons(kButtonLeft,state)==kButtonLeft);
  state.selectProfile(1); stop.reset(); stop.update(4000,kButtonLeft,state);
  stop.update(204000,kButtonLeft,state); CHECK(stop.syntheticButtons()==0);
  stop.observePhysicalButtons(205000,kButtonLeft,state);
  stop.update(205000,kButtonLeft,state); CHECK(stop.syntheticButtons()==0);
  stop.observePhysicalButtons(206000,0,state); stop.update(206000,0,state);
  stop.observePhysicalButtons(207000,kButtonLeft,state);
  stop.update(207000,kButtonLeft,state); CHECK(stop.syntheticButtons()==kButtonLeft);
  stop.reset(); CHECK(stop.syntheticButtons()==0);
  stop.update(0,kButtonLeft,state);
  stop.observePhysicalButtons(200000,kButtonLeft,state);
  CHECK(stop.outputButtons(kButtonLeft,state)==0);
  stop.update(200000,kButtonLeft,state);
  CHECK(stop.syntheticButtons()==0);

  // Micros rollover retains cadence; no long delayed burst or held button.
  MovementEngine wrap(config()); unsigned count=0; bool prev=false;
  for(unsigned t=0;t<2000;++t) {
    const std::uint32_t us=0xFFFF0000U+t*1000U;
    wrap.observePhysicalButtons(us,kButtonLeft,state); wrap.update(us,kButtonLeft,state);
    const bool down=wrap.outputButtons(kButtonLeft,state)&kButtonLeft;
    if(down&&!prev) ++count; prev=down;
  }
  CHECK(count>=24&&count<=25);
  std::cout << "DMR repeat: " << downs.size() << " presses / 10 s; corrections=" << shots
            << "; failures=" << failures << "\n";
  return failures?1:0;
}
