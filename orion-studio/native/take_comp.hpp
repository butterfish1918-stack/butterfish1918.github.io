#pragma once
#include "punch.hpp"
#include <map>
namespace orion {
constexpr size_t compPassageLimit=32;
struct CompPassage {size_t donor=0;PunchRange range;};
using TakeMembers=std::map<int,size_t>;
inline TakeMembers takeMembers(const std::vector<ClipSpec>& clips,size_t index){
 if(index>=clips.size()||!clips[index].take)throw std::runtime_error("Select a performance take");
 TakeMembers members;auto& c=clips[index];
 for(size_t i=0;i<clips.size();i++)if(i==index||(!c.batch.empty()&&clips[i].take&&clips[i].batch==c.batch)){
  if(!members.emplace(clips[i].track,i).second)throw std::runtime_error("Duplicate track in take batch");
 }return members;
}
inline bool sameTakeTracks(const TakeMembers& a,const TakeMembers& b){
 if(a.size()!=b.size())return false;auto x=a.begin(),y=b.begin();for(;x!=a.end();++x,++y)if(x->first!=y->first)return false;return true;
}
inline void validateCompRecipe(const std::vector<CompPassage>& recipe,const std::vector<ClipSpec>& clips,size_t base,int steps,double bpm,double rate,uint64_t frames){
 if(recipe.empty()||recipe.size()>compPassageLimit)throw std::runtime_error("Select 1-32 replacement passages");
 auto members=takeMembers(clips,base);uint64_t end=0;
 for(auto& r:recipe){auto donor=takeMembers(clips,r.donor);if(!sameTakeTracks(members,donor)||donor==members)throw std::runtime_error("Donor must be a different take with the same channel membership");
  auto f=punchFrames(r.range,steps,bpm,rate,frames);if(f.first<end)throw std::runtime_error("Passages must be sorted and non-overlapping");end=f.last;}
}
inline bool fullCompTake(const AudioClip& c,double rate,uint64_t frames){
 return c.spec.take&&c.spec.step==0&&c.spec.offset==0&&c.spec.fadeIn==0&&c.spec.fadeOut==0&&c.spec.gain==1&&c.diskRate==rate&&c.diskFrames==frames&&std::abs(c.spec.length-frames/rate)<1e-8;
}
inline void insertCompPassage(std::vector<CompPassage>& recipe,CompPassage p,int steps){
 if(recipe.size()>=compPassageLimit||p.range.firstStep<0||p.range.lastStep<=p.range.firstStep||p.range.lastStep>steps||!std::isfinite(p.range.fade)||p.range.fade<0||p.range.fade>.5)throw std::runtime_error("Invalid replacement passage");
 auto next=recipe;next.push_back(p);std::sort(next.begin(),next.end(),[](auto& a,auto& b){return a.range.firstStep<b.range.firstStep;});
 for(size_t i=1;i<next.size();i++)if(next[i].range.firstStep<next[i-1].range.lastStep)throw std::runtime_error("Replacement passages cannot overlap");recipe.swap(next);
}
}
