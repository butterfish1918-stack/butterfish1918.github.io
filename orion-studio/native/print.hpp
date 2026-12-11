#pragma once
#include "audio_clip.hpp"
#include <array>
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
inline uint64_t validateParallelPrint(uint64_t wet,size_t retained,bool dry,size_t replay=0){
 if(retained>clipMemoryLimit||replay>clipMemoryLimit-retained||wet>(clipMemoryLimit-retained-replay)/(dry?2:1))throw std::runtime_error("Dry/wet print exceeds available clip memory");
 return wet*(dry?2:1);
}
inline void validateReampRoute(int track,int tracks,const std::array<std::array<bool,16>,16>& routes){
 if(track<0||track>=tracks||tracks>16)throw std::runtime_error("Invalid reamp channel");
 for(int i=0;i<tracks;i++)if(i!=track&&(routes[track][i]||routes[i][track]))throw std::runtime_error("Reamp requires an isolated track: disable linked microphone, room, bleed or tape crosstalk routes first");
}
inline void copyReampBlock(const AudioData& data,float* l,float* r,int n,uint64_t frame)noexcept{
 for(int i=0;i<n;i++){auto f=frame+uint64_t(i);l[i]=f<data.left.size()?data.left[size_t(f)]:0.f;r[i]=f<data.right.size()?data.right[size_t(f)]:0.f;}
}
struct PrintSelection {
 std::array<bool,16> tracks{};bool dry=false;
 size_t count()const noexcept{return size_t(std::count(tracks.begin(),tracks.end(),true));}
};
inline uint64_t validatePrintSelection(const PrintSelection& selected,const std::array<bool,16>& committed,const std::array<std::array<bool,16>,16>& routes,int tracks,uint64_t frames,size_t retainedBytes,size_t clipCount,size_t replaced){
 if(tracks<1||tracks>16||!selected.count()||!frames||retainedBytes>clipMemoryLimit||replaced>clipCount||clipCount-replaced+selected.count()>clipLimit)throw std::runtime_error("Invalid print selection or clip capacity");
 for(int i=0;i<16;i++)if(selected.tracks[i]){
  if(i>=tracks||committed[i])throw std::runtime_error("Select uncommitted source tracks only");
  for(int j=0;j<tracks;j++)if(j!=i&&routes[i][j]&&!selected.tracks[j]&&!committed[j])throw std::runtime_error("Arm all live recording destinations fed by a selected source");
 }
 if(frames>(clipMemoryLimit-retainedBytes)/(selected.count()*2*sizeof(float)))throw std::runtime_error("Multitrack print exceeds available clip memory; select fewer tracks or shorten the arrangement");
 return frames*selected.count()*2*sizeof(float);
}
}
