#pragma once
#include "rack.hpp"
namespace orion {
// Equipment-only sidecar. No audio assets, arrangement notes or nested history.
inline Rack generationEquipmentSnapshot(const Rack& source){
 validateRack(source);Rack out;
 out.session.bars=source.session.bars;out.session.bpm=source.session.bpm;out.session.tracks.resize(source.channels.size());
 out.channels=source.channels;out.plugins=source.plugins;out.room=source.room;out.tape=source.tape;out.hardware=source.hardware;
 for(auto& c:out.channels){c.committed=false;c.gain=.55f;c.pan=0;c.send=0;c.mute=false;c.solo=false;c.group=-1;c.automation={};}
 validateRack(out);return out;
}
inline void validateGenerationEquipment(const Rack& r){
 validateRack(r);
 if(!r.clips.empty()||!r.session.notes.empty()||!r.mixes.empty()||!r.markers.empty()||r.generation||!r.generationHistory.nodes.empty()||r.tapeSheet.capacity!=0)throw std::runtime_error("Equipment snapshot contains project material");
 for(auto& c:r.channels)if(c.committed)throw std::runtime_error("Equipment snapshot contains committed channels");
}
inline std::string writeGenerationEquipment(const Rack& r){
 validateGenerationEquipment(r);auto bytes="ORION_GENERATION_EQUIPMENT 1\n"+writeRack(r);if(bytes.size()>rackMaxBytes)throw std::runtime_error("Equipment snapshot exceeds size limit");return bytes;
}
inline Rack readGenerationEquipment(const std::string& bytes){
 const std::string prefix="ORION_GENERATION_EQUIPMENT 1\n";if(bytes.size()>rackMaxBytes||bytes.compare(0,prefix.size(),prefix)!=0)throw std::runtime_error("Invalid generation equipment format");auto r=readRack(bytes.substr(prefix.size()));validateGenerationEquipment(r);return r;
}
inline Rack applyGenerationEquipment(const Rack& equipment,const Rack& current){
 validateGenerationEquipment(equipment);validateRack(current);
 if(equipment.channels.size()!=current.channels.size()||equipment.session.bars!=current.session.bars||equipment.session.bpm!=current.session.bpm)throw std::runtime_error("Equipment snapshot timing or channel count differs");
 Rack next=current;
 for(size_t i=0;i<next.channels.size();i++){auto& a=next.channels[i];auto& b=equipment.channels[i];if(a.id!=b.id||(a.id.empty()&&a.name!=b.name))throw std::runtime_error("Equipment snapshot channel identity differs");
 a.layers=b.layers;a.outputs=b.outputs;a.performer=b.performer;a.sidechains=b.sidechains;a.bleed=b.bleed;a.placement=b.placement;a.microphones=b.microphones;a.calibration=b.calibration;a.midiChannel=b.midiChannel;}
 next.plugins=equipment.plugins;next.room=equipment.room;next.tape=equipment.tape;next.hardware=equipment.hardware;validateRack(next);return next;
}
}
