#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace orion {
constexpr size_t clipLimit=128, clipMemoryLimit=256*1024*1024;
enum class FadeCurve {Linear=0,Smooth=1,EqualPower=2};
inline bool validFadeCurve(FadeCurve c){return int(c)>=0&&int(c)<=2;}
inline double fadeWeight(double x,FadeCurve curve) noexcept {x=std::clamp(x,0.,1.);if(curve==FadeCurve::Smooth)return x*x*(3.-2.*x);if(curve==FadeCurve::EqualPower)return std::sin(x*1.57079632679489661923);return x;}
struct ClipSpec {
 int track=0,step=0;std::string path;double offset=0,length=1,fadeIn=0,fadeOut=0;float gain=1;bool take=false;bool active=true;std::string batch,date,comment;int rating=0;std::string dryPath,provenance;FadeCurve inCurve=FadeCurve::Linear,outCurve=FadeCurve::Linear;
};
inline float clipEnvelope(const ClipSpec& c,double t) noexcept {float env=c.gain;if(c.fadeIn>0)env*=float(fadeWeight(t/c.fadeIn,c.inCurve));if(c.fadeOut>0)env*=float(fadeWeight((c.length-t)/c.fadeOut,c.outCurve));return env;}
// Use a single absolute half-open sample window, rather than independently
// rounding the start and duration. Adjacent clips then share one boundary.
// The tiny tolerance absorbs floating-point error near exact integer samples.
struct ClipSampleWindow {
 double origin=0,rate=0;uint64_t first=0,last=0;
 double seconds(uint64_t frame)const noexcept{return std::max(0.,(double(frame)-origin)/rate);}
};
inline ClipSampleWindow clipSampleWindow(const ClipSpec& c,double rate,double bpm) noexcept{
 if(!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(bpm)||bpm<30||bpm>300||c.step<0||c.step>65536||!std::isfinite(c.length)||c.length<=0||c.length>600)return {};
 double origin=double(c.step)*15./bpm*rate,end=origin+c.length*rate;
 auto boundary=[](double x){return uint64_t(std::max(0.,std::ceil(x-1e-6)));};
 return {origin,rate,boundary(origin),boundary(end)};
}
constexpr size_t audioAssetLimit=clipLimit*2;
template<class R,class F> void forEachAsset(R& rack,F&& fn){for(auto& c:rack.clips){fn(c.path);if(!c.dryPath.empty())fn(c.dryPath);}}
inline void validateClip(const ClipSpec& c,int tracks,int steps,double bpm){
 if(c.dryPath.size()>4096||c.provenance.size()>1024||(!c.dryPath.empty()&&!c.take))throw std::runtime_error("Invalid dry association or provenance");
 double available=(steps-c.step)*15.0/bpm;if(c.batch.size()>80||c.date.size()>80||c.comment.size()>1024||c.rating<0||c.rating>5||(!c.take&&(!c.active||!c.batch.empty())))throw std::runtime_error("Invalid take metadata");
 if(c.track<0||c.track>=tracks||c.step<0||c.step>=steps||c.path.empty()||c.path.size()>4096||
 !std::isfinite(c.offset)||c.offset<0||c.offset>600||!std::isfinite(c.length)||c.length<=0||c.length>600||c.length>available+1e-8||
 !validFadeCurve(c.inCurve)||!validFadeCurve(c.outCurve)||!std::isfinite(c.fadeIn)||!std::isfinite(c.fadeOut)||c.fadeIn<0||c.fadeOut<0||c.fadeIn+c.fadeOut>c.length+1e-8||
 !std::isfinite(c.gain)||c.gain<0||c.gain>2)throw std::runtime_error("Invalid audio clip: track, position, trim, fades or gain");
}
inline void validateTakeTiming(const std::vector<ClipSpec>& clips,double oldBpm,int oldBars,double newBpm,int newBars){
 if((oldBpm!=newBpm||oldBars!=newBars)&&std::any_of(clips.begin(),clips.end(),[](auto& c){return c.take;}))throw std::runtime_error("Save a new project and remove its take references before changing tempo or arrangement length; archived performances have a fixed time origin.");
}
struct AudioData {
 double rate=48000;std::vector<float> left,right;
 double seconds()const{return left.size()/rate;}
 size_t bytes()const{return (left.size()+right.size())*sizeof(float);}
};
inline AudioData compPassage(const AudioData& base,const AudioData& donor,double start,double end,double fade){
 if(!std::isfinite(base.rate)||base.rate<8000||base.rate>192000||base.rate!=donor.rate||base.left.empty()||base.left.size()!=base.right.size()||base.left.size()!=donor.left.size()||base.left.size()!=donor.right.size()||!std::isfinite(start)||!std::isfinite(end)||!std::isfinite(fade)||start<0||end<=start||end>base.seconds()+1e-8||fade<0||fade>.5||2*fade>end-start)throw std::runtime_error("Comp requires matching takes and a valid passage/crossfade");
 auto first=size_t(std::llround(start*base.rate)),last=std::min(base.left.size(),size_t(std::llround(end*base.rate))),cross=size_t(std::llround(fade*base.rate));
 if(last<=first||cross>(last-first)/2)throw std::runtime_error("Comp passage too short");
 AudioData out=base;
 for(size_t i=first;i<last;i++){double w=cross?std::min({1.,double(i-first)/cross,double(last-1-i)/cross}):1.;
  out.left[i]=float((1-w)*base.left[i]+w*donor.left[i]);out.right[i]=float((1-w)*base.right[i]+w*donor.right[i]);}
 return out;
}
struct AudioClip {
 ClipSpec spec;std::shared_ptr<const AudioData> audio;
 double diskRate=0;uint64_t diskFrames=0;
 size_t residentBytes()const noexcept{return audio?audio->bytes():0;}
 bool resident()const noexcept{return bool(audio);}
 void unloadToDisk(){if(audio){diskRate=audio->rate;diskFrames=audio->left.size();audio.reset();}validateSource();}
 void archive(){if(!spec.take||spec.active)throw std::runtime_error("Only inactive takes may be archived");unloadToDisk();}
 void validateSource()const{
  double rate=audio?audio->rate:diskRate;uint64_t frames=audio?audio->left.size():diskFrames;
  if((audio&&audio->left.size()!=audio->right.size())||!frames||!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(spec.offset)||!std::isfinite(spec.length)||spec.offset<0||spec.length<=0||spec.offset+spec.length>frames/rate+1e-8)throw std::runtime_error("Missing or invalid clip audio");
 }
 void hydrate(std::shared_ptr<const AudioData> data){
  if(!data||data->left.empty()||data->left.size()!=data->right.size()||(diskFrames&&(data->left.size()!=diskFrames||data->rate!=diskRate)))throw std::runtime_error("Archived WAV format or length changed");
  auto copy=*this;copy.audio=std::move(data);copy.validateSource();audio=std::move(copy.audio);
 }
 void mix(float* l,float* r,int n,uint64_t frame,double rate,double bpm)const noexcept{
  if(!audio||audio->left.empty()||n<=0)return;
  auto window=clipSampleWindow(spec,rate,bpm);
  auto a=std::max(frame,window.first),b=std::min(frame+uint64_t(n),window.last);if(a>=b)return;
  for(uint64_t f=a;f<b;f++){double t=window.seconds(f);double p=(spec.offset+t)*audio->rate;size_t i=size_t(p);if(i>=audio->left.size())break;size_t j=std::min(i+1,audio->left.size()-1);float frac=float(p-i),env=clipEnvelope(spec,t);
   auto interpolate=[&](const std::vector<float>& x){float v=x[i]+(x[j]-x[i])*frac;return std::isfinite(v)?v*env:0.f;};
   l[f-frame]+=interpolate(audio->left);r[f-frame]+=interpolate(audio->right);}
 }
};
}
