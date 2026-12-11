#pragma once
#include "latency.hpp"
#include <cmath>
#include <string>
namespace orion {
constexpr int groupCount=4;
struct GroupSettings {std::string name;float gain=1;bool mute=false;};
inline void validateGroup(const GroupSettings& g){if(g.name.size()>100||!std::isfinite(g.gain)||g.gain<0||g.gain>2)throw std::runtime_error("Invalid group settings");}
inline void validateGroupRoute(int route){if(route< -1||route>=groupCount)throw std::runtime_error("Invalid group route");}
struct GroupTiming {int maximum=0;std::array<int,groupCount> delay{},latency{};};
inline GroupTiming planGroups(const std::array<int,groupCount>& latency){
 GroupTiming p;p.latency=latency;for(int v:latency){if(v<0||v>maxCompensation)throw std::runtime_error("Group latency exceeds limit");p.maximum=std::max(p.maximum,v);}
 for(int i=0;i<groupCount;i++)p.delay[i]=p.maximum-latency[i];return p;
}
inline void sumGroup(const GroupSettings& g,const float* l,const float* r,float* left,float* right,int n)noexcept{
 if(g.mute)return;for(int i=0;i<n;i++){left[i]+=std::isfinite(l[i])?l[i]*g.gain:0;right[i]+=std::isfinite(r[i])?r[i]*g.gain:0;}
}
}
