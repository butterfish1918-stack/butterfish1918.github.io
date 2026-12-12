#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
namespace orion {
struct RehearsalMarker {int step=0;std::string name;};
constexpr size_t rehearsalMarkerLimit=128;
inline void validateMarkers(const std::vector<RehearsalMarker>& markers,int steps){
 if(markers.size()>rehearsalMarkerLimit)throw std::runtime_error("Too many rehearsal markers");
 int prev=-1;for(auto& m:markers){if(m.step<0||m.step>=steps||m.step<=prev||m.name.empty()||m.name.size()>100||m.name.find_first_not_of(" \t\r\n")==std::string::npos||m.name.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Invalid or duplicate rehearsal marker");prev=m.step;}
}
inline void updateMarker(std::vector<RehearsalMarker>& markers,int step,std::string name,bool remove,int steps){
 auto next=markers;auto it=std::lower_bound(next.begin(),next.end(),step,[](const RehearsalMarker& m,int x){return m.step<x;});
 if(it!=next.end()&&it->step==step){if(remove)next.erase(it);else it->name=std::move(name);}
 else if(remove)throw std::runtime_error("No marker at selected position");else next.insert(it,{step,std::move(name)});
 validateMarkers(next,steps);markers.swap(next);
}
struct ClickSettings {bool enabled=false;float level=.08f;int voice=0,countInBars=1;};
inline void validateClick(const ClickSettings& c){if(!std::isfinite(c.level)||c.level<0||c.level>.25f||c.voice<0||c.voice>2||c.countInBars<0||c.countInBars>4)throw std::runtime_error("Click level outside safe range");}
// Stateless, sample-clock-based quarter-note click. No allocations or mutable oscillator state.
inline float clickSample(uint64_t musicalFrame,double rate,double bpm,float level,int voice=0)noexcept{
 const double period=rate*60./bpm;const auto beat=uint64_t(std::floor((double(musicalFrame)+.5)/period));
 const auto start=uint64_t(std::llround(beat*period));if(musicalFrame<start)return 0;
 const auto elapsed=musicalFrame-start;const double t=elapsed/rate;if(t>=.025)return 0;
 const double envelope=std::max(0.,1.-t/.025)*std::min(1.,t/.001);
 const double f=beat%4==0?1600.:1000.;const double phase=6.283185307179586*f*t;
 if(voice==1)return float(level*envelope*std::exp(-t*100.)*(.7*std::sin(phase*.65)+.3*std::sin(phase*1.17)));
 if(voice==2)return float(level*envelope*std::exp(-t*170.)*(.5*std::sin(phase)+.3*std::sin(phase*2.31)+.2*std::sin(phase*3.73)));
 return float(level*envelope*std::sin(phase));
}
inline void addMonitorClick(float* l,float* r,int n,uint64_t frame,double rate,double bpm,int latency,int steps,const ClickSettings& c,uint64_t audibleStart=0,uint64_t audibleEnd=UINT64_MAX)noexcept{
 if(!c.enabled||c.level<=0||rate<8000||rate>192000||bpm<30||bpm>300||latency<0||steps<=0)return;
 const uint64_t end=uint64_t(std::llround(steps*15./bpm*rate));
 for(int i=0;i<n;i++){auto f=frame+uint64_t(i);if(f<uint64_t(latency)||f<audibleStart||f>=audibleEnd||f-uint64_t(latency)>=end)continue;float x=clickSample(f-uint64_t(latency),rate,bpm,c.level,c.voice);l[i]+=x;r[i]+=x;}
}
struct CountIn {
 uint64_t frame=0,total=0;bool active=false;
 void clear()noexcept{*this={};}
 void prepare(int bars,double rate,double bpm){
  if(bars<0||bars>4||!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(bpm)||bpm<30||bpm>300)throw std::runtime_error("Invalid count-in");
  frame=0;total=uint64_t(std::llround(bars*240./bpm*rate));active=total>0;
 }
 bool complete()const noexcept{return active&&frame>=total;}
 void render(float* l,float* r,int n,double rate,double bpm,const ClickSettings& c)noexcept{
  if(!active||n<=0)return;
  for(int i=0;i<n;i++){float v=frame<total?clickSample(frame,rate,bpm,c.level,c.voice):0;l[i]=r[i]=v;if(frame<total)++frame;}
 }
};
}
