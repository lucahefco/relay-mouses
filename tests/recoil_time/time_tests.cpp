#include "duration_blend.h"
#include "auto_recoil_engine.h"
#include <cstdlib>
#include <iostream>
#include <limits>
void check(bool ok,const char* text){if(!ok){std::cerr<<text<<'\n';std::exit(1);}}
int main(){
  using proxy::durationAdjustedBlend;
  for(double alpha:{0.00001,0.24,0.34,0.9,0.99999}) {
    check(durationAdjustedBlend(alpha,7,7)==alpha,"nominal blend not exact");
    check(durationAdjustedBlend(alpha,0,7)==0,"zero time changed state");
    double previous=0;
    for(unsigned dt=1;dt<101;++dt){
      auto a=durationAdjustedBlend(alpha,dt,7);
      check(a>0&&a<=1&&a>=previous,"blend bounds/monotonicity");previous=a;
      for(unsigned split=1;split<dt;++split){
        double combined=1-(1-durationAdjustedBlend(alpha,split,7))*(1-durationAdjustedBlend(alpha,dt-split,7));
        check(std::abs(combined-a)<1e-14,"constant target partition invariance");
      }
    }
  }
  check(durationAdjustedBlend(.24,1,0)==0,"invalid nominal period");
  check(durationAdjustedBlend(-1,1,7)==0,"negative blend");
  check(durationAdjustedBlend(2,1,7)==1,"blend upper clamp");
  check(durationAdjustedBlend(std::numeric_limits<double>::infinity(),1,7)==0,"nonfinite blend");
  for(unsigned base:{0U,3U,5U,7U}) for(double strength:{4.,7.,14.,28.}) {
    proxy::Profile profile={"test","",strength,false,0,true,7,proxy::HorizontalDirection::kRight};
    proxy::AutoRecoilEngine engine({1,1,base,0x123456U});
    auto first=engine.start(profile,2,20);double x=first.x,y=first.y;
    check(first.x==7 && first.y==strength,"initial movement changed");
    for(int ms=0;ms<10000;++ms){auto d=engine.tick();check(std::isfinite(d.x)&&std::isfinite(d.y)&&d.y>=0,"invalid generated movement");x+=d.x;y+=d.y;}
    std::cout<<base<<','<<strength<<','<<x<<','<<y<<'\n';
    engine.reset();auto last=engine.tick();check(last.x==0&&last.y==0,"reset left movement");
  }
  std::cout<<"PASS duration invariants and engine run\n";
}
