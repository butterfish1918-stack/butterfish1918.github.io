#pragma once
#include "audio_clip.hpp"
namespace orion {
// Threshold crossing is a candidate, not proof of electrical round-trip latency.
inline int64_t hardwareTransient(const float* l,const float* r,size_t frames,double threshold,size_t consecutive=3){
 if(!l||!frames||!std::isfinite(threshold)||threshold<=0||threshold>=1||!consecutive)throw std::runtime_error("Invalid transient search");
 size_t run=0;for(size_t i=0;i<frames;i++){if(!std::isfinite(l[i])||(r&&!std::isfinite(r[i])))throw std::runtime_error("Invalid calibration samples");double peak=std::max(std::abs(l[i]),r?std::abs(r[i]):0.f);run=peak>=threshold?run+1:0;if(run==consecutive)return int64_t(i+1-run);}return -1;
}
inline double hardwareDelayMs(double measuredMs,double expectedMs){
 if(!std::isfinite(measuredMs)||!std::isfinite(expectedMs)||measuredMs<0||expectedMs<0||measuredMs>600000||expectedMs>600000)throw std::runtime_error("Invalid reference times");
 return measuredMs-expectedMs;
}
inline ClipSpec alignedHardwareClip(std::string path,int track,int step,double delayMs,double rate,uint64_t frames,int tracks,int steps,double bpm){
 if(!std::isfinite(delayMs)||delayMs<0||delayMs>10000||!std::isfinite(rate)||rate<8000||rate>192000||!frames||frames>rate*600||!std::isfinite(bpm)||bpm<30||bpm>300||step<0||step>=steps)throw std::runtime_error("Alignment requires a non-negative delay up to 10000 ms and a valid placement");
 auto skip=uint64_t(std::llround(delayMs*rate/1000.));if(skip>=frames)throw std::runtime_error("Correction would remove the entire recording");
 ClipSpec c;c.path=std::move(path);c.track=track;c.step=step;c.offset=skip/rate;c.length=std::min((frames-skip)/rate,(steps-step)*15./bpm);
 c.provenance="Hardware return; manually confirmed source offset "+std::to_string(c.offset)+" s";
 validateClip(c,tracks,steps,bpm);return c;
}
}
