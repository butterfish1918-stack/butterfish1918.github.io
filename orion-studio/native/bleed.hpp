#pragma once
#include "latency.hpp"
#include <cmath>
namespace orion {
// Each destination microphone has independent paths from immutable pre-record sources.
struct BleedRoute {
 float gain=0,delayMs=3,lowpass=6000,highpass=80,pan=0;bool invert=false;
};
using BleedRow=std::array<BleedRoute,16>;
inline void validateBleed(const BleedRoute& r,int source,int target,int tracks){
 auto valid=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
 if(!valid(r.gain,0,1)||!valid(r.delayMs,0,100)||!valid(r.lowpass,200,20000)||!valid(r.highpass,0,2000)||r.highpass>=r.lowpass||!valid(r.pan,-1,1)||(r.gain>0&&(source==target||source>=tracks)))throw std::runtime_error("Invalid microphone spill route");
}
class BleedPath {
 StereoDelay delay;float lowA=1,highA=0,lLow=0,rLow=0,lHigh=0,rHigh=0;float gainL=0,gainR=0;bool enabled=false;
 public:
 void prepare(const BleedRoute& r,double rate,bool active){
  enabled=active&&r.gain>0;
  delay.prepare(enabled?int(std::llround(r.delayMs*rate/1000)):0);
  lowA=float(1-std::exp(-6.283185307179586*std::min(double(r.lowpass),rate*.45)/rate));
  highA=r.highpass>0?float(1-std::exp(-6.283185307179586*r.highpass/rate)):0;
  gainL=r.gain*(r.invert?-1.f:1.f)*std::sqrt(1-r.pan);gainR=r.gain*(r.invert?-1.f:1.f)*std::sqrt(1+r.pan);clear();
 }
 void clear()noexcept{delay.clear();lLow=rLow=lHigh=rHigh=0;}
 void add(const float* sourceL,const float* sourceR,float* dstL,float* dstR,float* scratchL,float* scratchR,int n)noexcept{
  if(!enabled)return;
  for(int i=0;i<n;i++){float a=std::isfinite(sourceL[i])?sourceL[i]:0,b=std::isfinite(sourceR[i])?sourceR[i]:0;
   lHigh+=highA*(a-lHigh);rHigh+=highA*(b-rHigh);
   lLow+=lowA*(a-lHigh-lLow);rLow+=lowA*(b-rHigh-rLow);
   scratchL[i]=lLow*gainL;scratchR[i]=rLow*gainR;
  }
  delay.process(scratchL,scratchR,n);
  for(int i=0;i<n;i++){dstL[i]+=scratchL[i];dstR[i]+=scratchR[i];}
 }
};
}
