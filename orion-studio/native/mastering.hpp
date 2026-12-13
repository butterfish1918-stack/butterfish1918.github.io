#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace orion {
struct MasterSettings {float input=1,output=1;bool legacySaturation=false;};
inline void validateMaster(const MasterSettings& s){
 if(!std::isfinite(s.input)||s.input<0||s.input>4||!std::isfinite(s.output)||s.output<0||s.output>4)throw std::runtime_error("Invalid mastering gain");
}
struct StereoMeter {
 float peak=0,rms=0;double sum=0;unsigned samples=0;bool clip=false;
 void reset() noexcept {peak=rms=0;sum=0;samples=0;clip=false;}
 void add(float a,float b) noexcept {
  peak=std::max({peak,std::abs(a),std::abs(b)});clip|=std::abs(a)>1||std::abs(b)>1;sum+=double(a)*a+double(b)*b;samples+=2;
 }
 void finish() noexcept {rms=samples?float(std::sqrt(sum/samples)):0;}
};
inline bool finiteStereoGain(const float* l,const float* r,int n,float gain)noexcept{
 if(!l||!r||n<0||!std::isfinite(gain))return false;
 for(int i=0;i<n;i++)if(!std::isfinite(l[i])||!std::isfinite(r[i])||!std::isfinite(l[i]*gain)||!std::isfinite(r[i]*gain))return false;
 return true;
}
inline float cleanSample(float x) noexcept{return std::isfinite(x)?x:0;}
inline void trimMaster(float* l,float* r,int n,float gain,StereoMeter& meter)noexcept{
 meter.reset();for(int i=0;i<n;i++){l[i]=cleanSample(l[i]*gain);r[i]=cleanSample(r[i]*gain);meter.add(l[i],r[i]);}meter.finish();
}
inline void finishMaster(float* l,float* r,int n,const MasterSettings& s,StereoMeter& meter)noexcept{
 meter.reset();for(int i=0;i<n;i++){float a=cleanSample(l[i]*s.output),b=cleanSample(r[i]*s.output);if(s.legacySaturation){a=std::tanh(a);b=std::tanh(b);}l[i]=a;r[i]=b;meter.add(a,b);}meter.finish();
}
inline void monitorMaster(float* l,float* r,int n,float gain,bool mono,bool dim,bool mute)noexcept{
 float g=mute?0:gain*(dim?.1f:1.f);
 for(int i=0;i<n;i++){float a=l[i],b=r[i];if(mono)a=b=.5f*a+.5f*b;l[i]=std::clamp(cleanSample(a*g),-1.f,1.f);r[i]=std::clamp(cleanSample(b*g),-1.f,1.f);}
}
}
