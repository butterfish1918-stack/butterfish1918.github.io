#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>
namespace orion {
// Generic response profiles, not measurements of commercial microphone models.
enum MicTechnique {MicMono,MicXY,MicAB,MicORTF,MicBlumlein,MicMS};
struct MicVoice {int profile=0,pattern=1;float gainDb=0,distance=.3f,angle=0,delayMs=0;bool invert=false;};
struct MicSettings {bool enabled=false;int technique=MicXY;float width=1;std::array<MicVoice,2> mic{};};
inline void validateMic(const MicSettings& s){
 auto valid=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
 if(s.technique<0||s.technique>MicMS||!valid(s.width,0,2))throw std::runtime_error("Invalid microphone technique or width");
 for(auto& m:s.mic)if(m.profile<0||m.profile>3||m.pattern<0||m.pattern>2||!valid(m.gainDb,-24,18)||!valid(m.distance,.05f,3)||!valid(m.angle,-180,180)||!valid(m.delayMs,0,10))throw std::runtime_error("Invalid microphone settings");
}
inline float polarGain(int pattern,float angle)noexcept{
 float c=std::cos(angle*0.017453292519943295f);
 return pattern==0?1.f:pattern==1?.5f*(1+c):c;
}
inline MicSettings micPreset(int technique){
 MicSettings s;s.enabled=true;s.technique=technique;
 if(technique==MicXY){s.mic[0].angle=-45;s.mic[1].angle=45;}
 if(technique==MicAB){s.mic[0].pattern=s.mic[1].pattern=0;s.mic[1].delayMs=.55f;}
 if(technique==MicORTF){s.mic[0].angle=-55;s.mic[1].angle=55;s.mic[1].delayMs=.35f;}
 if(technique==MicBlumlein){s.mic[0].pattern=s.mic[1].pattern=2;s.mic[0].angle=-45;s.mic[1].angle=45;}
 if(technique==MicMS){s.mic[0].pattern=1;s.mic[1].pattern=2;s.mic[1].angle=90;}
 return s;
}
inline float micCorrelation(double ll,double rr,double lr)noexcept{
 return ll>1e-12&&rr>1e-12?float(std::clamp(lr/std::sqrt(ll*rr),-1.,1.)):0.f;
}
class MicStrip {
 struct Voice {
  std::vector<float> line;size_t pos=0,delay=0;float low=0,high=0,loAlpha=0,hiAlpha=0,bass=0,treble=0,weightL=0,weightR=0;
  void prepare(const MicVoice& m,double rate){
   delay=size_t(std::llround(m.delayMs*rate/1000));line.assign(delay,0);pos=0;low=high=0;
   loAlpha=float(1-std::exp(-6.28318530718*180/rate));hiAlpha=float(1-std::exp(-6.28318530718*4200/rate));
   const float bassShape[]={0,-.12f,.05f,.16f},trebleShape[]={0,-.28f,.22f,-.5f};
   bass=bassShape[m.profile]+(m.pattern==0?0.f:std::clamp(.3f/m.distance-1.f,0.f,3.f)*.16f);
   treble=trebleShape[m.profile]-.18f*(1-std::abs(std::cos(m.angle*.01745329252f)));
   float g=std::pow(10.f,m.gainDb/20)*std::min(1.5f,.3f/m.distance)*(m.invert?-1.f:1.f);
   weightL=.5f*g*polarGain(m.pattern,-30-m.angle);weightR=.5f*g*polarGain(m.pattern,30-m.angle);
  }
  void clear()noexcept{std::fill(line.begin(),line.end(),0);pos=0;low=high=0;}
  float tick(float l,float r)noexcept{
   float x=l*weightL+r*weightR;low+=loAlpha*(x-low);high+=hiAlpha*(x-high);x+=bass*low+treble*(x-high);
   if(delay){float old=line[pos];line[pos]=x;pos=(pos+1)%delay;x=old;}return x;
  }
 };
 MicSettings cfg;std::array<Voice,2> voices;double ll=0,rr=0,lr=0,decay=.9999;
 public:
 void prepare(const MicSettings& s,double sr){validateMic(s);cfg=s;decay=std::exp(-1/(.3*sr));for(int i=0;i<2;i++)voices[i].prepare(s.mic[i],sr);clear();}
 void clear()noexcept{for(auto& v:voices)v.clear();ll=rr=lr=0;}
 float correlation()const noexcept{return micCorrelation(ll,rr,lr);}
 bool hasSignal()const noexcept{return ll+rr>1e-9;}
 void process(float* l,float* r,int n)noexcept{
  for(int i=0;i<n;i++){
   float a=l[i],b=r[i];
   if(cfg.enabled){
    float x=voices[0].tick(a,b),y=cfg.technique==MicMono?x:voices[1].tick(a,b);
    if(cfg.technique==MicMS){a=x+y*cfg.width;b=x-y*cfg.width;}
    else{float m=.5f*(x+y),side=.5f*(x-y)*cfg.width;a=m+side;b=m-side;}
    l[i]=a;r[i]=b;
   }
   ll=decay*ll+(1-decay)*a*a;rr=decay*rr+(1-decay)*b*b;lr=decay*lr+(1-decay)*a*b;
  }
 }
};
}
