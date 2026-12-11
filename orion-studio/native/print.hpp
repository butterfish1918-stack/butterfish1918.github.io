#pragma once
#include "audio_clip.hpp"
namespace orion {
struct PrintProgress {
 uint64_t skip=0,written=0;bool ready=false,failed=false;
 void capture(AudioData& data,const float* l,const float* r,int n,uint64_t frame)noexcept{
  if(failed||ready||n<=0)return;
  auto size=uint64_t(data.left.size());
  if(!size||data.right.size()!=size){failed=true;return;}
  auto begin=std::max(frame,skip),end=std::min(frame+uint64_t(n),skip+size);
  if(end<=begin)return;
  if(begin-skip!=written){failed=true;return;}
  for(uint64_t f=begin;f<end;f++){
   float a=l[f-frame],b=r[f-frame];
   if(!std::isfinite(a)||!std::isfinite(b)||std::abs(a)>1.f||std::abs(b)>1.f){failed=true;return;}
   data.left[f-skip]=a;data.right[f-skip]=b;
  }
  written=end-skip;ready=written==size;
 }
};
}
