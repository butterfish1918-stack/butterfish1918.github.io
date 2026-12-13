#pragma once
#include "plugin_library.hpp"
namespace orion {
// Keep the previous journal as evidence; acknowledgement never erases it.
inline void archivePluginCrashJournal(const std::filesystem::path& source,const std::filesystem::path& destination){
 namespace fs=std::filesystem;
 if(source==destination||source.parent_path()!=destination.parent_path()||fs::is_symlink(source)||!fs::is_regular_file(source))throw std::runtime_error("Unsafe or missing recovery journal; inspect it before retry");
 if(fs::exists(destination)||fs::is_symlink(destination))throw std::runtime_error("Recovery archive already exists; journal retained");
 std::error_code error;fs::rename(source,destination,error);
 if(error)throw std::runtime_error("Cannot archive recovery journal: "+error.message()+" ("+source.u8string()+")");
}
struct PluginCrashJournal{
 std::set<std::string> candidates;
 void add(const std::string& path){if(path.empty()||path.size()>4096||!std::filesystem::u8path(path).is_absolute()||std::any_of(path.begin(),path.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Invalid plugin crash journal path");if(candidates.size()>=libraryLimit&&!candidates.count(path))throw std::runtime_error("Plugin crash journal full");candidates.insert(path);}
};
inline std::string writePluginCrashJournal(const PluginCrashJournal& j){if(j.candidates.empty()||j.candidates.size()>libraryLimit)throw std::runtime_error("Invalid crash journal size");std::ostringstream out;out<<"ORION_PLUGIN_SESSION 1 "<<j.candidates.size()<<"\n";for(auto& path:j.candidates){PluginCrashJournal check;check.add(path);out<<std::quoted(path)<<"\n";}return out.str();}
inline PluginCrashJournal readPluginCrashJournal(const std::string& bytes){if(bytes.size()>libraryFileLimit)throw std::runtime_error("Crash journal too large");std::istringstream in(bytes);std::string tag,path,extra;int ver=0;size_t n=0;PluginCrashJournal j;if(!(in>>tag>>ver>>n)||tag!="ORION_PLUGIN_SESSION"||ver!=1||n==0||n>libraryLimit)throw std::runtime_error("Invalid crash journal header");for(size_t i=0;i<n;++i){if(!(in>>std::quoted(path))||j.candidates.count(path))throw std::runtime_error("Invalid or duplicate crash journal record");j.add(path);}if(in>>extra)throw std::runtime_error("Trailing crash journal data");return j;}
}
