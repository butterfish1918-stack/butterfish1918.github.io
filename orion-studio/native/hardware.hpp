#pragma once
#include "midi_timeline.hpp"
#include <atomic>
namespace orion {
// Preserve a command that arrived while the message thread was trying to acquire the engine lock.
inline void retryMidiTransport(std::atomic<int>& pending,int command) noexcept{if(command){int empty=0;pending.compare_exchange_strong(empty,command);}}
// Pedals and channel-mode releases must reach the instrument, not just the fader mapper.
constexpr bool liveMidiController(int cc)noexcept{return cc==64||cc==66||cc==67||cc==120||cc==121||cc==123;}
constexpr bool midiInputLossStops(bool externalTransport,bool playing,bool liveRoute,bool inputPresent)noexcept{return !inputPresent&&(externalTransport||(playing&&liveRoute));}
struct HardwareSettings {bool clock=false,transport=false;int inputTrack=-1,cc=-1,ccChannel=0;};
inline void validateHardware(const HardwareSettings& h,int tracks){
 if(h.clock&&h.transport)throw std::runtime_error("Choose clock master OR incoming transport to avoid MIDI transport feedback");
 if(h.inputTrack< -1||h.inputTrack>=tracks||h.cc< -1||h.cc>127||h.ccChannel<0||h.ccChannel>16)throw std::runtime_error("Invalid hardware MIDI settings");
}
inline void validateMidiChannel(int ch){if(ch<0||ch>16)throw std::runtime_error("Invalid external MIDI channel");}
// Incoming MIDI clock is observed, not used to resample or slave the audio transport.
inline uint64_t clockPeriodEstimate(uint64_t previous,uint64_t elapsed) noexcept{
 if(elapsed<8000||elapsed>85000)return 0; // roughly 30–300 BPM at 24 PPQN
 return previous?(previous*7+elapsed)/8:elapsed;
}
inline double observedClockBpm(uint64_t now,uint64_t last,uint64_t period,unsigned count) noexcept{
 if(!last||now<last||now-last>500000||!period||count<6)return 0.;
 return 60000000./(24.*period);
}
struct HardwareEvent{uint64_t frame=0;uint8_t status=0,data1=0,data2=0,size=3;};
inline std::vector<HardwareEvent> hardwareEvents(const Session& s,double sr,const std::array<int,16>& routes,const std::array<Performer,16>& performers,uint32_t ensemble,bool clock){
 validate(s);if(!std::isfinite(sr)||sr<8000||sr>192000)throw std::runtime_error("Invalid hardware sample rate");
 std::vector<HardwareEvent> result;uint64_t frames=uint64_t(std::llround(s.bars*4*60.0/s.bpm*sr));
 std::array<bool,17> used{};
 for(int t=0;t<int(s.tracks.size());t++){int ch=routes[t];validateMidiChannel(ch);if(!ch)continue;if(used[ch])throw std::runtime_error("Assign distinct MIDI output channels to live tracks");used[ch]=true;
  MidiTimeline timeline;timeline.load(s,t,sr,LayerSettings{},performers[t],ensemble);
  timeline.block(int(frames+1),[&](const MidiEvent& e,int pos){result.push_back({uint64_t(pos),uint8_t(e.status|(ch-1)),e.data1,e.data2,3});});
 }
 if(clock){result.push_back({0,0xfa,0,0,1});for(int k=0;k<s.bars*4*24;k++)result.push_back({uint64_t(std::llround(k*60.0/s.bpm*sr/24)),0xf8,0,0,1});result.push_back({frames,0xfc,0,0,1});}
 std::stable_sort(result.begin(),result.end(),[](auto& a,auto& b){if(a.frame!=b.frame)return a.frame<b.frame;auto order=[](uint8_t status){return status==0xfa?0:status==0xf8?1:status==0xfc?4:(status&0xf0)==0x80?2:3;};return order(a.status)<order(b.status);});return result;
}
}
