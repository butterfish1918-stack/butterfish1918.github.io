#pragma once
#include "audio_clip.hpp"
#include <atomic>
namespace orion {
// Single producer, single consumer; neither end modifies the other end's cursor.
class StereoReadAhead {
 std::vector<float> l,r;
 std::atomic<uint64_t> head,tail;
 public:
 StereoReadAhead(size_t capacity,uint64_t origin):l(capacity),r(capacity),head(origin),tail(origin){if(capacity<2)throw std::runtime_error("Invalid read-ahead capacity");}
 size_t capacity()const noexcept{return l.size();}
 size_t bytes()const noexcept{return 2*l.size()*sizeof(float);}
 uint64_t end()const noexcept{return head.load(std::memory_order_acquire);}
 size_t free()const noexcept{return l.size()-size_t(head.load(std::memory_order_relaxed)-tail.load(std::memory_order_acquire));}
 size_t write(const float* a,const float* b,size_t n)noexcept{
  n=std::min(n,free());auto h=head.load(std::memory_order_relaxed);for(size_t i=0;i<n;i++){auto k=(h+i)%l.size();l[k]=a[i];r[k]=b[i];}head.store(h+n,std::memory_order_release);return n;
 }
 bool read(uint64_t i,float& a,float& b)const noexcept{
  if(i<tail.load(std::memory_order_relaxed)||i>=head.load(std::memory_order_acquire))return false;
  auto k=i%l.size();a=l[k];b=r[k];return true;
 }
 void consumeBefore(uint64_t i)noexcept{auto old=tail.load(std::memory_order_relaxed);tail.store(std::max(old,std::min(i,head.load(std::memory_order_acquire))),std::memory_order_release);}
};
inline bool mixReadAhead(const ClipSpec& s,StereoReadAhead& cache,uint64_t sourceFrames,double sourceRate,float* l,float* r,int n,uint64_t frame,double rate,double bpm)noexcept{
 if(n<=0||!sourceFrames)return true;
 auto window=clipSampleWindow(s,rate,bpm);
 auto a=std::max(frame,window.first),b=std::min(frame+uint64_t(n),window.last);if(a>=b)return true;
 auto position=[&](uint64_t f){return (s.offset+window.seconds(f))*sourceRate;};
 auto first=uint64_t(position(a));cache.consumeBefore(first);
 for(auto f=a;f<b;f++){double t=window.seconds(f);double p=position(f);auto i=uint64_t(p);if(i>=sourceFrames)break;auto j=std::min(i+1,sourceFrames-1);float al,ar,bl,br;if(!cache.read(i,al,ar)||!cache.read(j,bl,br))return false;
  float frac=float(p-i),env=clipEnvelope(s,t);
  float x=al+(bl-al)*frac,y=ar+(br-ar)*frac;if(std::isfinite(x))l[f-frame]+=x*env;if(std::isfinite(y))r[f-frame]+=y*env;
 }
 cache.consumeBefore(uint64_t(position(b)));return true;
}
}
