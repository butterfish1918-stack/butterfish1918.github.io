#pragma once
#include <string>
namespace orion {
inline bool recallVersionDiffers(const std::string& saved,const std::string& installed) noexcept{return !saved.empty()&&!installed.empty()&&saved!=installed;}
constexpr bool recallTimedOut(double now,double started) noexcept{return now-started>15000.;}
}
