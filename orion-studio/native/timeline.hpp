#pragma once
#include "audio_clip.hpp"
namespace orion {
enum class TimelineEdit {Move,TrimStart,TrimEnd,Split,Duplicate,FadeIn,FadeOut,Remove,Undo,Redo,ClearFades,Crossfade,SetFades};
struct TimelineFades {double in=0,out=0;FadeCurve inCurve=FadeCurve::Linear,outCurve=FadeCurve::Linear;};
inline ClipSpec setTimelineFades(ClipSpec c,const TimelineFades& fades,int tracks,int steps,double bpm){if(c.take)throw std::runtime_error("Performance takes are protected; use Takes / comp");c.fadeIn=fades.in;c.fadeOut=fades.out;c.inCurve=fades.inCurve;c.outCurve=fades.outCurve;validateClip(c,tracks,steps,bpm);return c;}
inline const char* timelineEditName(TimelineEdit e){switch(e){case TimelineEdit::Move:return "Move clip";case TimelineEdit::TrimStart:return "Trim start";case TimelineEdit::TrimEnd:return "Trim end";case TimelineEdit::Split:return "Split clip";case TimelineEdit::Duplicate:return "Duplicate clip";case TimelineEdit::FadeIn:return "Fade in";case TimelineEdit::FadeOut:return "Fade out";case TimelineEdit::Remove:return "Remove reference";case TimelineEdit::ClearFades:return "Clear fades";case TimelineEdit::Crossfade:return "Crossfade overlap";case TimelineEdit::SetFades:return "Set precision fades";default:return "Timeline edit";}}
inline int snapTimelineStep(double step,int grid,int maxStep){if(grid<1||maxStep<0||!std::isfinite(step))throw std::runtime_error("Invalid timeline snap");return int(std::clamp<int64_t>(std::llround(std::clamp(step,0.,double(maxStep))/grid)*int64_t(grid),int64_t(0),int64_t(maxStep)));}
template<class T> struct TimelineHistory {
 static constexpr size_t limit=32;std::vector<T> past,future;
 static void push(std::vector<T>& stack,T state){stack.push_back(std::move(state));if(stack.size()>limit)stack.erase(stack.begin());}
 void record(const T& current){push(past,current);future.clear();}
 T restore(const T& current,bool undo){auto& from=undo?past:future;auto& to=undo?future:past;if(from.empty())throw std::runtime_error(undo?"No earlier timeline edit":"No later timeline edit");T next=from.back();push(to,current);from.pop_back();return next;}
 void swap(TimelineHistory& other)noexcept{past.swap(other.past);future.swap(other.future);}
};
// Prepare history and clip state privately; a throwing validation/reset leaves both unchanged.
template<class T,class Validate,class Reset> void commitTimelineEdit(T& current,TimelineHistory<T>& history,T next,TimelineHistory<T> staged,Validate&& validate,Reset&& reset){
 validate(next);reset();current.swap(next);history.swap(staged);
}
inline double clipEndStep(const ClipSpec& c,double bpm){return c.step+c.length*bpm/15.;}
// Map the visible intersection to the original source, not a stretched thumbnail.
struct WaveformWindow {double firstStep=0,lastStep=0,sourceFirst=0,sourceLast=0;bool visible()const noexcept{return lastStep>firstStep&&sourceLast>sourceFirst;}};
inline WaveformWindow waveformWindow(const ClipSpec& c,double first,double last,double bpm,double sourceSeconds)noexcept{
 if(!std::isfinite(first)||!std::isfinite(last)||!std::isfinite(bpm)||bpm<=0||!std::isfinite(sourceSeconds)||sourceSeconds<=0||!std::isfinite(c.offset)||c.offset<0||!std::isfinite(c.length)||c.length<=0||c.offset>=sourceSeconds)return {};
 double duration=std::min(c.length,sourceSeconds-c.offset);
 double a=std::max(first,double(c.step)),b=std::min(last,c.step+duration*bpm/15.);
 if(b<=a)return {};
 return {a,b,std::clamp(c.offset+(a-c.step)*15./bpm,c.offset,sourceSeconds),std::clamp(c.offset+(b-c.step)*15./bpm,c.offset,sourceSeconds)};
}
inline std::vector<ClipSpec> editTimelineClip(const ClipSpec& source,TimelineEdit edit,int step,int tracks,int steps,double bpm,double sourceSeconds=-1.){
 validateClip(source,tracks,steps,bpm);
 if(source.take)throw std::runtime_error("Performance takes are protected; use Takes / comp");
 if(step<0||step>steps)throw std::runtime_error("Timeline cursor outside arrangement");
 auto c=source;double cut=(step-source.step)*15./bpm;
 if(edit==TimelineEdit::Move){c.step=step;validateClip(c,tracks,steps,bpm);return {c};}
 if(edit==TimelineEdit::Duplicate){c.step=step;validateClip(c,tracks,steps,bpm);return {source,c};}
 if(edit==TimelineEdit::Remove)return {};
 if(edit==TimelineEdit::ClearFades){c.fadeIn=c.fadeOut=0;return {c};}
 if(edit==TimelineEdit::FadeIn||edit==TimelineEdit::FadeOut){if(cut<0||cut>source.length+1e-8)throw std::runtime_error("Place fade handle inside clip");if(edit==TimelineEdit::FadeIn)c.fadeIn=std::clamp(cut,0.,c.length-c.fadeOut);else c.fadeOut=std::clamp(c.length-cut,0.,c.length-c.fadeIn);validateClip(c,tracks,steps,bpm);return {c};}
 if(edit==TimelineEdit::TrimStart||edit==TimelineEdit::TrimEnd){
  bool start=edit==TimelineEdit::TrimStart;
  if(start){c.step=step;c.offset+=cut;c.length-=cut;}else c.length=cut;
  if(c.length<=1e-8)throw std::runtime_error("Trim must leave a positive clip length");
  if(c.offset< -1e-8)throw std::runtime_error("Trim exceeds beginning of original audio");
  c.offset=std::max(0.,c.offset);
  bool extends=start?cut<0:cut>source.length+1e-8;
  if(extends&&(!std::isfinite(sourceSeconds)||sourceSeconds<=0))throw std::runtime_error("Original audio duration unavailable for extension");
  if(sourceSeconds>0&&c.offset+c.length>sourceSeconds+1e-8)throw std::runtime_error("Trim exceeds end of original audio");
  // Preserve fade lengths where possible; give the stationary edge priority.
  if(start){c.fadeOut=std::min(c.fadeOut,c.length);c.fadeIn=std::min(c.fadeIn,std::max(0.,c.length-c.fadeOut));}
  else{c.fadeIn=std::min(c.fadeIn,c.length);c.fadeOut=std::min(c.fadeOut,std::max(0.,c.length-c.fadeIn));}
 }else if(edit==TimelineEdit::Split){
  if(cut<=0||cut>=source.length)throw std::runtime_error("Place cursor inside clip");
  if(cut<source.fadeIn||source.length-cut<source.fadeOut)throw std::runtime_error("Split outside existing fades");
  auto right=source;right.step=step;right.offset+=cut;right.length-=cut;right.fadeIn=0;c.length=cut;c.fadeOut=0;
  validateClip(c,tracks,steps,bpm);validateClip(right,tracks,steps,bpm);return {c,right};
 }else throw std::runtime_error("Unknown timeline edit");
 validateClip(c,tracks,steps,bpm);return {c};
}
// A crossfade changes only the two overlapping metadata envelopes, never source audio.
inline bool sameTimelineEdit(const ClipSpec& a,const ClipSpec& b) noexcept{
 return a.track==b.track&&a.step==b.step&&a.offset==b.offset&&a.length==b.length&&a.fadeIn==b.fadeIn&&a.fadeOut==b.fadeOut&&a.inCurve==b.inCurve&&a.outCurve==b.outCurve;
}
struct TimelineCrossfade {size_t left,right;ClipSpec first,second;};
inline TimelineCrossfade timelineCrossfade(const std::vector<ClipSpec>& clips,size_t selected,int cursor,int tracks,int steps,double bpm){
 if(selected>=clips.size()||cursor<0||cursor>steps)throw std::runtime_error("Select a clip and place cursor in overlap");
 const auto& chosen=clips[selected];validateClip(chosen,tracks,steps,bpm);
 if(chosen.take)throw std::runtime_error("Performance takes are protected; use Takes / comp");
 size_t partner=clips.size();
 for(size_t i=0;i<clips.size();++i){const auto& other=clips[i];if(i==selected||other.track!=chosen.track||!other.active)continue;
  double a=std::max(chosen.step,other.step),b=std::min(clipEndStep(chosen,bpm),clipEndStep(other,bpm));
  if(b<=a+1e-8||cursor<a||cursor>=b)continue;
  if(partner!=clips.size()||other.take)throw std::runtime_error("Ambiguous overlap or protected take");
  partner=i;
 }
 if(partner==clips.size())throw std::runtime_error("Place cursor inside an overlap on the selected channel");
 size_t left=selected,right=partner;if(clips[left].step>clips[right].step)std::swap(left,right);
 auto a=clips[left],b=clips[right];validateClip(a,tracks,steps,bpm);validateClip(b,tracks,steps,bpm);
 double end=clipEndStep(a,bpm),rightEnd=clipEndStep(b,bpm);
 if(a.step>=b.step||end>=rightEnd-1e-8)throw std::runtime_error("Crossfade requires staggered clips, not nested or equal edges");
 for(size_t i=0;i<clips.size();++i){const auto& c=clips[i];if(i==left||i==right||c.track!=a.track||!c.active)continue;
  if(c.step<end-1e-8&&clipEndStep(c,bpm)>b.step+1e-8)throw std::runtime_error("Third clip intersects crossfade");
 }
 double duration=(end-b.step)*15./bpm;
 if(a.fadeIn+duration>a.length+1e-8||b.fadeOut+duration>b.length+1e-8)throw std::runtime_error("Crossfade conflicts with another fade");
 a.fadeOut=duration;b.fadeIn=duration;a.outCurve=b.inCurve=FadeCurve::Linear;validateClip(a,tracks,steps,bpm);validateClip(b,tracks,steps,bpm);
 return {left,right,a,b};
}
struct TimelineFilter {int track=-1;std::string batch;};
inline bool timelineVisible(const ClipSpec& c,bool archived,const TimelineFilter& filter){
 return (filter.track<0||filter.track==c.track)&&(filter.batch.empty()||(c.take&&c.batch==filter.batch))&&(archived||!c.take||c.active);
}
struct TimelineViewRange {int first=0,span=16;};
inline TimelineViewRange timelineZoomAt(int total,int requestedSpan,double anchor,double fraction){
 if(total<16||total>65536||!std::isfinite(anchor)||!std::isfinite(fraction))throw std::runtime_error("Invalid timeline zoom");
 int span=std::clamp(requestedSpan,1,total);int first=int(std::llround(std::clamp(anchor,0.,double(total))-std::clamp(fraction,0.,1.)*span));
 return {std::clamp(first,0,total-span),span};
}
inline int timelineNudge(int cursor,int direction,int grid,int total) {if(grid<1||total<0||cursor<0||cursor>total||(direction!=1&&direction!=-1))throw std::runtime_error("Invalid cursor nudge");return int(std::clamp<int64_t>(int64_t(cursor)+int64_t(direction)*grid,0,total));}
inline int timelineRulerInterval(int span,int pixels){
 if(span<1||pixels<1)throw std::runtime_error("Invalid timeline ruler");
 for(int n:{1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768,65536})if(double(n)*pixels/span>=70.)return n;
 return 65536;
}
inline TimelineViewRange timelineFocus(const ClipSpec& c,double bpm,int bars){
 if(bars<1||bars>4096||!std::isfinite(bpm)||bpm<=0||c.step<0||c.step>=bars*16||!std::isfinite(c.length)||c.length<=0)throw std::runtime_error("Invalid timeline focus");
 int end=int(std::ceil(std::min(double(bars*16),clipEndStep(c,bpm))));int span=std::clamp(((std::max(1,end-c.step)+15)/16)*16,16,bars*16);
 return {std::clamp(c.step,0,bars*16-span),span};
}
struct TimelineLane {int track=0;std::vector<size_t> clips;};
inline std::vector<TimelineLane> timelineLanes(const std::vector<ClipSpec>& clips,int tracks,double bpm,bool archived,const TimelineFilter& filter={}){
 std::vector<TimelineLane> lanes;
 for(int t=0;t<tracks;t++){if(filter.track>=0&&filter.track!=t)continue;std::vector<size_t> indices;for(size_t i=0;i<clips.size();i++)if(clips[i].track==t&&timelineVisible(clips[i],archived,filter))indices.push_back(i);if(!filter.batch.empty()&&indices.empty())continue;
  std::stable_sort(indices.begin(),indices.end(),[&](size_t a,size_t b){return clips[a].step<clips[b].step;});
  auto base=lanes.size();lanes.push_back({t,{}});
  for(auto i:indices){size_t k=base;for(;k<lanes.size();k++)if(lanes[k].clips.empty()||clipEndStep(clips[lanes[k].clips.back()],bpm)<=clips[i].step+1e-8)break;if(k==lanes.size())lanes.push_back({t,{}});lanes[k].clips.push_back(i);}
 }return lanes;
}
}
