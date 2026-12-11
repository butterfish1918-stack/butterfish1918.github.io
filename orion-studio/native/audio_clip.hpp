#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace orion {
constexpr size_t clipLimit=32, clipMemoryLimit=256*1024*1024;
struct ClipSpec {
 int track=0,step=0;std::string path;double offset=0,length=1,fadeIn=0,fadeOut=0;float gain=1;bool take=false;
};
inline void validateClip(const ClipSpec& c,int tracks,int steps,double bpm){
 double available=(steps-c.step)*15.0/bpm;
 if(c.track<0||c.track>=tracks||c.step<0||c.step>=steps||c.path.empty()||c.path.size()>4096||
 !std::isfinite(c.offset)||c.offset<0||c.offset>600||!std::isfinite(c.length)||c.length<=0||c.length>600||c.length>available+1e-8||
 !std::isfinite(c.fadeIn)||!std::isfinite(c.fadeOut)||c.fadeIn<0||c.fadeOut<0||c.fadeIn+c.fadeOut>c.length+1e-8||
 !std::isfinite(c.gain)||c.gain<0||c.gain>2)throw std::runtime_error("Invalid audio clip: track, position, trim, fades or gain");
}
struct AudioData {
 double rate=48000;std::vector<float> left,right;
 double seconds()const{return left.size()/rate;}
 size_t bytes()const{return (left.size()+right.size())*sizeof(float);}
};
struct AudioClip {
 ClipSpec spec;std::shared_ptr<const AudioData> audio;
 void validateSource()const{if(!audio||audio->left.empty()||audio->left.size()!=audio->right.size()||!std::isfinite(audio->rate)||audio->rate<8000||audio->rate>192000||spec.offset+spec.length>audio->seconds()+1e-8)throw std::runtime_error("Clip trim exceeds source audio");}
 void mix(float* l,float* r,int n,uint64_t frame,double rate,double bpm)const noexcept{
  if(!audio||audio->left.empty()||n<=0)return;
  auto start=uint64_t(std::llround(spec.step*15.0/bpm*rate));
  auto count=uint64_t(std::ceil(spec.length*rate));auto end=start+count;
  auto a=std::max(frame,start),b=std::min(frame+uint64_t(n),end);if(a>=b)return;
  for(uint64_t f=a;f<b;f++){double t=double(f-start)/rate;if(t>=spec.length)break;double p=(spec.offset+t)*audio->rate;size_t i=size_t(p);if(i>=audio->left.size())break;size_t j=std::min(i+1,audio->left.size()-1);float frac=float(p-i),env=spec.gain;if(spec.fadeIn>0)env*=float(std::min(1.0,t/spec.fadeIn));if(spec.fadeOut>0)env*=float(std::clamp((spec.length-t)/spec.fadeOut,0.0,1.0));
   auto interpolate=[&](const std::vector<float>& x){float v=x[i]+(x[j]-x[i])*frac;return std::isfinite(v)?v*env:0.f;};
   l[f-frame]+=interpolate(audio->left);r[f-frame]+=interpolate(audio->right);}
 }
};
}
