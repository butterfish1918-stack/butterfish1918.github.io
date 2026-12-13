#pragma once
#include "tape_sheet.hpp"
#include "take_comp.hpp"
#include <set>
namespace orion {
inline std::vector<size_t> bounceTakeIndices(const TapeSheet& sheet,size_t channels,const std::vector<int>& positions,int destination,const std::vector<AudioClip>& clips,double rate,uint64_t frames){
 auto sources=tapeBounceSources(sheet,channels,positions,destination);
 std::vector<size_t> result;std::set<std::string> paths;
 for(auto track:sources){
  size_t found=clips.size();
  for(size_t i=0;i<clips.size();i++)if(clips[i].spec.take&&clips[i].spec.active&&clips[i].spec.track==int(track)){
   if(found!=clips.size())throw std::runtime_error("Multiple active takes on a bounce source channel");
   found=i;
  }
  if(found==clips.size()||!fullCompTake(clips[found],rate,frames))throw std::runtime_error("Bounce requires one active, untrimmed full-length take per source at the same sample rate");
  if(!paths.insert(clips[found].spec.path).second)throw std::runtime_error("Duplicate bounce WAV source");
  result.push_back(found);
 }
 return result;
}
inline void addBounceBlock(float* l,float* r,const float* a,const float* b,int n,size_t sources,bool mono){
 if(sources<2||sources>16||n<0)throw std::runtime_error("Invalid bounce block");
 const float gain=1.f/float(sources);
 for(int i=0;i<n;i++){
  if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i])>1.f||std::abs(b[i])>1.f)throw std::runtime_error("Invalid bounce source sample");
  if(mono){float m=(a[i]+b[i])*.5f*gain;l[i]+=m;r[i]+=m;}else{l[i]+=a[i]*gain;r[i]+=b[i]*gain;}
 }
}
inline std::string bounceManifest(const std::vector<AudioClip>& clips,const std::vector<size_t>& indices,const TapeSheet& sheet,int dest,double rate,uint64_t frames,bool mono){
 std::ostringstream s;s.imbue(std::locale::classic());
 s<<"ORION_BOUNCE 1\n"<<"Destination tape position "<<dest<<" / "<<sheet.capacity<<"\n"<<rate<<" Hz / "<<frames<<" frames\n"<<(mono?"Dual mono":"Stereo")<<" / equal-weight average / 24-bit PCM / no added processing\n";
 for(auto i:indices){auto& c=clips.at(i).spec;s<<"Source channel "<<c.track+1<<" / tape "<<sheet.allocation.at(size_t(c.track))<<" / "<<std::quoted(c.path)<<" / provenance "<<std::quoted(c.provenance)<<"\n";}
 return s.str();
}
}
