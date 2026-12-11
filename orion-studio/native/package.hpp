#pragma once
#include "rack.hpp"
#include <cstdint>
#include <limits>
namespace orion {
constexpr size_t compositionLimit=16*1024*1024, assetLimit=256*1024*1024, packageLimit=compositionLimit+rackMaxBytes+assetLimit+4096;
struct ProjectPackage {std::string composition;Rack rack;std::vector<std::string> waves;};
inline std::string assetName(size_t i){return "audio-"+std::to_string(i+1)+".wav";}
inline void validatePackage(const ProjectPackage& p){
 validateRack(p.rack);if(p.composition.empty()||p.composition.size()>compositionLimit||p.waves.size()>audioAssetLimit)throw std::runtime_error("Invalid project package");
 std::set<std::string> referenced;forEachAsset(p.rack,[&](const std::string& path){bool found=false;for(size_t i=0;i<p.waves.size();i++)if(path==assetName(i)){found=true;referenced.insert(path);break;}if(!found)throw std::runtime_error("Unknown audio asset");});
 if(referenced.size()!=p.waves.size())throw std::runtime_error("Unreferenced audio asset");
 size_t total=0;for(auto& w:p.waves){if(w.size()<12||w.compare(0,4,"RIFF")||w.compare(8,4,"WAVE")||w.size()>assetLimit-total)throw std::runtime_error("Invalid or oversized WAV asset");total+=w.size();}
}
inline void putU32(std::ostream& out,uint32_t v){for(int i=0;i<4;i++)out.put(char((v>>(i*8))&255));}
inline uint32_t getU32(std::istream& in){uint32_t v=0;for(int i=0;i<4;i++){int c=in.get();if(c==std::char_traits<char>::eof())throw std::runtime_error("Truncated package");v|=uint32_t(c)<<(i*8);}return v;}
inline void putBlob(std::ostream& out,const std::string& data){putU32(out,uint32_t(data.size()));out.write(data.data(),std::streamsize(data.size()));}
inline std::string getBlob(std::istream& in,size_t limit){size_t n=getU32(in);if(n>limit)throw std::runtime_error("Package entry exceeds size limit");std::string data(n,'\0');if(n&&!in.read(data.data(),std::streamsize(n)))throw std::runtime_error("Truncated package entry");return data;}
inline void writePackage(std::ostream& out,const ProjectPackage& p){
 validatePackage(p);auto rack=writeRack(p.rack);out.write("ORIONPK1",8);putBlob(out,p.composition);putBlob(out,rack);putU32(out,uint32_t(p.waves.size()));for(auto& w:p.waves)putBlob(out,w);if(!out)throw std::runtime_error("Package write failed");
}
inline ProjectPackage readPackage(std::istream& in){
 char magic[8];if(!in.read(magic,8)||std::string(magic,8)!="ORIONPK1")throw std::runtime_error("Unknown project package format");
 ProjectPackage p;p.composition=getBlob(in,compositionLimit);p.rack=readRack(getBlob(in,rackMaxBytes));auto count=getU32(in);if(count>audioAssetLimit)throw std::runtime_error("Too many WAV assets");size_t used=0;for(uint32_t i=0;i<count;i++){auto w=getBlob(in,assetLimit-used);used+=w.size();p.waves.push_back(std::move(w));}if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected package data");validatePackage(p);return p;
}
inline void verifyCompositionSnapshot(const Rack& rack,const Session& snapshot,const std::vector<std::string>& ids){
 if(sessionText(rack.session)!=sessionText(snapshot)||ids.size()!=rack.channels.size())throw std::runtime_error("Composition and native arrangement differ; send the composition to native first.");
 for(size_t i=0;i<ids.size();i++)if(ids[i].empty()||ids[i]!=rack.channels[i].id)throw std::runtime_error("Composition and native track identities differ.");
}
}
