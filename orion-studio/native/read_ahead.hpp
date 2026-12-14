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
  n=std::min(n,free());if(!n)return 0;auto h=head.load(std::memory_order_relaxed);auto k=size_t(h%l.size()),first=std::min(n,l.size()-k);
  std::copy_n(a,first,l.data()+k);std::copy_n(b,first,r.data()+k);if(n>first){std::copy_n(a+first,n-first,l.data());std::copy_n(b+first,n-first,r.data());}head.store(h+n,std::memory_order_release);return n;
 }
 bool contains(uint64_t first,uint64_t last)const noexcept{
  return last>=first&&first>=tail.load(std::memory_order_relaxed)&&last<=head.load(std::memory_order_acquire);
 }
 // Consumer copies only published samples; tail remains unchanged until explicitly consumed.
 bool readBlock(uint64_t start,float* a,float* b,size_t n)const noexcept{
  if(!n)return true;if(n>l.size()||start>UINT64_MAX-n||!contains(start,start+n))return false;
  auto k=size_t(start%l.size()),first=std::min(n,l.size()-k);
  std::copy_n(l.data()+k,first,a);std::copy_n(r.data()+k,first,b);
  if(n>first){std::copy_n(l.data(),n-first,a+first);std::copy_n(r.data(),n-first,b+first);}return true;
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
 auto first=uint64_t(position(a));if(first>=sourceFrames)return true;
 auto last=std::min(uint64_t(position(b-1)),sourceFrames-1);
 auto requiredEnd=std::min(last+1,sourceFrames-1)+1;
 // Do not mix a partial block or advance the consumer on insufficient look-ahead.
 if(!cache.contains(first,requiredEnd))return false;cache.consumeBefore(first);
 for(auto f=a;f<b;f++){double t=window.seconds(f);double p=position(f);auto i=uint64_t(p);if(i>=sourceFrames)break;auto j=std::min(i+1,sourceFrames-1);float al,ar,bl,br;if(!cache.read(i,al,ar)||!cache.read(j,bl,br))return false;
  float frac=float(p-i),env=clipEnvelope(s,t);
  float x=al+(bl-al)*frac,y=ar+(br-ar)*frac;if(std::isfinite(x))l[f-frame]+=x*env;if(std::isfinite(y))r[f-frame]+=y*env;
 }
 cache.consumeBefore(uint64_t(position(b)));return true;
}
}
