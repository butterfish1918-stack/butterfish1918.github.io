#pragma once
#include "rack.hpp"
#include "generation_equipment.hpp"
#include <cstdint>
#include <limits>
namespace orion {
constexpr size_t compositionLimit=16*1024*1024, assetLimit=256*1024*1024, packageLimit=compositionLimit+rackMaxBytes+assetLimit+4096;
struct ProjectPackage {std::string composition;Rack rack;std::vector<std::string> waves,equipment;};
inline std::string assetName(size_t i){return "audio-"+std::to_string(i+1)+".wav";}
inline std::string packageEquipmentName(size_t i){return "equipment-"+std::to_string(i+1)+".orion-equipment";}
inline void validatePackage(const ProjectPackage& p,bool allowLegacyEquipment=false){
 validateRack(p.rack);if(p.composition.empty()||p.composition.size()>compositionLimit||p.waves.size()>audioAssetLimit)throw std::runtime_error("Invalid project package");
 std::set<std::string> referenced;forEachAsset(p.rack,[&](const std::string& path){bool found=false;for(size_t i=0;i<p.waves.size();i++)if(path==assetName(i)){found=true;referenced.insert(path);break;}if(!found)throw std::runtime_error("Unknown audio asset");});
 if(referenced.size()!=p.waves.size())throw std::runtime_error("Unreferenced audio asset");
 size_t total=0;for(auto& w:p.waves){if(w.size()<12||w.compare(0,4,"RIFF")||w.compare(8,4,"WAVE")||w.size()>assetLimit-total)throw std::runtime_error("Invalid or oversized WAV asset");total+=w.size();}
 if(p.equipment.size()>generationHistoryLimit)throw std::runtime_error("Too many equipment assets");
 std::set<std::string> equipmentRefs;
 for(auto& n:p.rack.generationHistory.nodes)if(!n.equipmentPath.empty()){
  bool found=false;for(size_t i=0;i<p.equipment.size();i++)if(n.equipmentPath==packageEquipmentName(i)){found=true;equipmentRefs.insert(n.equipmentPath);break;}
  if(!found&&!allowLegacyEquipment)throw std::runtime_error("Unknown equipment asset");
 }
 if(equipmentRefs.size()!=p.equipment.size())throw std::runtime_error("Unreferenced equipment asset");
 for(auto& e:p.equipment){if(e.empty()||e.size()>rackMaxBytes||e.size()>assetLimit-total)throw std::runtime_error("Invalid or oversized equipment asset");readGenerationEquipment(e);total+=e.size();}
}
inline void putU32(std::ostream& out,uint32_t v){for(int i=0;i<4;i++)out.put(char((v>>(i*8))&255));}
inline uint32_t getU32(std::istream& in){uint32_t v=0;for(int i=0;i<4;i++){int c=in.get();if(c==std::char_traits<char>::eof())throw std::runtime_error("Truncated package");v|=uint32_t(c)<<(i*8);}return v;}
inline void putBlob(std::ostream& out,const std::string& data){putU32(out,uint32_t(data.size()));out.write(data.data(),std::streamsize(data.size()));}
inline std::string getBlob(std::istream& in,size_t limit){size_t n=getU32(in);if(n>limit)throw std::runtime_error("Package entry exceeds size limit");std::string data(n,'\0');if(n&&!in.read(data.data(),std::streamsize(n)))throw std::runtime_error("Truncated package entry");return data;}
// FNV-1a detects accidental corruption, not malicious tampering.
inline uint64_t packageAssetHash(const std::string& bytes){uint64_t h=14695981039346656037ull;for(unsigned char c:bytes){h^=c;h*=1099511628211ull;}return h;}
inline void putCheckedAsset(std::ostream& out,const std::string& data){putBlob(out,data);auto h=packageAssetHash(data);putU32(out,uint32_t(h));putU32(out,uint32_t(h>>32));}
inline std::string getCheckedAsset(std::istream& in,size_t limit){auto data=getBlob(in,limit);uint64_t low=getU32(in),high=getU32(in);if(packageAssetHash(data)!=(low|(high<<32)))throw std::runtime_error("Project asset integrity check failed");return data;}
inline void writePackage(std::ostream& out,const ProjectPackage& p){
 validatePackage(p);auto rack=writeRack(p.rack);out.write("ORIONPK2",8);putBlob(out,p.composition);putBlob(out,rack);putU32(out,uint32_t(p.waves.size()));for(auto& w:p.waves)putCheckedAsset(out,w);putU32(out,uint32_t(p.equipment.size()));for(auto& e:p.equipment)putCheckedAsset(out,e);if(!out)throw std::runtime_error("Package write failed");
}
inline ProjectPackage readPackage(std::istream& in){
 char magic[8];if(!in.read(magic,8))throw std::runtime_error("Unknown project package format");auto version=std::string(magic,8);if(version!="ORIONPK1"&&version!="ORIONPK2")throw std::runtime_error("Unknown project package format");bool legacy=version=="ORIONPK1";
 ProjectPackage p;p.composition=getBlob(in,compositionLimit);p.rack=readRack(getBlob(in,rackMaxBytes));auto count=getU32(in);if(count>audioAssetLimit)throw std::runtime_error("Too many WAV assets");size_t used=0;for(uint32_t i=0;i<count;i++){auto w=legacy?getBlob(in,assetLimit-used):getCheckedAsset(in,assetLimit-used);used+=w.size();p.waves.push_back(std::move(w));}
 if(!legacy){auto equipmentCount=getU32(in);if(equipmentCount>generationHistoryLimit)throw std::runtime_error("Too many equipment assets");for(uint32_t i=0;i<equipmentCount;i++){auto e=getCheckedAsset(in,std::min(rackMaxBytes,assetLimit-used));used+=e.size();p.equipment.push_back(std::move(e));}}
 if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected package data");validatePackage(p,legacy);return p;
}
inline void verifyPackageReadback(std::istream& in,const ProjectPackage& expected){
 auto checked=readPackage(in);
 if(checked.composition!=expected.composition||writeRack(checked.rack)!=writeRack(expected.rack)||checked.waves!=expected.waves||checked.equipment!=expected.equipment)throw std::runtime_error("Project package readback differs from saved snapshot");
}
inline void verifyCompositionSnapshot(const Rack& rack,const Session& snapshot,const std::vector<std::string>& ids){
 if(sessionText(rack.session)!=sessionText(snapshot)||ids.size()!=rack.channels.size())throw std::runtime_error("Composition and native arrangement differ; send the composition to native first.");
 for(size_t i=0;i<ids.size();i++)if(ids[i].empty()||ids[i]!=rack.channels[i].id)throw std::runtime_error("Composition and native track identities differ.");
}
}
