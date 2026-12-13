#pragma once
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
namespace orion {
constexpr size_t libraryLimit=2048,libraryFileLimit=16*1024*1024;
enum class PluginResult {Unknown,Pending,Ready,Failed,Quarantined};
struct LibraryEntry {std::string path,name,date,detail;int type=-1;bool favourite=false;PluginResult result=PluginResult::Unknown;};
struct PluginLibrary {
 std::vector<LibraryEntry> entries;
 LibraryEntry* find(const std::string& path){for(auto& e:entries)if(e.path==path)return &e;return nullptr;}
 const LibraryEntry* find(const std::string& path)const{for(auto& e:entries)if(e.path==path)return &e;return nullptr;}
 LibraryEntry& ensure(const std::string& path){if(auto* e=find(path))return *e;if(entries.size()>=libraryLimit)throw std::runtime_error("Plugin library full");LibraryEntry e;e.path=path;entries.push_back(std::move(e));return entries.back();}
 bool blocked(const std::string& path)const{auto* e=find(path);return e&&(e->result==PluginResult::Pending||e->result==PluginResult::Failed||e->result==PluginResult::Quarantined);}
 void begin(const std::string& path,const std::string& date){if(blocked(path))throw std::runtime_error("Plugin quarantined; explicitly allow retry in library");auto& e=ensure(path);e.date=date;e.detail="Loading interrupted if this marker survives";e.result=PluginResult::Pending;}
 void finish(const std::string& path,PluginResult result,std::string detail){auto& e=ensure(path);e.result=result;e.detail=detail.substr(0,1024);}
 bool recover(){bool changed=false;for(auto& e:entries)if(e.result==PluginResult::Pending){e.result=PluginResult::Quarantined;e.detail="Previous discovery or loading attempt did not finish";changed=true;}return changed;}
 void retry(const std::string& path){auto* e=find(path);if(!e)throw std::runtime_error("Unknown plugin");e->result=PluginResult::Unknown;e->detail="Retry explicitly allowed";}
};
// Candidates are hints from previous successful loads, not identity verification.
inline std::vector<std::string> relocationCandidates(const PluginLibrary& lib,const std::string& original,const std::string& name,bool instrument){
 std::vector<std::string> out;if(name.empty()||lib.blocked(original))return out;
 auto basename=std::filesystem::u8path(original).filename();
 for(auto& e:lib.entries)if(e.path!=original&&e.result==PluginResult::Ready&&e.name==name&&e.type==(instrument?1:0)&&std::filesystem::u8path(e.path).filename()==basename)out.push_back(e.path);
 return out;
}
inline void validateLibrary(const PluginLibrary& lib){
 if(lib.entries.size()>libraryLimit)throw std::runtime_error("Too many library entries");std::set<std::string> paths;
 for(auto& e:lib.entries){if(e.path.empty()||e.path.size()>4096||!std::filesystem::u8path(e.path).is_absolute()||!paths.insert(e.path).second||e.name.size()>512||e.date.size()>128||e.detail.size()>1024||e.type< -1||e.type>1||int(e.result)<0||int(e.result)>4)throw std::runtime_error("Invalid plugin library entry");}
}
inline void writeLibrary(std::ostream& out,const PluginLibrary& lib){validateLibrary(lib);out<<"ORION_LIBRARY 1 "<<lib.entries.size()<<'\n';for(auto& e:lib.entries)out<<std::quoted(e.path)<<' '<<std::quoted(e.name)<<' '<<e.type<<' '<<int(e.favourite)<<' '<<int(e.result)<<' '<<std::quoted(e.date)<<' '<<std::quoted(e.detail)<<'\n';if(!out)throw std::runtime_error("Plugin library write failed");}
inline PluginLibrary readLibrary(std::istream& in){PluginLibrary lib;std::string magic,extra;int version=0;size_t n=0;if(!(in>>magic>>version>>n)||magic!="ORION_LIBRARY"||version!=1||n>libraryLimit)throw std::runtime_error("Invalid plugin library header");for(size_t i=0;i<n;i++){LibraryEntry e;int favourite=0,result=0;if(!(in>>std::quoted(e.path)>>std::quoted(e.name)>>e.type>>favourite>>result>>std::quoted(e.date)>>std::quoted(e.detail))||(favourite!=0&&favourite!=1)||result<0||result>4)throw std::runtime_error("Invalid library record");e.favourite=favourite!=0;e.result=PluginResult(result);lib.entries.push_back(std::move(e));}if(in>>extra)throw std::runtime_error("Unexpected library data");validateLibrary(lib);return lib;}
}
