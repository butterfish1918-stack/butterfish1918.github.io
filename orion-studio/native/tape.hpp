#pragma once
#include "latency.hpp"
#include <cmath>
#include <cstdint>
namespace orion {
struct TapeSettings {
 bool enabled=false,noise=false,crosstalk=false;
 float wow=.12f,flutter=.03f,noiseDb=-75,crosstalkDb=-50;
 uint32_t seed=1977;
};
inline void validateTape(const TapeSettings& t){
 auto valid=[](float x,float a,float b){return std::isfinite(x)&&x>=a&&x<=b;};
 if(!valid(t.wow,0,.5f)||!valid(t.flutter,0,.2f)||!valid(t.noiseDb,-100,-45)||!valid(t.crosstalkDb,-100,-20))throw std::runtime_error("Invalid tape settings");
}
inline int tapeLatency(double sr)noexcept{return int(std::ceil(.005*sr));}
inline int tapeBufferSize(double sr)noexcept{return 2*tapeLatency(sr)+4;}
inline double tapeDelay(const TapeSettings& t,double sr,int64_t frame)noexcept{
 constexpr double tau=6.283185307179586;
 double seconds=double(frame)/sr;
 return tapeLatency(sr)+sr*(t.wow*.01/(tau*.5)*std::sin(tau*.5*seconds)+t.flutter*.01/(tau*6)*std::sin(tau*6*seconds));
}
inline uint32_t tapeHash(uint32_t x)noexcept{x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
inline float tapeNoise(uint32_t seed,int track,int channel,int64_t frame)noexcept{
 uint32_t key=uint32_t(frame)^tapeHash(uint32_t(uint64_t(frame)>>32))^tapeHash(uint32_t(track*2+channel+1))^seed;
 return float((double(tapeHash(key))/2147483647.5-1.)*1.7320508075688772);
}
class TapeTrack {
 std::vector<float> l,r;size_t cursor=0;
 public:
 void prepare(double sr,bool active){size_t n=active?size_t(tapeBufferSize(sr)):0;l.assign(n,0);r.assign(n,0);cursor=0;}
 void clear()noexcept{std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);cursor=0;}
 void process(float* left,float* right,const double* delays,int n,const TapeSettings& t,int track,int64_t frame)noexcept{
  if(l.empty())return;
  float noise=t.noise?std::pow(10.f,t.noiseDb/20):0;
  for(int i=0;i<n;i++){
   l[cursor]=left[i];r[cursor]=right[i];
   double d=std::clamp(delays[i],1.,double(l.size()-2));size_t whole=size_t(d);float frac=float(d-whole);
   size_t a=(cursor+l.size()-whole)%l.size(),b=(a+l.size()-1)%l.size();
   left[i]=l[a]+frac*(l[b]-l[a])+noise*tapeNoise(t.seed,track,0,frame+i);
   right[i]=r[a]+frac*(r[b]-r[a])+noise*tapeNoise(t.seed,track,1,frame+i);
   if(++cursor==l.size())cursor=0;
  }
 }
};
inline void addTapeCrosstalk(float* l,float* r,const float* a,const float* b,int n,float gain)noexcept{
 for(int i=0;i<n;i++){l[i]+=a[i]*gain;r[i]+=b[i]*gain;}
}
}
