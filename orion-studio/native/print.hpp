#pragma once
#include "audio_clip.hpp"
#include <array>
namespace orion {
constexpr size_t printBufferFrames=131072;
struct StreamPrintProgress {
 uint64_t skip=0,written=0,total=0;bool ready=false,failed=false;
 template<class Sink> void capture(const float* l,const float* r,int n,uint64_t frame,Sink&& sink)noexcept{
  if(failed||ready||n<=0)return;if(!total){failed=true;return;}
  auto begin=std::max(frame,skip),end=std::min(frame+uint64_t(n),skip+total);if(end<=begin)return;
  if(begin-skip!=written){failed=true;return;}
  for(auto f=begin;f<end;f++)if(!std::isfinite(l[f-frame])||!std::isfinite(r[f-frame])||std::abs(l[f-frame])>1.f||std::abs(r[f-frame])>1.f){failed=true;return;}
  if(!sink(l+(begin-frame),r+(begin-frame),size_t(end-begin))){failed=true;return;}
  written=end-skip;ready=written==total;
 }
};
inline double streamCaptureFraction(const StreamPrintProgress& p)noexcept{return p.total?std::min(1.,double(p.written)/double(p.total)):0.;}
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
inline uint64_t validateStreamPrint(const PrintSelection& selected,const std::array<bool,16>& committed,const std::array<std::array<bool,16>,16>& routes,int tracks,uint64_t frames,size_t clipCount){
 if(tracks<1||tracks>16||!selected.count()||!frames||frames>uint64_t(192000)*600||clipCount>clipLimit||selected.count()>clipLimit-clipCount)throw std::runtime_error("Invalid streamed print selection or clip capacity");
 for(int i=0;i<16;i++)if(selected.tracks[i]){
  if(i>=tracks||committed[i])throw std::runtime_error("Select uncommitted source tracks only");
  for(int j=0;j<tracks;j++)if(j!=i&&routes[i][j]&&!selected.tracks[j]&&!committed[j])throw std::runtime_error("Arm all live recording destinations fed by a selected source");
 }
 auto streams=selected.count()*(selected.dry?2:1);return streams*(frames*6+4096);
}
inline void validateBatchReamp(const PrintSelection& selected,const std::array<std::string,16>& dryPaths,const std::array<bool,16>& committed,const std::array<std::array<bool,16>,16>& routes,int tracks,uint64_t frames,size_t clips){
 validateStreamPrint(selected,committed,routes,tracks,frames,clips);
 for(int i=0;i<16;i++){if(selected.tracks[i]!=!dryPaths[i].empty())throw std::runtime_error("Every selected channel needs exactly one dry source");
 if(selected.tracks[i])for(int j=0;j<tracks;j++)if(!selected.tracks[j]&&(routes[i][j]||routes[j][i]))throw std::runtime_error("Reamp requires the complete linked recording group");}
}
template<class Read> bool copyStreamReampBlock(float* l,float* r,int n,uint64_t frame,uint64_t total,Read&& read)noexcept{
 for(int i=0;i<n;i++){auto f=frame+uint64_t(i);l[i]=r[i]=0.f;if(f<total&&(!read(f,l[i],r[i])||!std::isfinite(l[i])||!std::isfinite(r[i])||std::abs(l[i])>1.f||std::abs(r[i])>1.f))return false;}return true;
}
struct RecordingDeskSettings {PrintSelection selection;bool review=true,countIn=true;};
inline PrintSelection armLinkedDestinations(PrintSelection selected,const std::array<bool,16>& committed,const std::array<std::array<bool,16>,16>& routes,int tracks,const std::vector<ClipSpec>& clips){
 if(tracks<1||tracks>16)throw std::runtime_error("Invalid recording desk tracks");
 for(int i=0;i<16;i++)if(i>=tracks||committed[i])selected.tracks[i]=false;
 for(int pass=0;pass<tracks;pass++){
  for(int i=0;i<tracks;i++)if(selected.tracks[i])for(int j=0;j<tracks;j++)if(routes[i][j]&&!committed[j])selected.tracks[j]=true;
  for(auto& c:clips)if(c.take&&c.active&&!c.batch.empty()&&c.track>=0&&c.track<tracks&&selected.tracks[c.track])for(auto& peer:clips)if(peer.take&&peer.active&&peer.batch==c.batch&&peer.track>=0&&peer.track<tracks&&!committed[peer.track])selected.tracks[peer.track]=true;
 }
 return selected;
}
inline void validatePrintBatch(const PrintSelection& selection,const std::vector<ClipSpec>& clips){
 for(auto& c:clips)if(c.take&&c.active&&c.track>=0&&c.track<16&&selection.tracks[c.track]&&!c.batch.empty())for(auto& peer:clips)if(peer.take&&peer.active&&peer.batch==c.batch&&peer.track>=0&&peer.track<16&&!selection.tracks[peer.track])throw std::runtime_error("Arm all channels of the active synchronized take batch.");
}
inline void prepareTakeSelection(std::vector<AudioClip>& clips,const PrintSelection& selected,bool review){
 if(review)return;
 for(auto& c:clips)if(c.spec.take&&selected.tracks.at(size_t(c.spec.track))){c.spec.active=false;c.archive();}
}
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
