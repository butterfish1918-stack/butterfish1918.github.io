#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
namespace orion {
struct Performer {
 bool enabled=false;uint32_t seed=1977;
 float groove=6,timing=4,offset=0,velocity=5,phrasing=5,length=4,swing=0;
};
inline void validatePerformer(const Performer& p){
 auto valid=[](float x,float a,float b){return std::isfinite(x)&&x>=a&&x<=b;};
 if(!valid(p.groove,0,30)||!valid(p.timing,0,30)||!valid(p.offset,-40,40)||!valid(p.velocity,0,20)||!valid(p.phrasing,0,20)||!valid(p.length,0,30)||!valid(p.swing,0,35))throw std::runtime_error("Invalid performer settings");
}
inline uint32_t performanceHash(uint32_t x)noexcept{x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
inline double bipolar(uint32_t seed,uint32_t key)noexcept{return double(performanceHash(seed^performanceHash(key)))/2147483647.5-1.;}
struct PlayedNote {uint64_t start=0,end=1;int velocity=90;};
inline PlayedNote performNote(const Performer& p,uint32_t ensemble,int track,int step,int duration,int pitch,int velocity,double sr,double bpm,int totalSteps)noexcept{
 double stepSize=sr*15./bpm;
 uint64_t limit=uint64_t(std::llround(totalSteps*stepSize));
 int last=std::min(totalSteps,step+duration);
 if(!p.enabled)return {uint64_t(std::llround(step*stepSize)),uint64_t(std::llround(last*stepSize)),velocity};
 // Shared slow-moving beat displacement, plus per-performer beat variation. Chords and stacked VSTs retain coherence.
 uint32_t beat=uint32_t(step/4),voice=performanceHash(p.seed^uint32_t(track+1)*0x9e3779b9u);
 double f=(step%4)/4.;
 double collective=(1-f)*bipolar(ensemble,beat)+f*bipolar(ensemble,beat+1);
 double personal=bipolar(voice,uint32_t(step));
 double shift=(p.offset+p.groove*collective+p.timing*personal)*sr/1000.;
 if(step%2)shift+=p.swing/100.*stepSize;
 shift=std::clamp(shift,-.42*stepSize,.42*stepSize);
 auto start=uint64_t(std::clamp(std::llround(step*stepSize+shift),0ll,static_cast<long long>(limit-1)));
 double shape=std::sin(3.141592653589793*(step%64)/64.);
 double phrase=p.phrasing*(2*shape-1);
 uint32_t noteKey=uint32_t(step)*131u+uint32_t(pitch);
 int vel=std::clamp(int(std::lround(velocity+phrase+p.velocity*bipolar(voice^0xab63u,noteKey))),1,127);
 double hold=(last-step)*stepSize*(1.+p.length/100.*bipolar(voice^0x6bb7u,noteKey));
 auto end=std::min(limit,start+uint64_t(std::max(1ll,std::llround(hold))));
 return {start,end,vel};
}
}
