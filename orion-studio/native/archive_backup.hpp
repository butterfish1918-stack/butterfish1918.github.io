#pragma once
#include "project_folder.hpp"
#include <functional>
namespace orion {
struct BackupItem{std::string relative;uint64_t bytes=0,hash=0;};
inline AssetFingerprint fingerprintBackup(const std::filesystem::path& p,const std::function<bool()>& cancel){
 if(std::filesystem::is_symlink(p)||!std::filesystem::is_regular_file(p))throw std::runtime_error("Unsafe backup file");auto size=std::filesystem::file_size(p);auto modified=std::filesystem::last_write_time(p);if(size>folderAssetLimit*4)throw std::runtime_error("Backup file exceeds 4 GiB limit");std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("Cannot read backup file");AssetFingerprint f;std::array<char,65536> buf{};while(in){if(cancel())throw std::runtime_error("Cancelled");in.read(buf.data(),buf.size());auto n=in.gcount();if(uint64_t(n)>folderAssetLimit*4-f.bytes)throw std::runtime_error("Backup file exceeds 4 GiB limit");for(std::streamsize i=0;i<n;++i){f.hash^=static_cast<unsigned char>(buf[size_t(i)]);f.hash*=1099511628211ull;}f.bytes+=uint64_t(n);}if(!in.eof()||in.bad())throw std::runtime_error("Backup file read error");if(f.bytes!=size||std::filesystem::file_size(p)!=size||std::filesystem::last_write_time(p)!=modified)throw std::runtime_error("File changed while verifying backup; stop sync or writes and retry");return f;
}
inline std::vector<BackupItem> backupInventory(const std::filesystem::path& root,const std::function<bool()>& cancel){
 if(std::filesystem::is_symlink(root)||!std::filesystem::is_directory(root))throw std::runtime_error("Invalid backup root");std::vector<BackupItem> out;size_t seen=0;for(auto& e:std::filesystem::recursive_directory_iterator(root)){if(cancel())throw std::runtime_error("Cancelled");if(++seen>20000)throw std::runtime_error("Backup inventory exceeds 20000 entries");if(e.is_symlink())throw std::runtime_error("Symlink in backup tree");if(e.is_directory())continue;if(!e.is_regular_file())throw std::runtime_error("Non-regular backup entry");auto rel=e.path().lexically_relative(root).generic_u8string();if(rel.empty()||rel.size()>2048||std::any_of(rel.begin(),rel.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Unsafe backup path");auto f=fingerprintBackup(e.path(),cancel);out.push_back({rel,f.bytes,f.hash});}std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.relative<b.relative;});return out;
}
inline std::string backupManifest(const std::vector<BackupItem>& items){std::ostringstream s;s.imbue(std::locale::classic());s<<"ORION_BACKUP 1 FNV1A64\n";for(auto& i:items)s<<std::quoted(i.relative)<<" "<<i.bytes<<" "<<std::hex<<std::setw(16)<<std::setfill('0')<<i.hash<<std::dec<<"\n";return s.str();}
inline std::vector<std::string> backupDifferences(const std::vector<BackupItem>& a,const std::vector<BackupItem>& b){
 std::vector<std::string> out;size_t i=0,j=0;while(i<a.size()||j<b.size()){if(j==b.size()||(i<a.size()&&a[i].relative<b[j].relative)){out.push_back("MISSING | "+a[i++].relative);}else if(i==a.size()||b[j].relative<a[i].relative){out.push_back("EXTRA | "+b[j++].relative);}else{if(a[i].bytes!=b[j].bytes||a[i].hash!=b[j].hash)out.push_back("CHANGED | "+a[i].relative);++i;++j;}}return out;
}
}
