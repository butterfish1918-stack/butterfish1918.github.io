#pragma once
#include "recording_snapshot.hpp"
namespace orion {
struct HistoricalEquipment {
 const char* name;const char* notes;RoomSettings room;TapeSettings tape;bool micEnabled;int technique;
};
inline constexpr std::array<HistoricalEquipment,6> historicalEquipment{{
 {"Direct acoustic recording","Mono source capture; larger shared room. No disc-cutting emulation.",{true,10,8,.16f,.38f,.45f},{false,false,false,0,0,-90,-90,1977},true,MicMono},
 {"Early multitrack tape","Compact live room and modest transport imperfections. Track limits are advisory.",{true,7,5,.12f,.3f,.5f},{true,true,true,.14f,.045f,-76,-52,1977},true,MicMono},
 {"Analogue multitrack","Medium live room and subtle studio tape. Retain existing outboard inserts.",{true,8,6,.12f,.35f,.4f},{true,true,true,.08f,.025f,-82,-60,1977},true,MicXY},
 {"Hybrid MIDI and tape","Drier room and cleaner transport; retain MIDI and rack routing.",{true,6,5,.05f,.18f,.75f},{true,true,true,.045f,.015f,-88,-70,1977},true,MicXY},
 {"Digital multitrack","Dry digital capture; room and tape simulation bypassed.",{false,8,6,.12f,.35f,.4f},{false,false,false,0,0,-90,-90,1977},false,MicXY},
 {"Contemporary clean capture","Neutral starting point; add acoustic and mechanical coloration deliberately.",{false,8,6,.12f,.35f,.4f},{false,false,false,0,0,-90,-90,1977},false,MicXY}
}};
enum EquipmentPart : unsigned {EquipmentRoom=1,EquipmentTape=2,EquipmentMic=4};
inline const HistoricalEquipment& equipmentPreset(StudioEra era){return historicalEquipment.at(size_t(era));}
inline Rack equipmentProposal(const Rack& before,StudioEra era,unsigned mask,int track){
 validateRecordingSnapshot(before);auto& p=equipmentPreset(era);
 if(mask&~7u)throw std::runtime_error("Unknown equipment selection");
 if((mask&EquipmentMic)&&(track<0||size_t(track)>=before.channels.size()))throw std::runtime_error("Choose a microphone track");
 Rack next=before;
 if(mask&EquipmentRoom){if(p.room.enabled)next.room=p.room;else next.room.enabled=false;}
 if(mask&EquipmentTape){if(p.tape.enabled){next.tape=p.tape;next.tape.seed=before.tape.seed;}else next.tape.enabled=false;}
 if(mask&EquipmentMic){auto& mic=next.channels[size_t(track)].microphones;if(p.micEnabled)mic=micPreset(p.technique);else mic.enabled=false;}
 validateRecordingSnapshot(next);return next;
}
inline std::string equipmentFingerprint(Rack r){r.plugins.clear();return writeRecordingSnapshot(r);}
inline std::string equipmentSummary(const Rack& r,int track){
 std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(5);
 auto& room=r.room;auto& tape=r.tape;
 s<<"Room: "<<(room.enabled?"ON":"OFF")<<" | "<<room.width<<" x "<<room.depth<<" m | spill "<<room.spill*100<<"% | reflection "<<room.reflection*100<<"% | absorption "<<room.absorption*100<<"%\n";
 s<<"Tape: "<<(tape.enabled?"ON":"OFF")<<" | wow "<<tape.wow<<"% | flutter "<<tape.flutter<<"% | noise "<<(tape.noise?"ON":"OFF")<<" "<<tape.noiseDb<<" dBFS | crosstalk "<<(tape.crosstalk?"ON":"OFF")<<" "<<tape.crosstalkDb<<" dB\n";
 if(track>=0&&size_t(track)<r.channels.size()){
  auto& mic=r.channels[size_t(track)].microphones;const char* names[]={"Mono","XY","AB","ORTF","Blumlein","MS"};
  s<<"Track "<<track+1<<" mic: "<<(mic.enabled?"ON":"OFF")<<" | "<<names[mic.technique]<<" | width "<<mic.width<<"\n";
  for(int i=0;i<2;i++){auto& m=mic.mic[i];s<<"  Mic "<<i+1<<": profile "<<m.profile<<" | pattern "<<m.pattern<<" | "<<m.distance<<" m | "<<m.angle<<" deg | "<<m.gainDb<<" dB | "<<m.delayMs<<" ms | polarity "<<(m.invert?"inverted":"normal")<<"\n";}
 }
 return s.str();
}
}
