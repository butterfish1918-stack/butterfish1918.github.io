#pragma once
#include <algorithm>
#include <cmath>
#include <array>
namespace orion {
struct ChannelMix {
 float gain=.55f,pan=0,send=0,smoothedGain=0,smoothedPan=0,peakL=0,peakR=0;
 bool mute=false,solo=false;
 void reset(){smoothedGain=0;smoothedPan=pan;peakL=peakR=0;}
 void add(const float* l,const float* r,float* ml,float* mr,float* sl,float* sr,int n,bool anySolo) noexcept {
  float target=(mute||(anySolo&&!solo))?0:gain;
  peakL=peakR=0;
  for(int i=0;i<n;i++){smoothedGain+=.006f*(target-smoothedGain);smoothedPan+=.006f*(pan-smoothedPan);
   float a=std::isfinite(l[i])?l[i]*smoothedGain*std::sqrt(std::max(0.f,1-smoothedPan)):0;
   float b=std::isfinite(r[i])?r[i]*smoothedGain*std::sqrt(std::max(0.f,1+smoothedPan)):0;
   ml[i]+=a;mr[i]+=b;sl[i]+=a*send;sr[i]+=b*send;peakL=std::max(peakL,std::abs(a));peakR=std::max(peakR,std::abs(b));}
 }
};
class SendDelay {
 std::array<float,192000> l{},r{};size_t pos=0,delay=12000;
 public:
 void reset(double rate){delay=std::clamp<size_t>(size_t(rate*.25),1,l.size()-1);l.fill(0);r.fill(0);pos=0;}
 void mix(float* outL,float* outR,const float* inL,const float* inR,int n,float wet) noexcept{
  for(int i=0;i<n;i++){auto read=(pos+l.size()-delay)%l.size();float a=l[read],b=r[read];l[pos]=std::clamp(inL[i]+b*.28f,-4.f,4.f);r[pos]=std::clamp(inR[i]+a*.28f,-4.f,4.f);outL[i]+=a*wet;outR[i]+=b*wet;pos=(pos+1)%l.size();}
 }
};
}
