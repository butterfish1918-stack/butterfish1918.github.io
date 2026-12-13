#pragma once
#include <array>
#include <string>
#include <optional>
#include <tuple>
#include <cctype>
#include <cstdint>
#include <algorithm>
#include <stdexcept>
namespace orion {
struct ReleaseVersion{
 int major=0,minor=0,patch=0,rc=0;
 auto order()const noexcept{return std::make_tuple(major,minor,patch,rc==0?1000000:rc);}
 bool operator<(const ReleaseVersion& other)const noexcept{return order()<other.order();}
};
inline std::optional<ReleaseVersion> parseReleaseVersion(const std::string& s){
 if(s.empty()||s.size()>32)return {};size_t i=0;auto number=[&](int& n){size_t first=i;n=0;while(i<s.size()&&s[i]>='0'&&s[i]<='9'){if(i-first>=5)return false;n=n*10+s[i++]-'0';}return i>first&&(i-first==1||s[first]!='0');};
 ReleaseVersion v;if(!number(v.major)||i>=s.size()||s[i++]!='.'||!number(v.minor)||i>=s.size()||s[i++]!='.'||!number(v.patch))return {};
 if(i==s.size())return v;if(s.compare(i,4,"-rc.")!=0)return {};i+=4;if(!number(v.rc)||v.rc==0||i!=s.size())return {};return v;
}
inline std::string releaseInstallerName(const std::string& version){return "ORION-Studio-"+version+"-Windows-x64-Setup.exe";}
constexpr uint64_t updateInstallerLimit=128ull*1024*1024;
inline std::string parseReleaseChecksum(std::string text,const std::string& filename){
 if(text.size()>512)throw std::runtime_error("Checksum file too large");
 while(!text.empty()&&(text.back()=='\n'||text.back()=='\r'))text.pop_back();
 if(text.size()!=66+filename.size()||text.substr(64,2)!="  "||text.substr(66)!=filename)throw std::runtime_error("Checksum filename mismatch");
 auto hash=text.substr(0,64);if(!std::all_of(hash.begin(),hash.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');}))throw std::runtime_error("Invalid SHA-256 digest");
 for(auto& c:hash)if(c>='A'&&c<='F')c=char(c-'A'+'a');return hash;
}
inline bool validUpdateLength(uint64_t size,uint64_t expected) noexcept{return expected>0&&expected<=updateInstallerLimit&&size==expected;}

}
