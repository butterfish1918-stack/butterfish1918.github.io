#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
namespace orion {
struct SoundcheckSettings {float trimDb=0,referenceDb=-18,ceilingDb=-6;bool guard=false;};
inline void validateSoundcheck(const SoundcheckSettings& s){
 auto valid=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
 if(!valid(s.trimDb,-24,24)||!valid(s.referenceDb,-24,-12)||!valid(s.ceilingDb,-12,-1))throw std::runtime_error("Invalid recording calibration");
}
inline float levelDb(double x)noexcept{return float(20*std::log10(std::max(1e-6,x)));}
struct RecordLevel {
 float peak=0;double sum=0,vu=0;uint64_t count=0;bool overload=false;
 void reset()noexcept{*this={};}
 void add(const float* l,const float* r,int n,double decay)noexcept{
  for(int i=0;i<n;i++){float a=l[i],b=r[i];if(!std::isfinite(a)||!std::isfinite(b)){overload=true;continue;}
   peak=std::max({peak,std::abs(a),std::abs(b)});overload|=std::abs(a)>1||std::abs(b)>1;sum+=double(a)*a+double(b)*b;count+=2;
   vu=decay*vu+(1-decay)*.5*(std::abs(double(a))+std::abs(double(b)));
  }
 }
 float peakDb()const noexcept{return levelDb(peak);}
 float rmsDb()const noexcept{return levelDb(count?std::sqrt(sum/count):0);}
 // Rectified averaging, approximately sine RMS calibrated; not certified VU ballistics.
 float vuDb(float reference)const noexcept{return levelDb(vu*1.11072073454)-reference;}
};
inline float suggestedTrim(const SoundcheckSettings& s,const RecordLevel& in)noexcept{
 if(!in.count||in.peak<1e-6f)return s.trimDb;
 return std::clamp(std::min(s.trimDb,s.ceilingDb-in.peakDb()),-24.f,24.f);
}
struct SoundcheckStrip {
 SoundcheckSettings cfg;std::array<RecordLevel,7> stages{};double decay=.999;float gain=1;
 void prepare(const SoundcheckSettings& s,double sr){validateSoundcheck(s);cfg=s;gain=std::pow(10.f,s.trimDb/20);decay=std::exp(-1/(.065*sr));clear();}
 void clear()noexcept{for(auto& x:stages)x.reset();}
 void inspect(int stage,const float* l,const float* r,int n)noexcept{stages[stage].add(l,r,n,decay);}
 void preamp(float* l,float* r,int n)noexcept{inspect(0,l,r,n);if(gain!=1)for(int i=0;i<n;i++){l[i]*=gain;r[i]*=gain;}inspect(1,l,r,n);}
 bool overloaded()const noexcept{for(size_t i=1;i<stages.size();i++)if(stages[i].overload)return true;return false;}
};
}
