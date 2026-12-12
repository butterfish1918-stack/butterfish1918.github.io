#pragma once
#include "audio_clip.hpp"
namespace orion {
struct PunchRange {int firstStep=0,lastStep=0;double fade=.02;};
struct PunchFrames {uint64_t first=0,last=0,cross=0;};
inline PunchFrames punchFrames(PunchRange p,int steps,double bpm,double rate,uint64_t frames){
 if(p.firstStep<0||p.lastStep<=p.firstStep||p.lastStep>steps||!std::isfinite(bpm)||bpm<30||bpm>300||!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(p.fade)||p.fade<0||p.fade>.5)throw std::runtime_error("Invalid punch range or crossfade");
 PunchFrames f{uint64_t(std::llround(p.firstStep*15./bpm*rate)),std::min(frames,uint64_t(std::llround(p.lastStep*15./bpm*rate))),uint64_t(std::llround(p.fade*rate))};
 if(f.first>=f.last||f.cross>(f.last-f.first)/2)throw std::runtime_error("Punch range too short or crossfade too long");return f;
}
inline double punchWeight(PunchFrames p,uint64_t frame)noexcept{
 if(frame<p.first||frame>=p.last)return 0;
 if(!p.cross)return 1;
 return std::min({1.,double(frame-p.first)/p.cross,double(p.last-1-frame)/p.cross});
}
inline void blendPunchBlock(float* l,float* r,const float* dl,const float* dr,int n,uint64_t frame,PunchFrames p){
 for(int i=0;i<n;i++){auto w=punchWeight(p,frame+uint64_t(i));if(!std::isfinite(l[i])||!std::isfinite(r[i])||!std::isfinite(dl[i])||!std::isfinite(dr[i]))throw std::runtime_error("Invalid sample in punch source");l[i]=float((1-w)*l[i]+w*dl[i]);r[i]=float((1-w)*r[i]+w*dr[i]);}
}
inline bool fullPunchTake(const AudioClip& c,double rate,uint64_t frames){
 return c.spec.take&&c.spec.batch.empty()&&c.spec.step==0&&c.spec.offset==0&&c.spec.fadeIn==0&&c.spec.fadeOut==0&&c.spec.gain==1&&c.diskRate==rate&&c.diskFrames==frames&&std::abs(c.spec.length-frames/rate)<1e-8;
}
}
