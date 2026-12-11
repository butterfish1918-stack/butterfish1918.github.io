#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
namespace orion {
struct PassageRange {int start=0,end=0;bool repeat=false;};
inline void validatePassage(PassageRange r,int steps){if(r.start<0||r.end<=r.start||r.end>steps)throw std::runtime_error("Choose a valid passage inside the arrangement");}
struct PassageGate {
 PassageRange range;uint64_t first=0,last=0;bool active=false,completed=false;
 void prepare(PassageRange r,int steps,double bpm,double rate,int latency){
  validatePassage(r,steps);if(!std::isfinite(bpm)||bpm<30||bpm>300||!std::isfinite(rate)||rate<8000||rate>192000||latency<0)throw std::runtime_error("Invalid passage timing");
  range=r;first=uint64_t(std::llround(r.start*15./bpm*rate))+uint64_t(latency);last=uint64_t(std::llround(r.end*15./bpm*rate))+uint64_t(latency);active=true;completed=false;
 }
 void clear()noexcept{*this={};}
 void gate(float* l,float* r,int n,uint64_t frame)noexcept{
  if(!active||n<=0)return;
  for(int i=0;i<n;i++){auto f=frame+uint64_t(i);if(f<first||f>=last)l[i]=r[i]=0;}
  if(frame+uint64_t(n)>=last)completed=true;
 }
};
}
