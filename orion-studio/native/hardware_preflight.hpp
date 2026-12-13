#pragma once
#include <array>
#include <algorithm>
namespace orion {
struct HardwarePreflight {
 int liveExternal=0;bool clock=false,outputAvailable=false,inputExpected=false,inputAvailable=false;
 bool missingOutput()const noexcept{return (liveExternal>0||clock)&&!outputAvailable;}
 bool missingInput()const noexcept{return inputExpected&&!inputAvailable;}
 bool printOmitsExternal(bool dryReamp=false)const noexcept{return liveExternal>0&&!dryReamp;}
};
inline HardwarePreflight hardwarePreflight(const std::array<int,16>& routes,const std::array<bool,16>& committed,int tracks,bool clock,bool out,bool expectIn,bool in)noexcept{
 HardwarePreflight result;result.clock=clock;result.outputAvailable=out;result.inputExpected=expectIn;result.inputAvailable=in;
 for(int i=0;i<std::clamp(tracks,0,16);++i)if(routes[i]>0&&!committed[i])++result.liveExternal;
 return result;
}
}
