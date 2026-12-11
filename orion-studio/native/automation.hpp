#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>
namespace orion {
struct AutomationPoint {int step=0;float value=0;};
using Lane=std::vector<AutomationPoint>;
using Automation=std::array<Lane,3>; // gain, pan, send
inline void validateAutomation(const Automation& lanes,int maxStep){
 for(size_t k=0;k<lanes.size();k++){auto& lane=lanes[k];if(lane.size()>256)throw std::runtime_error("Too many automation points");int prev=-1;for(auto& p:lane){if(p.step<=prev||p.step<0||p.step>maxStep||!std::isfinite(p.value)||p.value<(k==1?-1.f:0.f)||p.value>1.f)throw std::runtime_error("Invalid automation point");prev=p.step;}}
}
inline float automationAt(const Lane& lane,double step,float fallback) noexcept {
 if(lane.empty()||step<lane.front().step)return fallback;
 if(step>=lane.back().step)return lane.back().value;
 auto hi=std::upper_bound(lane.begin(),lane.end(),step,[](double s,const AutomationPoint& p){return s<p.step;});
 const auto& a=*(hi-1);const auto& b=*hi;return a.value+(b.value-a.value)*float((step-a.step)/(b.step-a.step));
}
}
