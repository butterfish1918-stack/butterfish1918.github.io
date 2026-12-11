#pragma once
#include "audio_clip.hpp"
namespace orion {
enum class TimelineEdit {Move,TrimStart,TrimEnd,Split};
inline double clipEndStep(const ClipSpec& c,double bpm){return c.step+c.length*bpm/15.;}
inline std::vector<ClipSpec> editTimelineClip(const ClipSpec& source,TimelineEdit edit,int step,int tracks,int steps,double bpm){
 validateClip(source,tracks,steps,bpm);
 if(source.take)throw std::runtime_error("Performance takes are protected; use Takes / comp");
 if(step<0||step>steps)throw std::runtime_error("Timeline cursor outside arrangement");
 auto c=source;double cut=(step-source.step)*15./bpm;
 if(edit==TimelineEdit::Move){c.step=step;validateClip(c,tracks,steps,bpm);return {c};}
 if(cut<=0||cut>=source.length)throw std::runtime_error("Place cursor inside clip");
 if(edit==TimelineEdit::TrimStart){c.step=step;c.offset+=cut;c.length-=cut;}
 else if(edit==TimelineEdit::TrimEnd)c.length=cut;
 else if(edit==TimelineEdit::Split){
  if(cut<source.fadeIn||source.length-cut<source.fadeOut)throw std::runtime_error("Split outside existing fades");
  auto right=source;right.step=step;right.offset+=cut;right.length-=cut;right.fadeIn=0;c.length=cut;c.fadeOut=0;
  validateClip(c,tracks,steps,bpm);validateClip(right,tracks,steps,bpm);return {c,right};
 }else throw std::runtime_error("Unknown timeline edit");
 validateClip(c,tracks,steps,bpm);return {c};
}
struct TimelineLane {int track=0;std::vector<size_t> clips;};
inline std::vector<TimelineLane> timelineLanes(const std::vector<ClipSpec>& clips,int tracks,double bpm,bool archived){
 std::vector<TimelineLane> lanes;
 for(int t=0;t<tracks;t++){std::vector<size_t> indices;for(size_t i=0;i<clips.size();i++)if(clips[i].track==t&&(archived||!clips[i].take||clips[i].active))indices.push_back(i);
  std::stable_sort(indices.begin(),indices.end(),[&](size_t a,size_t b){return clips[a].step<clips[b].step;});
  auto base=lanes.size();lanes.push_back({t,{}});
  for(auto i:indices){size_t k=base;for(;k<lanes.size();k++)if(lanes[k].clips.empty()||clipEndStep(clips[lanes[k].clips.back()],bpm)<=clips[i].step+1e-8)break;if(k==lanes.size())lanes.push_back({t,{}});lanes[k].clips.push_back(i);}
 }return lanes;
}
}
