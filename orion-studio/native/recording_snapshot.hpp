#pragma once
#include "rack.hpp"
namespace orion {
inline bool recordingSlot(const RackPlugin& p){return p.track>=0&&p.slot>=3&&p.slot<=6;}
inline Rack recordingSnapshot(const Rack& source){
 Rack r;r.session.bars=source.session.bars;r.session.bpm=source.session.bpm;r.session.tracks.resize(source.channels.size());r.channels.resize(source.channels.size());r.room=source.room;r.tape=source.tape;
 for(size_t i=0;i<r.channels.size();i++){auto& a=r.channels[i];auto& b=source.channels[i];a.id=b.id;a.name=b.name;a.bleed=b.bleed;a.placement=b.placement;a.microphones=b.microphones;a.calibration=b.calibration;}
 for(auto& p:source.plugins)if(recordingSlot(p))r.plugins.push_back(p);
 validateRack(r);return r;
}
inline void validateRecordingSnapshot(const Rack& r){
 validateRack(r);if(!r.clips.empty()||!r.session.notes.empty()||!r.mixes.empty()||!r.markers.empty())throw std::runtime_error("Recording snapshot contains arrangement material");
 for(auto& p:r.plugins)if(!recordingSlot(p))throw std::runtime_error("Non-recording plugin in snapshot");
}
inline void matchRecordingSnapshot(const Rack& snapshot,const Rack& current){
 validateRecordingSnapshot(snapshot);if(snapshot.channels.size()!=current.channels.size()||snapshot.session.bars!=current.session.bars||snapshot.session.bpm!=current.session.bpm)throw std::runtime_error("Snapshot track count or musical timing differs");
 for(size_t i=0;i<snapshot.channels.size();i++){auto& a=snapshot.channels[i];auto& b=current.channels[i];if(a.id!=b.id||(a.id.empty()&&a.name!=b.name))throw std::runtime_error("Snapshot channel identity or order differs");}
}
inline std::string writeRecordingSnapshot(const Rack& r){
 validateRecordingSnapshot(r);auto bytes="ORION_RECORDING_SETUP 1\n"+writeRack(r);if(bytes.size()>rackMaxBytes)throw std::runtime_error("Recording setup exceeds size limit");return bytes;
}
inline Rack readRecordingSnapshot(const std::string& bytes){
 const std::string header="ORION_RECORDING_SETUP 1\n";if(bytes.size()>rackMaxBytes||bytes.compare(0,header.size(),header)!=0)throw std::runtime_error("Unknown recording setup format");
 auto r=readRack(bytes.substr(header.size()));validateRecordingSnapshot(r);return r;
}
}
