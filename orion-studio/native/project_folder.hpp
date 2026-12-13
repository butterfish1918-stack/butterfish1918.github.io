#pragma once
#include "package.hpp"
#include "generation_equipment.hpp"
#include <fstream>
#include <filesystem>
namespace orion {
constexpr uint64_t folderAssetLimit=1024ull*1024*1024;
constexpr size_t folderManifestLimit=compositionLimit+rackMaxBytes+32;
struct AssetFingerprint {
 uint64_t bytes=0,hash=14695981039346656037ull;
 std::string name()const{std::ostringstream o;o.imbue(std::locale::classic());o<<"audio-"<<std::hex<<std::setfill('0')<<std::setw(16)<<hash<<"-"<<std::dec<<bytes<<".wav";return o.str();}
};
inline bool validAssetName(const std::string& n){
 if(n.size()<28||n.size()>40||n.compare(0,6,"audio-")||n[22]!='-'||n.compare(n.size()-4,4,".wav"))return false;
 for(size_t i=6;i<22;i++)if(!((n[i]>='0'&&n[i]<='9')||(n[i]>='a'&&n[i]<='f')))return false;
 uint64_t size=0;for(size_t i=23;i<n.size()-4;i++){if(n[i]<'0'||n[i]>'9')return false;size=size*10+uint64_t(n[i]-'0');if(size>folderAssetLimit)return false;}return size>=12;
}
// Stream bounded chunks, optionally copying while hashing; no full-asset allocation.
inline AssetFingerprint fingerprintWave(std::istream& in,std::ostream* copy=nullptr){
 AssetFingerprint f;std::array<char,65536> buf{};bool first=true;
 while(in){in.read(buf.data(),std::streamsize(buf.size()));auto n=in.gcount();if(!n)break;
  if(first){if(n<12||std::string(buf.data(),4)!="RIFF"||std::string(buf.data()+8,4)!="WAVE")throw std::runtime_error("Invalid WAV header");first=false;}
  if(uint64_t(n)>folderAssetLimit-f.bytes)throw std::runtime_error("WAV exceeds directory asset limit");
  for(std::streamsize i=0;i<n;i++){f.hash^=static_cast<unsigned char>(buf[size_t(i)]);f.hash*=1099511628211ull;}f.bytes+=uint64_t(n);
  if(copy){copy->write(buf.data(),n);if(!*copy)throw std::runtime_error("Asset copy failed");}
 }
 if(first||in.bad()||!in.eof())throw std::runtime_error("Asset read failed");return f;
}
inline AssetFingerprint inspectWave(const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("Missing or unreadable WAV asset");return fingerprintWave(in);}
inline bool equalAssets(const std::filesystem::path& a,const std::filesystem::path& b){
 if(std::filesystem::equivalent(a,b))return true;
 std::ifstream x(a,std::ios::binary),y(b,std::ios::binary);if(!x||!y)throw std::runtime_error("Cannot compare existing asset");
 std::array<char,65536> l{},r{};while(x&&y){x.read(l.data(),l.size());y.read(r.data(),r.size());if(x.gcount()!=y.gcount()||!std::equal(l.begin(),l.begin()+x.gcount(),r.begin()))return false;}return x.eof()&&y.eof()&&!x.bad()&&!y.bad();
}
inline std::string equipmentAssetName(const AssetFingerprint& f){auto n=f.name();return "equipment-"+n.substr(6,n.size()-10)+".orion-equipment";}
inline bool validEquipmentAssetName(const std::string& n){
 const std::string prefix="equipment-",suffix=".orion-equipment";
 if(n.size()<=prefix.size()+suffix.size()||n.compare(0,prefix.size(),prefix)||n.compare(n.size()-suffix.size(),suffix.size(),suffix))return false;
 return validAssetName("audio-"+n.substr(prefix.size(),n.size()-prefix.size()-suffix.size())+".wav");
}
inline AssetFingerprint fingerprintEquipment(const std::string& data){
 if(data.size()>rackMaxBytes)throw std::runtime_error("Equipment asset exceeds limit");readGenerationEquipment(data);
 AssetFingerprint f;f.bytes=data.size();for(unsigned char c:data){f.hash^=c;f.hash*=1099511628211ull;}return f;
}
inline std::string loadEquipmentAsset(const std::filesystem::path& p){
 if(!std::filesystem::is_regular_file(p)||std::filesystem::file_size(p)>rackMaxBytes)throw std::runtime_error("Missing or oversized equipment asset");
 std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("Equipment asset unreadable");
 std::string data(size_t(std::filesystem::file_size(p)),'\0');if(!in.read(data.data(),std::streamsize(data.size()))||in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Equipment asset changed while reading");
 return data;
}
inline std::filesystem::path resolveManagedEquipment(const std::filesystem::path& dir,const std::string& name){
 if(!validEquipmentAssetName(name)||std::filesystem::is_symlink(dir)||!std::filesystem::is_directory(dir))throw std::runtime_error("Invalid managed equipment directory or name");
 auto p=dir/std::filesystem::u8path(name);if(std::filesystem::is_symlink(p)||!std::filesystem::is_regular_file(p)||std::filesystem::canonical(p).parent_path()!=std::filesystem::canonical(dir))throw std::runtime_error("Missing or unsafe managed equipment asset");
 if(equipmentAssetName(fingerprintEquipment(loadEquipmentAsset(p)))!=name)throw std::runtime_error("Managed equipment changed or corrupted: "+name);return p;
}
struct FolderManifest {std::string composition;Rack rack;bool legacyEquipmentRefs=false;};
inline void validateFolderManifest(const FolderManifest& p,bool allowLegacy=false){
 validateRack(p.rack);if(p.composition.empty()||p.composition.size()>compositionLimit)throw std::runtime_error("Invalid folder composition");
 forEachAsset(p.rack,[](const std::string& path){if(!validAssetName(path))throw std::runtime_error("Invalid managed audio asset name");});
 if(!allowLegacy)for(auto& n:p.rack.generationHistory.nodes)if(!n.equipmentPath.empty()&&!validEquipmentAssetName(n.equipmentPath))throw std::runtime_error("Invalid managed equipment asset name");
}
inline void writeFolderManifest(std::ostream& out,const FolderManifest& p){
 validateFolderManifest(p);out.write("ORIONFD2",8);putBlob(out,p.composition);putBlob(out,writeRack(p.rack));if(!out)throw std::runtime_error("Session manifest write failed");
}
inline FolderManifest readFolderManifest(std::istream& in){
 char magic[8];if(!in.read(magic,8)||(std::string(magic,8)!="ORIONFD1"&&std::string(magic,8)!="ORIONFD2"))throw std::runtime_error("Unknown session manifest format");
 FolderManifest p;p.composition=getBlob(in,compositionLimit);p.rack=readRack(getBlob(in,rackMaxBytes));if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected session manifest data");p.legacyEquipmentRefs=std::string(magic,8)=="ORIONFD1";validateFolderManifest(p,p.legacyEquipmentRefs);return p;
}
inline std::filesystem::path resolveManagedAsset(const std::filesystem::path& dir,const std::string& name){
 if(!validAssetName(name)||std::filesystem::is_symlink(dir)||!std::filesystem::is_directory(dir))throw std::runtime_error("Invalid managed asset directory or name");
 auto p=dir/std::filesystem::u8path(name);if(std::filesystem::is_symlink(p)||!std::filesystem::is_regular_file(p)||std::filesystem::canonical(p).parent_path()!=std::filesystem::canonical(dir))throw std::runtime_error("Missing or unsafe managed asset");
 if(inspectWave(p).name()!=name)throw std::runtime_error("Managed WAV changed or corrupted: "+name);return p;
}
struct FolderAssetInspection {
 std::map<std::string,std::string> resolved;
 std::vector<std::string> failures;
 size_t recovered=0;
};
inline FolderAssetInspection inspectFolderAssets(const FolderManifest& manifest,const std::filesystem::path& primary,const std::filesystem::path& alternate={}){
 validateFolderManifest(manifest,manifest.legacyEquipmentRefs);FolderAssetInspection result;std::set<std::string> seen;
 auto inspect=[&](const std::string& name,bool equipment){
  if(!seen.insert(name).second)return;
  if(equipment&&manifest.legacyEquipmentRefs&&!validEquipmentAssetName(name)){
   try{auto path=std::filesystem::u8path(name);if(!path.is_absolute())throw std::runtime_error("Legacy reference is not absolute");readGenerationEquipment(loadEquipmentAsset(path));result.resolved.emplace(name,path.u8string());}
   catch(const std::exception& e){result.failures.push_back("Legacy equipment (no stored fingerprint): "+name+" / "+e.what());}return;
  }
  auto resolve=[&](const std::filesystem::path& dir){return equipment?resolveManagedEquipment(dir,name):resolveManagedAsset(dir,name);};
  try{result.resolved.emplace(name,std::filesystem::absolute(resolve(primary)).u8string());return;}catch(const std::exception& e){
   std::string why=e.what();
   if(!alternate.empty()){try{result.resolved.emplace(name,std::filesystem::absolute(resolve(alternate)).u8string());++result.recovered;return;}catch(const std::exception& other){why+=" / alternate: ";why+=other.what();}}
   result.failures.push_back(std::string(equipment?"Equipment: ":"WAV: ")+name+" / "+why);
  }
 };
 forEachAsset(manifest.rack,[&](const std::string& name){inspect(name,false);});
 for(auto& n:manifest.rack.generationHistory.nodes)if(!n.equipmentPath.empty())inspect(n.equipmentPath,true);
 return result;
}
inline FolderManifest restoreFolderReferences(FolderManifest manifest,const FolderAssetInspection& inspection){
 if(!inspection.failures.empty())throw std::runtime_error("Unresolved project assets; original manifest retained");
 auto replace=[&](std::string& name){auto it=inspection.resolved.find(name);if(it==inspection.resolved.end())throw std::runtime_error("Missing verified asset mapping");name=it->second;};
 forEachAsset(manifest.rack,replace);for(auto& n:manifest.rack.generationHistory.nodes)if(!n.equipmentPath.empty())replace(n.equipmentPath);
 validateRack(manifest.rack);return manifest;
}
inline std::string folderAssetReport(const FolderAssetInspection& report){
 std::ostringstream o;o<<report.resolved.size()<<" unique assets verified; "<<report.recovered<<" recovered from alternate folder; "<<report.failures.size()<<" unresolved.\n";
 for(auto& failure:report.failures)o<<failure<<"\n";return o.str();
}
}
