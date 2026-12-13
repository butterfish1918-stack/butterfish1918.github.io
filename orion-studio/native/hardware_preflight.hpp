#pragma once
#include <array>
#include <algorithm>
namespace orion {
enum class HardwareCaptureStatus {Ready,NoPhysicalReturn,NoOutput,NoSequence,ExternalTransport,Busy};
inline HardwareCaptureStatus hardwareCaptureStatus(bool physical,bool output,bool sequence,bool follower,bool idle) noexcept{
 if(!idle)return HardwareCaptureStatus::Busy;
 if(!physical)return HardwareCaptureStatus::NoPhysicalReturn;
 if(follower)return HardwareCaptureStatus::ExternalTransport;
 if(!sequence)return HardwareCaptureStatus::NoSequence;
 if(!output)return HardwareCaptureStatus::NoOutput;
 return HardwareCaptureStatus::Ready;
}
inline const char* hardwareCaptureMessage(HardwareCaptureStatus s) noexcept{
 switch(s){case HardwareCaptureStatus::Ready:return "Ready: record physical return, then launch arrangement";case HardwareCaptureStatus::NoPhysicalReturn:return "Select a physical mono/stereo recording source";case HardwareCaptureStatus::NoOutput:return "Apply a connected MIDI output";case HardwareCaptureStatus::NoSequence:return "Enable outgoing clock or assign a live external note route";case HardwareCaptureStatus::ExternalTransport:return "Disable incoming Start/Stop for record + play; use manual raw recording for external starts";default:return "Stop transport, recording and other active studio work";}
}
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
