#include "mouse_accumulator.h"
#include "output_scheduler.h"
#include "chunk_distributor.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>
using namespace proxy;
void check(bool value, const char* why) {
  if (!value) { std::cerr << why << '\n'; std::exit(1); }
}
struct Sink : MouseReportSink {
  bool blocked = false;
  std::vector<OutputMouseReport> reports;
  bool send(const OutputMouseReport& report) override {
    if (blocked) return false;
    reports.push_back(report); return true;
  }
};
void conservation() {
  MouseAccumulator a;
  a.ingestPhysical({100003, -80007, 333, kButtonLeft});
  for (int i=0;i<8;++i) a.addRecoilMovement({0.125,-0.125});
  long long x=0,y=0,w=0;
  while (a.hasPendingReport()) {
    auto r=a.peekReport();
    check(r.x>=0 && r.y<=0, "monotonic input reversed sign");
    x+=r.x;y+=r.y;w+=r.wheel;a.commitReport(r);
  }
  check(x==100004 && y==-80008 && w==333,"movement/wheel total lost");
  check(a.pendingXFixed()==0 && a.pendingYFixed()==0,"fractional carry lost");
  a.addRecoilMovement({0.5,-0.5});
  check(!a.hasPendingReport(),"fraction-only update should not send idle report");
  a.ingestPhysical({-1,1,0,kButtonLeft});
  check(a.pendingXFixed()==-32768 && a.pendingYFixed()==32768,"signed cancellation incorrect");
  a.addRecoilMovement({std::numeric_limits<double>::quiet_NaN(),1});
  check(a.stats().rejected_non_finite_updates==1,"nonfinite update not rejected");
}
void cadenceAndRecovery() {
  MouseAccumulator a; OutputScheduler s; Sink sink;
  a.ingestPhysical({500000,-500000,0,kButtonLeft});
  sink.blocked=true;
  check(!s.service(100,a,sink),"blocked endpoint accepted report");
  auto pending=a.pendingXFixed();
  sink.blocked=false;
  check(!s.service(1099,a,sink),"retry broke 1ms phase");
  check(a.pendingXFixed()==pending,"backpressure consumed movement");
  check(s.service(1100,a,sink),"scheduled output absent");
  check(s.service(4600,a,sink),"late output absent");
  check(!s.service(4600,a,sink),"late loop produced burst");
  check(!s.service(5099,a,sink) && s.service(5100,a,sink),"phase drift after late loop");
  check(s.stats().skipped_slots==2,"skipped slot accounting incorrect");
  a.observeButtons(0); a.observeButtons(kButtonRight);
  a.discardAndRelease();
  check(a.pendingXFixed()==0 && a.pendingYFixed()==0,"disconnect retained stale movement");
  sink.blocked=true; s.service(6100,a,sink);
  check(a.hasPendingReport(),"disconnect release lost to backpressure");
  sink.blocked=false;check(s.service(7100,a,sink),"disconnect release not sent");
  check(sink.reports.back().buttons==0 && !a.hasPendingReport(),"stale click replayed after disconnect");
}
void rolloverAndEdges() {
  MouseAccumulator a; OutputScheduler s; Sink sink;
  a.observeButtons(kButtonLeft);a.observeButtons(0);a.observeButtons(kButtonRight);a.observeButtons(0);
  const std::uint32_t start=0xfffffe00U;
  for(std::uint32_t i=0;i<4;++i) {
    check(s.service(start+i*1000U,a,sink),"rollover blocked button edge");
    check(!s.service(start+i*1000U+999U,a,sink),"rollover emitted early");
  }
  check(sink.reports.size()==4 && sink.reports[0].buttons==kButtonLeft && sink.reports[1].buttons==0 && sink.reports[2].buttons==kButtonRight && sink.reports[3].buttons==0,"button edges reordered");
  a.ingestPhysical({10,10,1,kButtonLeft});a.discardAndRelease();
  check(!a.hasPendingReport(),"unsent click survived disconnect");
}
void distributor() {
  for(int total=-401;total<=401;++total) for(unsigned ticks=1;ticks<=97;++ticks) {
    ChunkDistributor d; d.start(total,-total,ticks); long long x=0,y=0;
    for(unsigned i=0;i<ticks;++i) {
      auto delta=d.tick();x+=static_cast<long long>(delta.x);y+=static_cast<long long>(delta.y);
      check(total>=0?delta.x>=0:delta.x<=0,"recoil chunk reversed sign");
    }
    check(!d.active() && x==total && y==-total,"recoil distribution lost total or extended horizon");
  }
  ChunkDistributor d;d.start(std::numeric_limits<int>::min(),std::numeric_limits<int>::max(),1);
  auto r=d.tick();check(r.x==std::numeric_limits<int>::min() && r.y==std::numeric_limits<int>::max(),"integer extrema not conserved");
}
void immediateIdleDispatch() {
  MouseAccumulator a; OutputScheduler s(1000,true); Sink sink;
  check(!s.service(5000,a,sink),"idle emitted report");
  a.ingestPhysical({12,-7,0,kButtonLeft});
  check(s.service(5001,a,sink),"fresh input waited for an empty reserved slot");
  a.ingestPhysical({3,4,0,0});
  check(!s.service(5999,a,sink)&&!s.service(6000,a,sink),"idle fast path exceeded 1kHz");
  check(s.service(6001,a,sink),"fresh phase missing");
  check(!s.service(7001,a,sink),"idle emitted after motion");
  a.ingestPhysical({5,6,0,kButtonRight});sink.blocked=true;
  check(!s.service(7002,a,sink),"blocked immediate endpoint accepted");
  sink.blocked=false;
  check(!s.service(8001,a,sink)&&s.service(8002,a,sink),"backpressure broke new phase");
  check(sink.reports.size()==3&&sink.reports[2].x==5,"retry lost or replayed counts");
  check(!s.service(9002,a,sink),"expected idle");
  a.observeButtons(0);check(s.service(9003,a,sink),"idle release delayed");

  MouseAccumulator b;OutputScheduler wrap(1000,true);Sink wrap_sink;
  wrap.service(0xffffff00U,b,wrap_sink);b.ingestPhysical({1,0,0,0});
  check(wrap.service(0xffffff01U,b,wrap_sink),"idle fast path failed near rollover");
  b.ingestPhysical({1,0,0,0});
  check(!wrap.service(0x2e8U,b,wrap_sink)&&wrap.service(0x2e9U,b,wrap_sink),"fast phase rollover incorrect");
  MouseAccumulator c;OutputScheduler late(1000,true);Sink late_sink;
  c.ingestPhysical({500000,0,0,0});check(late.service(0,c,late_sink),"first late-test send");
  check(late.service(1500,c,late_sink),"late send absent");
  check(!late.service(2000,c,late_sink)&&!late.service(2499,c,late_sink),"late phase allowed faster than 1kHz");
  check(late.service(2500,c,late_sink)&&!late.service(2500,c,late_sink),"late path burst or missing eligible send");
}
void staleUsbOutputIsDiscarded() {
  MouseAccumulator a; OutputScheduler scheduler(1000,true,20000); Sink sink;
  a.observeButtons(kButtonLeft); check(scheduler.service(0,a,sink),"initial press missing");
  sink.blocked=true;
  for(unsigned us=1000;us<=21000;us+=1000) {
    a.ingestPhysical({5,4,0,static_cast<std::uint8_t>((us/1000)%2?kButtonLeft:0)});
    scheduler.service(us,a,sink);
  }
  check(scheduler.takeOutputFault(),"stalled USB did not raise fault");
  check(!scheduler.takeOutputFault(),"fault notification not consumed");
  check(a.pendingXFixed()==0&&a.pendingYFixed()==0,"stale movement survived cutoff");
  check(a.queuedButtonTransitions()==1,"stale edges survived cutoff");
  sink.blocked=false;check(scheduler.service(22000,a,sink),"release missing after recovery");
  check(sink.reports.size()==2&&sink.reports.back().buttons==0,"stale click replayed");
}
int main() {
  staleUsbOutputIsDiscarded();
  conservation();cadenceAndRecovery();rolloverAndEdges();distributor();immediateIdleDispatch();
  std::cout << "PASS: conservation, fractional carry, backpressure, disconnect, cadence, rollover, edges, 77891 distributions; axis limit " << kOutputMouseAxisLimit << '\n';
}
