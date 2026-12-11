#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace orion {
constexpr int instrumentLayers=4;
struct LayerSettings {
 int low=0,high=127,velocityLow=1,velocityHigh=127,transpose=0;
 float gain=1,pan=0;bool invert=false,mute=false;
};
inline void validateLayer(const LayerSettings& s){
 if(s.low<0||s.high>127||s.low>s.high||s.velocityLow<1||s.velocityHigh>127||s.velocityLow>s.velocityHigh||s.transpose< -48||s.transpose>48||!std::isfinite(s.gain)||s.gain<0||s.gain>2||!std::isfinite(s.pan)||s.pan< -1||s.pan>1)throw std::runtime_error("Invalid instrument layer settings");
}
inline int layerPitch(const LayerSettings& s,int pitch,int velocity)noexcept{
 if(pitch<s.low||pitch>s.high||velocity<s.velocityLow||velocity>s.velocityHigh)return -1;
 int mapped=pitch+s.transpose;return mapped>=0&&mapped<=127?mapped:-1;
}
inline void sumLayer(const LayerSettings& s,const float* l,const float* r,float* left,float* right,int n)noexcept{
 if(s.mute)return;float gl=s.gain*(s.invert?-1.f:1.f)*std::sqrt(std::max(0.f,1-s.pan)),gr=s.gain*(s.invert?-1.f:1.f)*std::sqrt(std::max(0.f,1+s.pan));
 for(int i=0;i<n;i++){left[i]+=std::isfinite(l[i])?l[i]*gl:0;right[i]+=std::isfinite(r[i])?r[i]*gr:0;}
}
inline std::array<int,instrumentLayers> layerDelays(const std::array<int,instrumentLayers>& latency,const std::array<bool,instrumentLayers>& active,int limit){
 int max=0;for(int i=0;i<instrumentLayers;i++)if(active[i]){if(latency[i]<0||latency[i]>limit)throw std::runtime_error("Layer latency exceeds limit");max=std::max(max,latency[i]);}
 std::array<int,instrumentLayers> result{};for(int i=0;i<instrumentLayers;i++)if(active[i])result[i]=max-latency[i];return result;
}
}
