#pragma once
#include <array>
#include <string>
#include <optional>
#include <tuple>
#include <cctype>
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
}
