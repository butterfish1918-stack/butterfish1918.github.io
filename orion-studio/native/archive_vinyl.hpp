#pragma once
#include "archive_original.hpp"
namespace orion {
constexpr uint64_t vinylFrameLimit=(folderAssetLimit-4096)/6;
inline bool vinylRate(double rate){return std::isfinite(rate)&&rate>=44100&&rate<=192000&&rate==std::floor(rate);}
struct VinylLevel{float left=0,right=0;uint64_t clipped=0;bool valid=true;};
inline VinylLevel vinylLevel(const float* l,const float* r,int n){
 VinylLevel v;if(!l||!r||n<=0){v.valid=false;return v;}for(int i=0;i<n;i++){if(!std::isfinite(l[i])||!std::isfinite(r[i])||std::abs(l[i])>1||std::abs(r[i])>1){v.valid=false;continue;}v.left=std::max(v.left,std::abs(l[i]));v.right=std::max(v.right,std::abs(r[i]));if(std::abs(l[i])>=.999f||std::abs(r[i])>=.999f)++v.clipped;}return v;
}
inline std::string vinylReport(uint32_t rate,uint64_t frames,uint64_t clipped,const std::vector<uint64_t>& markers,const std::string& device){
 if(!vinylRate(rate)||!frames||frames>vinylFrameLimit||clipped>frames||markers.size()>99||device.empty()||device.size()>1024||std::any_of(device.begin(),device.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Invalid vinyl capture metadata");
 uint64_t last=0;for(auto m:markers){if(m<=last||m>=frames)throw std::runtime_error("Invalid vinyl track marker");last=m;}
 std::ostringstream out;out.imbue(std::locale::classic());out<<"ORION_VINYL 1\n"<<rate<<" "<<frames<<" "<<clipped<<" "<<std::quoted(device)<<"\n";for(auto m:markers)out<<m<<"\n";return out.str();
}
}
