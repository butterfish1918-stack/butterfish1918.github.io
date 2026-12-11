#pragma once
#include "soundcheck.hpp"
#include "latency.hpp"
namespace orion {
struct EffectAudition {
 bool enabled=false,bypass=false;float trimDb=0;int latency=0;StereoDelay reference;RecordLevel input,output;
 bool altersSignal()const noexcept{return enabled&&(bypass||trimDb!=0);}
 void clearMeters()noexcept{input.reset();output.reset();}
 void prepare(int delay){latency=delay;reference.prepare(enabled?delay:0);if(enabled&&!bypass)clearMeters();}
 void resetDelay()noexcept{reference.clear();}
 bool measurable()const noexcept{return input.count&&output.count&&input.rmsDb()>-90&&output.rmsDb()>-90&&!input.overload&&!output.overload;}
 float matchDb()const noexcept{return measurable()?std::clamp(input.rmsDb()-output.rmsDb(),-12.f,12.f):0.f;}
 float safeMatchDb()const noexcept{return measurable()?std::clamp(std::min(matchDb(),-1.f-output.peakDb()),-12.f,12.f):0.f;}
 void setTrim(float db){if(!std::isfinite(db)||db< -12||db>12)throw std::runtime_error("Audition trim must be within +/-12 dB");trimDb=db;}
 void measure(const float* il,const float* ir,const float* ol,const float* oright,int n)noexcept{input.add(il,ir,n,0.999);output.add(ol,oright,n,0.999);}
 void apply(float* l,float* r,int n)const noexcept{float gain=std::pow(10.f,trimDb/20);for(int i=0;i<n;i++){l[i]*=gain;r[i]*=gain;}}
};
}
