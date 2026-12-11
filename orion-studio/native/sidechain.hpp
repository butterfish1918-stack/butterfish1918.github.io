#pragma once
#include "latency.hpp"
#include <cmath>
namespace orion {
struct Sidechain {int source=-1;float gain=1;};
inline void validateSidechain(const Sidechain& s,int tracks,int target){
 if(s.source< -1||s.source>=tracks||s.source==target||!std::isfinite(s.gain)||s.gain<0||s.gain>2)throw std::runtime_error("Invalid sidechain source or gain");
}
// Immutable, post-record/pre-mix keys. Every strip is aligned to the same recording boundary.
struct MixTiming {int boundary=0;LatencyPlan final;std::array<int,16> pre{},effect{};};
inline MixTiming planMixTiming(int tracks,const std::array<int,16>& recording,const std::array<int,16>& fx,int master){
 MixTiming p;auto initial=planLatency(tracks,recording,fx,master);for(int i=0;i<tracks;i++)p.boundary=std::max(p.boundary,recording[i]);
 std::array<int,16> aligned{};for(int i=0;i<tracks;i++){aligned[i]=p.boundary;p.pre[i]=p.boundary-recording[i];p.effect[i]=fx[i];}
 p.final=planLatency(tracks,aligned,fx,master);
 // Preserve original recording latency for audio clips and printing.
 p.final.instrument=recording;p.final.clipDelay=recording;return p;
}
inline void copySidechain(const Sidechain& route,int channels,const float* l,const float* r,float* a,float* b,int n)noexcept{
 for(int i=0;i<n;i++){float x=l&&r?l[i]*route.gain:0,y=l&&r?r[i]*route.gain:0;a[i]=channels==1?.5f*(x+y):x;b[i]=channels==1?0:y;}
}
}
