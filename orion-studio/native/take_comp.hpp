#pragma once
#include "punch.hpp"
#include <map>
#include <iomanip>
#include <sstream>
#include <locale>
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
inline bool compatibleCompDonor(const std::vector<ClipSpec>& clips,size_t base,size_t donor){
 auto a=takeMembers(clips,base),b=takeMembers(clips,donor);return a!=b&&sameTakeTracks(a,b);
}
inline void validateCompRange(PunchRange range,int steps,double bpm);
inline void validateCompRecipe(const std::vector<CompPassage>& recipe,const std::vector<ClipSpec>& clips,size_t base,int steps,double bpm,double rate,uint64_t frames){
 if(recipe.empty()||recipe.size()>compPassageLimit)throw std::runtime_error("Select 1-32 replacement passages");
 auto members=takeMembers(clips,base);uint64_t end=0;
 for(auto& r:recipe){validateCompRange(r.range,steps,bpm);auto donor=takeMembers(clips,r.donor);if(!sameTakeTracks(members,donor)||donor==members)throw std::runtime_error("Donor must be a different take with the same channel membership");
  auto f=punchFrames(r.range,steps,bpm,rate,frames);auto requestedEnd=uint64_t(std::llround(r.range.lastStep*15./bpm*rate));if(requestedEnd>frames&&!(r.range.lastStep==steps&&requestedEnd-frames==1))throw std::runtime_error("Comp passage exceeds source duration");if(f.first<end)throw std::runtime_error("Passages must be sorted and non-overlapping");end=f.last;}
}
inline const std::string& compSourcePath(const ClipSpec& c,bool dry){
 if(!c.take)throw std::runtime_error("Not a performance take");
 if(dry&&(c.dryPath.empty()||c.dryPath==c.path))throw std::runtime_error("Separate dry archive required for every source take");
 return dry?c.dryPath:c.path;
}
inline void validateDryComp(const std::vector<ClipSpec>& clips,size_t base,const std::vector<CompPassage>& recipe){
 auto validate=[&](size_t i){for(auto& m:takeMembers(clips,i))compSourcePath(clips.at(m.second),true);};
 validate(base);for(auto& p:recipe)validate(p.donor);
}
struct CompDocument {size_t base=0;std::vector<CompPassage> passages;bool dry=false;};
inline size_t resolveCompSource(const std::vector<ClipSpec>& clips,int track,const std::string& path){
 size_t found=clips.size();for(size_t i=0;i<clips.size();i++)if(clips[i].take&&clips[i].track==track&&clips[i].path==path){if(found!=clips.size())throw std::runtime_error("Ambiguous comp source");found=i;}
 if(found==clips.size())throw std::runtime_error("Recipe source is not present in this session");return found;
}
inline std::string writeCompDocument(const CompDocument& doc,const std::vector<ClipSpec>& clips,int steps,double bpm){
 if(doc.base>=clips.size()||doc.passages.empty()||doc.passages.size()>compPassageLimit)throw std::runtime_error("Invalid comp recipe");
 if(doc.dry)validateDryComp(clips,doc.base,doc.passages);
 std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17)<<"ORION_COMP 2 "<<steps<<' '<<bpm<<' '<<doc.passages.size()<<' '<<int(doc.dry)<<'\n';
 auto source=[&](size_t i){auto& c=clips.at(i);if(!c.take||c.path.empty()||c.path.size()>4096)throw std::runtime_error("Invalid recipe source");out<<c.track<<' '<<std::quoted(c.path)<<' ';};
 source(doc.base);out<<'\n';int prev=0;for(auto& p:doc.passages){validateCompRange(p.range,steps,bpm);if(p.range.firstStep<prev||!compatibleCompDonor(clips,doc.base,p.donor))throw std::runtime_error("Invalid comp passage");source(p.donor);out<<p.range.firstStep<<' '<<p.range.lastStep<<' '<<p.range.fade<<'\n';prev=p.range.lastStep;}return out.str();
}
inline CompDocument readCompDocument(const std::string& bytes,const std::vector<ClipSpec>& clips,int steps,double bpm){
 if(bytes.size()>1024*1024)throw std::runtime_error("Comp recipe too large");std::istringstream in(bytes);in.imbue(std::locale::classic());std::string magic,path,extra;int version=0,nsteps=0;double tempo=0;size_t n=0;
 if(!(in>>magic>>version>>nsteps>>tempo>>n)||magic!="ORION_COMP"||(version!=1&&version!=2)||nsteps!=steps||tempo!=bpm||n<1||n>compPassageLimit)throw std::runtime_error("Recipe timing or format does not match");
 auto source=[&](){int track=-1;if(!(in>>track>>std::quoted(path))||path.empty()||path.size()>4096)throw std::runtime_error("Invalid recipe source");return resolveCompSource(clips,track,path);};
 CompDocument doc;if(version==2){int dry=0;if(!(in>>dry)||(dry!=0&&dry!=1))throw std::runtime_error("Invalid dry comp option");doc.dry=dry!=0;}doc.base=source();for(size_t i=0;i<n;i++){CompPassage p;p.donor=source();if(!(in>>p.range.firstStep>>p.range.lastStep>>p.range.fade))throw std::runtime_error("Invalid recipe passage");doc.passages.push_back(p);}
 if(in>>extra)throw std::runtime_error("Unexpected recipe data");writeCompDocument(doc,clips,steps,bpm);return doc;
}
inline bool fullCompTake(const AudioClip& c,double rate,uint64_t frames){
 return std::isfinite(rate)&&rate>=8000&&rate<=192000&&frames>0&&c.spec.take&&c.spec.step==0&&c.spec.offset==0&&c.spec.fadeIn==0&&c.spec.fadeOut==0&&c.spec.gain==1&&c.diskRate==rate&&c.diskFrames==frames&&std::abs(c.spec.length-frames/rate)<1e-8;
}
inline void validateCompRange(PunchRange range,int steps,double bpm){
 if(range.firstStep<0||range.lastStep<=range.firstStep||range.lastStep>steps||!std::isfinite(bpm)||bpm<30||bpm>300||!std::isfinite(range.fade)||range.fade<0||range.fade>.5||2*range.fade>(range.lastStep-range.firstStep)*15./bpm+1e-8)throw std::runtime_error("Invalid passage or crossfade too long");
}
inline int compCoverage(const std::vector<CompPassage>& recipe,int steps){
 int covered=0,end=0;for(auto& p:recipe){if(p.range.firstStep<end||p.range.lastStep<=p.range.firstStep||p.range.lastStep>steps)throw std::runtime_error("Invalid comp coverage");covered+=p.range.lastStep-p.range.firstStep;end=p.range.lastStep;}return covered;
}
inline void insertCompPassage(std::vector<CompPassage>& recipe,CompPassage p,int steps){
 if(recipe.size()>=compPassageLimit||p.range.firstStep<0||p.range.lastStep<=p.range.firstStep||p.range.lastStep>steps||!std::isfinite(p.range.fade)||p.range.fade<0||p.range.fade>.5)throw std::runtime_error("Invalid replacement passage");
 auto next=recipe;next.push_back(p);std::sort(next.begin(),next.end(),[](auto& a,auto& b){return a.range.firstStep<b.range.firstStep;});
 for(size_t i=1;i<next.size();i++)if(next[i].range.firstStep<next[i-1].range.lastStep)throw std::runtime_error("Replacement passages cannot overlap");recipe.swap(next);
}
inline void replaceCompPassage(std::vector<CompPassage>& recipe,size_t index,CompPassage p,int steps,double bpm){if(index>=recipe.size())throw std::runtime_error("Select a replacement passage");validateCompRange(p.range,steps,bpm);auto next=recipe;next.erase(next.begin()+index);insertCompPassage(next,p,steps);recipe.swap(next);}
}
