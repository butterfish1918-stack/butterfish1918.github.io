#pragma once
#include "layers.hpp"
namespace orion {
constexpr int maxInstrumentOutputs=8;
struct OutputRoute {int target=-1;float gain=1,pan=0;bool invert=false;};
using OutputRoutes=std::array<OutputRoute,maxInstrumentOutputs>;
inline OutputRoutes defaultOutputs(){OutputRoutes r{};r[0].target=-2;return r;} // -2 self, -1 off
inline int outputTarget(const OutputRoute& r,int source) noexcept{return r.target==-2?source:r.target;}
inline void validateOutput(const OutputRoute& r,int tracks){
 if(r.target< -2||r.target>=tracks||!std::isfinite(r.gain)||r.gain<0||r.gain>2||!std::isfinite(r.pan)||r.pan< -1||r.pan>1)throw std::runtime_error("Invalid instrument output route");
}
inline void sumOutput(const OutputRoute& route,const LayerSettings& layer,const float* l,const float* r,float* left,float* right,int n)noexcept{
 LayerSettings combined=layer;combined.gain*=route.gain;combined.pan=std::clamp(combined.pan+route.pan,-1.f,1.f);combined.invert=combined.invert!=route.invert;
 sumLayer(combined,l,r,left,right,n);
}
}
