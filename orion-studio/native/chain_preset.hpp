#pragma once
#include "rack.hpp"
namespace orion {
enum class PresetScope {Instrument,Recording,Mixing,Mastering};
inline bool validPresetScope(PresetScope s){return int(s)>=0&&int(s)<=3;}
inline bool presetSlot(PresetScope scope,int track,int slot,int target){
 if(scope==PresetScope::Mastering)return track==-1&&(slot==1||slot==2);
 if(track!=target)return false;
 if(scope==PresetScope::Instrument)return slot==0||(slot>=7&&slot<=9);
 if(scope==PresetScope::Recording)return slot>=3&&slot<=6;
 return scope==PresetScope::Mixing&&slot>=1&&slot<=2;
}
inline const char* presetScopeName(PresetScope scope){
 switch(scope){case PresetScope::Instrument:return "Instrument rack";case PresetScope::Recording:return "Recording chain";case PresetScope::Mixing:return "Mixing channel";case PresetScope::Mastering:return "Mastering chain";}return "Invalid";
}
struct ChainPreset {PresetScope scope=PresetScope::Recording;Rack rack;};
inline void transferPresetSettings(PresetScope scope,Rack& to,size_t ti,const Rack& from,size_t fi){
 auto& a=to.channels.at(ti);const auto& b=from.channels.at(fi);
 switch(scope){
 case PresetScope::Instrument:
  a.layers=b.layers;a.outputs=b.outputs;
  // External bus destinations are session-dependent, not portable.
  for(auto& layer:a.outputs)for(auto& route:layer)if(route.target>=0)route.target=route.target==int(fi)?-2:-1;
  break;
 case PresetScope::Recording:a.microphones=b.microphones;a.calibration=b.calibration;break;
 case PresetScope::Mixing:a.gain=b.gain;a.pan=b.pan;a.send=b.send;break;
 case PresetScope::Mastering:to.master=from.master;to.mastering=from.mastering;break;
 }
}
inline void validateChainPreset(const ChainPreset& p){
 if(!validPresetScope(p.scope))throw std::runtime_error("Invalid preset scope");
 validateRack(p.rack);
 if(p.rack.channels.size()!=1||!p.rack.clips.empty()||!p.rack.session.notes.empty()||!p.rack.mixes.empty())throw std::runtime_error("Preset contains session material");
 for(auto& plugin:p.rack.plugins)if(!presetSlot(p.scope,plugin.track,plugin.slot,0)||!plugin.automation.empty()||plugin.comparison.has(0)||plugin.comparison.has(1))throw std::runtime_error("Preset contains out-of-scope plugin or automation");
 for(auto& layer:p.rack.channels[0].outputs)for(auto& route:layer)if(route.target>=0)throw std::runtime_error("Preset contains absolute instrument routing");
}
inline ChainPreset captureChainPreset(const Rack& source,PresetScope scope,size_t track){
 validateRack(source);if(!validPresetScope(scope)||track>=source.channels.size())throw std::runtime_error("Invalid preset source");
 ChainPreset p;p.scope=scope;p.rack.session.tracks.resize(1);p.rack.channels.resize(1);
 transferPresetSettings(scope,p.rack,0,source,track);
 for(auto plugin:source.plugins)if(presetSlot(scope,plugin.track,plugin.slot,int(track))){if(plugin.track>=0)plugin.track=0;plugin.automation.clear();plugin.comparison={};p.rack.plugins.push_back(std::move(plugin));}
 validateChainPreset(p);return p;
}
inline Rack applyChainPreset(const ChainPreset& preset,const Rack& current,size_t track){
 validateChainPreset(preset);validateRack(current);if(track>=current.channels.size())throw std::runtime_error("Invalid preset destination");
 auto scope=preset.scope;
 if((scope==PresetScope::Instrument||scope==PresetScope::Recording)&&current.channels[track].committed)throw std::runtime_error("Return committed track to source before applying a recording or instrument preset");
 Rack next=current;transferPresetSettings(scope,next,track,preset.rack,0);
 if(scope==PresetScope::Mixing)next.channels[track].sidechains={}; // New inserts may not accept existing key inputs.
 next.plugins.erase(std::remove_if(next.plugins.begin(),next.plugins.end(),[&](const RackPlugin& p){return presetSlot(scope,p.track,p.slot,int(track));}),next.plugins.end());
 for(auto plugin:preset.rack.plugins){if(plugin.track>=0)plugin.track=int(track);next.plugins.push_back(std::move(plugin));}
 validateRack(next);return next;
}
inline std::string writeChainPreset(const ChainPreset& p){
 validateChainPreset(p);auto rack=writeRack(p.rack);auto data="ORION_CHAIN 1 "+std::to_string(int(p.scope))+"\n"+rack;if(data.size()>rackMaxBytes)throw std::runtime_error("Preset exceeds size limit");return data;
}
inline ChainPreset readChainPreset(const std::string& data){
 if(data.size()>rackMaxBytes)throw std::runtime_error("Preset exceeds size limit");auto end=data.find('\n');if(end==std::string::npos||end>100)throw std::runtime_error("Invalid preset header");
 std::istringstream header(data.substr(0,end));std::string magic,extra;int version=0,scope=-1;
 if(!(header>>magic>>version>>scope)||magic!="ORION_CHAIN"||version!=1||scope<0||scope>3||(header>>extra))throw std::runtime_error("Invalid preset header");
 ChainPreset p{PresetScope(scope),readRack(data.substr(end+1))};validateChainPreset(p);return p;
}
}
