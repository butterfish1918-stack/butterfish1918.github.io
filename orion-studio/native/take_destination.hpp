#pragma once
#include <filesystem>
#include <string>
#include <stdexcept>
#include <cstdio>
#include <cerrno>
#include <algorithm>
namespace orion {
inline std::string takeStem(int source){
 if(source==1)return "Stereo_Input";if(source==2)return "Master";if(source==3)return "Premaster";
 if(source>=100&&source<356)return "Input_"+std::to_string(source-99);
 throw std::runtime_error("Invalid recording source");
}
inline std::string takeName(const std::string& stem,unsigned n){
 if(!n||n>999999)throw std::runtime_error("Take number exhausted");
 auto number=std::to_string(n);return stem+"_Take_"+std::string(number.size()<3?3-number.size():0,'0')+number+".wav";
}
inline unsigned takeNumber(std::string filename,const std::string& stem){
 auto lower=[](std::string& s){for(char& c:s)if(c>='A'&&c<='Z')c=char(c-'A'+'a');};
 auto prefix=stem+"_Take_";lower(filename);lower(prefix);
 if(filename.size()<=prefix.size()+4||filename.compare(0,prefix.size(),prefix)!=0||filename.substr(filename.size()-4)!=".wav")return 0;
 auto digits=filename.substr(prefix.size(),filename.size()-prefix.size()-4);if(digits.size()>6)return 0;
 unsigned n=0;for(char c:digits){if(c<'0'||c>'9')return 0;n=n*10+unsigned(c-'0');}return n;
}
inline std::filesystem::path nextTakePath(const std::filesystem::path& dir,int source){
 auto stem=takeStem(source);unsigned highest=0;for(auto& entry:std::filesystem::directory_iterator(dir))highest=std::max(highest,takeNumber(entry.path().filename().u8string(),stem));return dir/takeName(stem,highest+1);
}
inline bool reserveNewTake(const std::filesystem::path& p){
 // Exclusive creation rejects existing names, including empty files.
#ifdef _WIN32
 auto* f=_wfopen(p.c_str(),L"wbx");
#else
 auto* f=std::fopen(p.c_str(),"wbx");
#endif
 if(!f)return false;
 if(std::fclose(f)!=0)throw std::runtime_error("Could not close reserved recording file");return true;
}
}
