#pragma once
#include <array>
#include <cmath>
#include <cstdint>
namespace orion {
inline bool recordingRequestCurrent(uint64_t project,uint64_t route,uint64_t device,uint64_t currentProject,uint64_t currentRoute,uint64_t currentDevice) noexcept{return project==currentProject&&route==currentRoute&&device==currentDevice;}
struct RecordInput {int tap=-1,channels=0,packed=-1;};
constexpr int monoInputId(int physical) noexcept{return physical>=0&&physical<256?100+physical:0;}
inline RecordInput resolveRecordInput(int id,const std::array<int,2>& physical,int count) noexcept{
 if(count<0||count>2)return {};
 if(id==2)return {1,2,-1};
 if(id==3)return {2,2,-1};
 if(id==1)return count==2&&physical[0]>=0&&physical[1]>physical[0]?RecordInput{0,2,0}:RecordInput{};
 if(id>=100&&id<356)for(int i=0;i<count;i++)if(physical[i]==id-100)return {0,1,i};
 return {};
}
// Standard PCM RIFF has 32-bit chunk lengths. Leave ample space for headers.
inline bool recordingBlockFits(uint64_t written,int n,int channels) noexcept{
 if(n<1||(channels!=1&&channels!=2))return false;
 constexpr uint64_t budget=0xffffffffull-65536ull;auto limit=budget/(uint64_t(channels)*3);
 return written<=limit&&uint64_t(n)<=limit-written;
}
inline bool finalizedRecordingMatches(uint64_t queued,uint64_t actual,int expectedChannels,int actualChannels,double expectedRate,double actualRate) noexcept{
 return queued>0&&queued==actual&&(expectedChannels==1||expectedChannels==2)&&expectedChannels==actualChannels&&std::isfinite(expectedRate)&&expectedRate>0&&std::isfinite(actualRate)&&std::abs(expectedRate-actualRate)<.01;
}
inline bool validRecordSamples(const float* a,const float* b,int n,int channels) noexcept{
 if(!a||n<1||(channels!=1&&channels!=2)||(channels==2&&!b))return false;
 for(int i=0;i<n;i++)if(!std::isfinite(a[i])||std::abs(a[i])>1||(channels==2&&(!std::isfinite(b[i])||std::abs(b[i])>1)))return false;
 return true;
}
}
