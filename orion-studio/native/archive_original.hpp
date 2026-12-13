#pragma once
#include "project_folder.hpp"
#include <cmath>
namespace orion {
constexpr size_t archiveCatalogueLimit=256,archiveManifestLimit=8192;
struct ArchiveOriginal {
 std::string title,source,date,asset;
 uint32_t rate=0,channels=0,bits=0;uint64_t frames=0;
};
inline void validateArchiveOriginal(const ArchiveOriginal& a){
 auto text=[](const std::string& s,size_t max){return !s.empty()&&s.size()<=max&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;});};
 if(!text(a.title,1024)||!text(a.source,1024)||!text(a.date,128)||!validAssetName(a.asset)||a.rate<8000||a.rate>384000||a.channels<1||a.channels>2||(a.bits!=16&&a.bits!=24&&a.bits!=32)||!a.frames||a.frames>folderAssetLimit/(a.channels*(a.bits/8)))throw std::runtime_error("Invalid original archive metadata");
}
inline std::string writeArchiveOriginal(const ArchiveOriginal& a){
 validateArchiveOriginal(a);std::ostringstream out;out.imbue(std::locale::classic());out<<"ORION_ORIGINAL 1\n"<<std::quoted(a.title)<<' '<<std::quoted(a.source)<<' '<<std::quoted(a.date)<<' '<<std::quoted(a.asset)<<' '<<a.rate<<' '<<a.channels<<' '<<a.bits<<' '<<a.frames<<"\n";return out.str();
}
inline ArchiveOriginal readArchiveOriginal(const std::string& bytes){
 if(bytes.size()>archiveManifestLimit)throw std::runtime_error("Archive manifest exceeds limit");
 std::istringstream in(bytes);in.imbue(std::locale::classic());std::string magic,extra;int v=0;ArchiveOriginal a;
 if(!(in>>magic>>v)||magic!="ORION_ORIGINAL"||v!=1||!(in>>std::quoted(a.title)>>std::quoted(a.source)>>std::quoted(a.date)>>std::quoted(a.asset)>>a.rate>>a.channels>>a.bits>>a.frames)||(in>>extra))throw std::runtime_error("Invalid original manifest");
 validateArchiveOriginal(a);return a;
}
inline std::filesystem::path verifyArchiveOriginal(const std::filesystem::path& dir,const ArchiveOriginal& a){validateArchiveOriginal(a);return resolveManagedAsset(dir,a.asset);}
}
