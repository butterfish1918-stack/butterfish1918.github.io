#pragma once
#include "engine.hpp"
#include "automation.hpp"
#include "audio_clip.hpp"
#include "layers.hpp"
#include "output_routes.hpp"
#include "sidechain.hpp"
#include "mastering.hpp"
#include "groups.hpp"
#include "bleed.hpp"
#include "room.hpp"
#include "tape.hpp"
#include "microphones.hpp"
#include "soundcheck.hpp"
#include "session_log.hpp"
#include "hardware.hpp"
#include "mix_history.hpp"
#include "plugin_ab.hpp"
#include "rehearsal.hpp"
#include "modular_insert.hpp"
#include "studio_profile.hpp"
#include "tape_sheet.hpp"
#include "tape_bounce.hpp"
#include <optional>
#include <iomanip>
#include <locale>
#include <sstream>
#include <set>
#include <utility>
namespace orion {
constexpr size_t rackMaxBytes=64*1024*1024;
struct RackChannel {std::string id,name;float gain=.55f,pan=0,send=0;bool mute=false,solo=false;Automation automation;bool committed=false;std::array<LayerSettings,instrumentLayers> layers{};std::array<OutputRoutes,instrumentLayers> outputs{defaultOutputs(),defaultOutputs(),defaultOutputs(),defaultOutputs()};Performer performer;std::array<Sidechain,2> sidechains{};int group=-1;BleedRow bleed{};RoomPlacement placement;MicSettings microphones;SoundcheckSettings calibration;int midiChannel=0;};
struct RackPlugin {int track=-1,slot=1;std::string description,state;std::vector<ParameterLane> automation;PluginAB comparison;float wet=1.f;};
inline bool deferPlugin(bool safeOpen,bool fileAvailable)noexcept{return safeOpen||!fileAvailable;}
struct Rack {Session session;float master=.7f;std::vector<RackChannel> channels;std::vector<RackPlugin> plugins;std::vector<ClipSpec> clips;uint32_t ensemble=1977;MasterSettings mastering;std::array<GroupSettings,groupCount> groups{{{"Drums",1,false},{"Instruments",1,false},{"Vocals",1,false},{"Room",1,false}}};RoomSettings room;TapeSettings tape;SessionLog log;HardwareSettings hardware;std::vector<NamedMix> mixes;std::vector<RehearsalMarker> markers;StudioProfile profile;TapeSheet tapeSheet;std::optional<GenerationPair> generation;GenerationHistory generationHistory;};
inline std::string sessionText(const Session& s){
 validate(s);std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17);
 o<<"ORION_RENDER 1 "<<s.bpm<<' '<<s.bars<<' '<<s.master<<' '<<s.tracks.size()<<' '<<s.notes.size()<<'\n';
 for(auto& t:s.tracks)o<<t.mode<<' '<<t.volume<<' '<<t.pan<<' '<<t.cutoff<<' '<<t.attack<<' '<<t.release<<' '<<t.fm<<' '<<t.resonance<<' '<<t.ratio<<' '<<t.decay<<' '<<t.feedback<<' '<<t.shadow<<' '<<t.motion<<' '<<t.depth<<' '<<t.beat<<' '<<t.drive<<' '<<t.probability<<' '<<t.dropout<<' '<<t.colour<<' '<<t.vowel<<'\n';
 for(auto& n:s.notes)o<<n.track<<' '<<n.step<<' '<<n.duration<<' '<<n.pitch<<' '<<n.velocity<<' '<<n.cents<<'\n';return o.str();
}
inline GenerationPlayback rackGenerationPlayback(const Rack& r){
 GenerationPlayback p;p.sheet=r.tapeSheet;for(size_t i=0;i<r.channels.size()&&i<16;i++){p.mute[i]=r.channels[i].mute;p.solo[i]=r.channels[i].solo;p.committed[i]=r.channels[i].committed;}for(auto& c:r.clips)p.active.push_back(c.active);return p;
}
inline void validateRack(const Rack& r){
 validateStudioProfile(r.profile);validateTapeSheet(r.tapeSheet,r.channels.size());validate(r.session);validateMarkers(r.markers,r.session.bars*16);validateNamedMixes(r.mixes,r.channels.size());validateMaster(r.mastering);validateRoom(r.room);validateTape(r.tape);validateLog(r.log);validateHardware(r.hardware,int(r.channels.size()));for(auto& group:r.groups)validateGroup(group);
 if(!finite(r.master,0,1)||r.channels.size()!=r.session.tracks.size()||r.plugins.size()>170)throw std::runtime_error("Invalid rack header");
 std::set<std::string> ids;size_t identified=0;
 for(auto& c:r.channels){if(c.id.size()>100||c.name.size()>400||!finite(c.gain,0,1.5f)||!finite(c.pan,-1,1)||!finite(c.send,0,1))throw std::runtime_error("Invalid mixer channel");validateAutomation(c.automation,r.session.bars*16);for(auto& layer:c.layers)validateLayer(layer);validatePerformer(c.performer);validateGroupRoute(c.group);validatePlacement(c.placement);validateMic(c.microphones);validateSoundcheck(c.calibration);validateMidiChannel(c.midiChannel);for(auto& outputs:c.outputs)for(auto& route:outputs)validateOutput(route,int(r.channels.size()));if(!c.id.empty()){++identified;if(!ids.insert(c.id).second)throw std::runtime_error("Duplicate channel ID");}}
 for(size_t i=0;i<r.channels.size();i++)for(auto& route:r.channels[i].sidechains)validateSidechain(route,int(r.channels.size()),int(i));
 for(size_t i=0;i<r.channels.size();i++)for(int source=0;source<16;source++)validateBleed(r.channels[i].bleed[source],source,int(i),int(r.channels.size()));
 if(identified&&identified!=r.channels.size())throw std::runtime_error("Incomplete channel identity metadata");
 std::set<std::pair<int,int>> slots;
 for(auto& p:r.plugins)if(p.track< -5||p.track>=int(r.channels.size())||p.slot<0||p.slot>(p.track<0?2:9)||(p.track<0&&p.slot==0)||p.description.empty()||p.description.size()>65536||p.state.size()>8*1024*1024||!slots.insert({p.track,p.slot}).second)throw std::runtime_error("Invalid plugin slot");
 for(auto& p:r.plugins){validateParameterLanes(p.automation,r.session.bars*16);validatePluginAB(p.comparison);validateInsertWet(p.wet);if(instrumentRackSlot(p.track,p.slot)&&p.wet!=1.f)throw std::runtime_error("Instrument wet control unsupported");}
 if(r.clips.size()>clipLimit)throw std::runtime_error("Too many audio clips");std::array<int,16> takes{};std::set<std::pair<std::string,int>> batches;for(auto& c:r.clips){validateClip(c,int(r.channels.size()),r.session.bars*16,r.session.bpm);if(!c.batch.empty()&&!batches.insert({c.batch,c.track}).second)throw std::runtime_error("Duplicate track in take batch");if(c.take&&c.active&&++takes[c.track]>1)throw std::runtime_error("Multiple active performance takes on a channel");}for(size_t i=0;i<r.channels.size();i++)if(r.channels[i].committed&&!takes[i])throw std::runtime_error("Committed channel has no take");
 for(auto& a:r.clips)if(a.take&&!a.batch.empty())for(auto& b:r.clips)if(b.take&&a.batch==b.batch&&(a.active!=b.active||(a.active&&r.channels[a.track].committed!=r.channels[b.track].committed)))throw std::runtime_error("Synchronized take batch has inconsistent selection or source state");
 if(r.generation)validateGenerationPair(*r.generation,r.channels.size(),r.clips,rackGenerationPlayback(r));validateGenerationHistory(r.generationHistory,r.channels.size(),r.clips,rackGenerationPlayback(r));
}
inline std::string writeRack(const Rack& r){
 validateRack(r);std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17);
 bool curves=std::any_of(r.clips.begin(),r.clips.end(),[](const auto& c){return c.inCurve!=FadeCurve::Linear||c.outCurve!=FadeCurve::Linear;});
 o<<"ORION_RACK "<<(curves?31:30)<<'\n'<<std::quoted(sessionText(r.session))<<'\n'<<r.master<<' '<<r.channels.size()<<' '<<r.plugins.size()<<' '<<r.ensemble<<'\n';
 o<<r.mastering.input<<' '<<r.mastering.output<<' '<<int(r.mastering.legacySaturation)<<'\n';for(auto& group:r.groups)o<<std::quoted(group.name)<<' '<<group.gain<<' '<<int(group.mute)<<'\n';
 for(auto& c:r.channels)o<<std::quoted(c.id)<<' '<<std::quoted(c.name)<<' '<<c.gain<<' '<<c.pan<<' '<<c.send<<' '<<int(c.mute)<<' '<<int(c.solo)<<' '<<int(c.committed)<<' '<<c.group<<'\n';
 for(auto& c:r.channels)for(auto& layer:c.layers)o<<layer.low<<' '<<layer.high<<' '<<layer.velocityLow<<' '<<layer.velocityHigh<<' '<<layer.transpose<<' '<<layer.gain<<' '<<layer.pan<<' '<<int(layer.invert)<<' '<<int(layer.mute)<<'\n';
 for(auto& c:r.channels)for(auto& outputs:c.outputs)for(auto& route:outputs)o<<route.target<<' '<<route.gain<<' '<<route.pan<<' '<<int(route.invert)<<'\n';
 for(auto& c:r.channels){auto& p=c.performer;o<<int(p.enabled)<<' '<<p.seed<<' '<<p.groove<<' '<<p.timing<<' '<<p.offset<<' '<<p.velocity<<' '<<p.phrasing<<' '<<p.length<<' '<<p.swing<<'\n';}
 for(auto& c:r.channels)for(auto& route:c.sidechains)o<<route.source<<' '<<route.gain<<'\n';
 for(auto& c:r.channels)for(auto& route:c.bleed)o<<route.gain<<' '<<route.delayMs<<' '<<route.lowpass<<' '<<route.highpass<<' '<<route.pan<<' '<<int(route.invert)<<'\n';
 o<<int(r.room.enabled)<<' '<<r.room.width<<' '<<r.room.depth<<' '<<r.room.spill<<' '<<r.room.reflection<<' '<<r.room.absorption<<'\n';
 for(auto& c:r.channels){auto& p=c.placement;o<<int(p.source)<<' '<<int(p.mic)<<' '<<p.sx<<' '<<p.sy<<' '<<p.mx<<' '<<p.my<<' '<<p.angle<<' '<<p.directional<<' '<<p.isolation<<'\n';}
 o<<int(r.tape.enabled)<<' '<<int(r.tape.noise)<<' '<<int(r.tape.crosstalk)<<' '<<r.tape.wow<<' '<<r.tape.flutter<<' '<<r.tape.noiseDb<<' '<<r.tape.crosstalkDb<<' '<<r.tape.seed<<'\n';
 for(auto& c:r.channels){auto& m=c.microphones;o<<int(m.enabled)<<' '<<m.technique<<' '<<m.width<<'\n';for(auto& v:m.mic)o<<v.profile<<' '<<v.pattern<<' '<<v.gainDb<<' '<<v.distance<<' '<<v.angle<<' '<<v.delayMs<<' '<<int(v.invert)<<'\n';}
 for(auto& c:r.channels){auto& a=c.calibration;o<<a.trimDb<<' '<<a.referenceDb<<' '<<a.ceilingDb<<' '<<int(a.guard)<<'\n';}
 for(auto& c:r.channels)for(auto& lane:c.automation){o<<lane.size();for(auto& p:lane)o<<' '<<p.step<<' '<<p.value;o<<'\n';}
 for(auto& p:r.plugins){o<<p.track<<' '<<p.slot<<' '<<std::quoted(p.description)<<' '<<std::quoted(p.state)<<' '<<p.automation.size()<<'\n';for(auto& lane:p.automation){o<<lane.index<<' '<<std::quoted(lane.name)<<' '<<std::quoted(lane.id)<<' '<<lane.points.size();for(auto& a:lane.points)o<<' '<<a.step<<' '<<a.value;o<<'\n';}}
 o<<r.clips.size()<<'\n';for(auto& c:r.clips)o<<c.track<<' '<<c.step<<' '<<std::quoted(c.path)<<' '<<c.offset<<' '<<c.length<<' '<<c.fadeIn<<' '<<c.fadeOut<<' '<<c.gain<<' '<<int(c.take)<<' '<<int(c.active)<<' '<<std::quoted(c.batch)<<' '<<std::quoted(c.date)<<' '<<c.rating<<' '<<std::quoted(c.comment)<<'\n';
 o<<std::quoted(r.log.title)<<' '<<std::quoted(r.log.artist)<<' '<<std::quoted(r.log.engineer)<<' '<<std::quoted(r.log.notes)<<' '<<r.log.stage<<' '<<r.log.checks<<' '<<r.log.entries.size()<<'\n';for(auto& e:r.log.entries)o<<std::quoted(e.date)<<' '<<std::quoted(e.text)<<'\n';
 o<<int(r.hardware.clock)<<' '<<int(r.hardware.transport)<<' '<<r.hardware.inputTrack<<' '<<r.hardware.cc<<' '<<r.hardware.ccChannel<<'\n';for(auto& c:r.channels)o<<c.midiChannel<<'\n';for(auto& c:r.clips)o<<std::quoted(c.dryPath)<<' '<<std::quoted(c.provenance)<<'\n';o<<r.mixes.size()<<'\n';for(auto& m:r.mixes){o<<std::quoted(m.name)<<'\n';writeMix(o,m.state);}for(auto& p:r.plugins)o<<std::quoted(p.comparison.states[0])<<' '<<std::quoted(p.comparison.states[1])<<'\n';o<<r.markers.size()<<'\n';for(auto& m:r.markers)o<<m.step<<' '<<std::quoted(m.name)<<'\n';for(auto& p:r.plugins)o<<p.wet<<'\n';o<<int(r.profile.era)<<' '<<int(r.profile.technique)<<'\n';o<<r.tapeSheet.capacity;for(int n:r.tapeSheet.allocation)o<<' '<<n;o<<'\n';
 o<<bool(r.generation)<<'\n';if(r.generation){auto& g=*r.generation;o<<std::quoted(g.name)<<' '<<std::quoted(g.date)<<' '<<g.reducedOn<<'\n';writeGenerationPlayback(o,g.original);writeGenerationPlayback(o,g.reduced);}
 o<<r.generationHistory.nodes.size()<<' '<<r.generationHistory.selected<<'\n';for(auto& n:r.generationHistory.nodes){o<<n.parent<<' '<<std::quoted(n.name)<<' '<<std::quoted(n.date)<<' '<<std::quoted(n.notes)<<'\n';writeGenerationPlayback(o,n.state);o<<bool(n.mix)<<'\n';if(n.mix)writeMix(o,*n.mix);o<<std::quoted(n.equipmentPath)<<'\n'; }
 if(curves)for(auto& c:r.clips)o<<int(c.inCurve)<<' '<<int(c.outCurve)<<'\n';
 auto data=o.str();if(data.size()>rackMaxBytes)throw std::runtime_error("Rack exceeds 64 MiB");return data;
}
inline Rack studioTemplate(Rack r){
 r.clips.clear();r.session.notes.clear();r.log={};r.mixes.clear();r.markers.clear();r.tapeSheet={};r.generation.reset();r.generationHistory={};
 for(auto& c:r.channels){c.committed=false;c.automation={};c.solo=false;}
 for(auto& p:r.plugins){p.automation.clear();p.comparison={};}
 validateRack(r);return r;
}
// Apply only to a clip-free session, with explicit positional mapping and the original composition retained.
inline Rack applyStudioTemplate(const Rack& setup,const Rack& current){
 validateRack(setup);validateRack(current);
 if(!setup.clips.empty()||!setup.session.notes.empty()||!current.clips.empty()||setup.channels.size()!=current.channels.size())throw std::runtime_error("Template needs a clip-free arrangement with the same channel count");
 auto result=studioTemplate(setup);result.session=current.session;result.log=current.log;result.markers=current.markers;result.tapeSheet=current.tapeSheet;
 for(size_t i=0;i<result.channels.size();i++){result.channels[i].id=current.channels[i].id;result.channels[i].name=current.channels[i].name;result.channels[i].automation=current.channels[i].automation;}
 validateRack(result);return result;
}
inline std::string recordingSheet(const Rack& r){
 validateRack(r);std::ostringstream o;o.imbue(std::locale::classic());
 o<<"ORION STUDIO / RECORDING SHEET\n"<<r.log.title<<"\nArtist: "<<r.log.artist<<"\nEngineer: "<<r.log.engineer<<"\nStage: "<<productionStages[r.log.stage]<<"\nTempo: "<<r.session.bpm<<" BPM | Bars: "<<r.session.bars<<"\n\nCHECKLIST\n";
 for(size_t i=0;i<sessionChecks.size();i++)o<<((r.log.checks&(1u<<i))?"[x] ":"[ ] ")<<sessionChecks[i]<<'\n';
 o<<"\nNOTES\n"<<r.log.notes<<"\n\nSESSION LOG\n";for(auto& e:r.log.entries)o<<e.date<<" | "<<e.text<<'\n';
 o<<"\nRECORDING CONFIGURATION\nRoom: "<<(r.room.enabled?"enabled":"bypassed")<<" | "<<r.room.width<<" x "<<r.room.depth<<" m\nTape: "<<(r.tape.enabled?"enabled":"bypassed")<<" | wow "<<r.tape.wow<<"% | flutter "<<r.tape.flutter<<"%\n";
 for(size_t i=0;i<r.channels.size();i++){auto& c=r.channels[i];o<<"\nCH "<<i+1<<" | "<<c.name<<" | "<<(c.committed?"committed":"source")<<"\nPreamp: "<<c.calibration.trimDb<<" dB | reference "<<c.calibration.referenceDb<<" dBFS | microphone locker "<<(c.microphones.enabled?"enabled":"bypassed")<<" | group "<<c.group<<"\nPerformer seed: "<<c.performer.seed<<" | enabled: "<<c.performer.enabled<<"\n";
  for(auto& v:c.microphones.mic)o<<"Mic profile "<<v.profile<<" | pattern "<<v.pattern<<" | distance "<<v.distance<<" m | angle "<<v.angle<<" deg | gain "<<v.gainDb<<" dB | delay "<<v.delayMs<<" ms\n";
  for(auto& a:r.clips)if(a.take&&a.track==int(i))o<<(a.active?"Active: ":"Archived: ")<<a.path<<" | "<<a.date<<" | rating "<<a.rating<<"/5 | "<<a.comment<<" | origin: "<<a.provenance<<(a.dryPath.empty()?"":" | dry: "+a.dryPath)<<'\n';
 }
 return o.str();
}
inline Rack readRack(const std::string& data){
 if(data.size()>rackMaxBytes)throw std::runtime_error("Rack exceeds 64 MiB");
 std::istringstream in(data);in.imbue(std::locale::classic());std::string magic,snapshot;int version=0,nt=0,np=0;Rack r;
 if(!(in>>magic>>version)||magic!="ORION_RACK"||(version!=1&&version!=2&&version!=3&&version!=4&&version!=5&&version!=6&&version!=7&&version!=8&&version!=9&&version!=10&&version!=11&&version!=12&&version!=13&&version!=14&&version!=15&&version!=16&&version!=17&&version!=18&&version!=19&&version!=20&&version!=21&&version!=22&&version!=23&&version!=24&&version!=25&&version!=26&&version!=27&&version!=28&&version!=29&&version!=30&&version!=31))throw std::runtime_error("Unknown rack format");
 if(!(in>>std::quoted(snapshot)>>r.master>>nt>>np)||nt<1||nt>16||np<0||np>(version>=10?170:version>=6?162:114))throw std::runtime_error("Invalid rack header");
 if(version>=8&&!(in>>r.ensemble))throw std::runtime_error("Invalid ensemble seed");
 if(version>=10){int legacy=0;if(!(in>>r.mastering.input>>r.mastering.output>>legacy)||(legacy!=0&&legacy!=1))throw std::runtime_error("Invalid master settings");r.mastering.legacySaturation=legacy!=0;for(auto& group:r.groups){int mute=0;if(!(in>>std::quoted(group.name)>>group.gain>>mute)||(mute!=0&&mute!=1))throw std::runtime_error("Invalid group settings");group.mute=mute!=0;}}else r.mastering.legacySaturation=true;
 std::istringstream session(snapshot);session.imbue(std::locale::classic());r.session=readSession(session);r.channels.resize(nt);r.plugins.resize(np);
 for(auto& c:r.channels){int m=0,s=0;if(!(in>>std::quoted(c.id)>>std::quoted(c.name)>>c.gain>>c.pan>>c.send>>m>>s)||(m!=0&&m!=1)||(s!=0&&s!=1))throw std::runtime_error("Invalid rack channel");c.mute=m!=0;c.solo=s!=0;if(version>=5){int take=0;if(!(in>>take)||(take!=0&&take!=1))throw std::runtime_error("Invalid committed state");c.committed=take!=0;}if(version>=10&&!(in>>c.group))throw std::runtime_error("Invalid group route");}
 if(version>=6)for(auto& c:r.channels)for(auto& layer:c.layers){int invert=0,mute=0;if(!(in>>layer.low>>layer.high>>layer.velocityLow>>layer.velocityHigh>>layer.transpose>>layer.gain>>layer.pan>>invert>>mute)||(invert!=0&&invert!=1)||(mute!=0&&mute!=1))throw std::runtime_error("Invalid layer state");layer.invert=invert!=0;layer.mute=mute!=0;}
 if(version>=7)for(auto& c:r.channels)for(auto& outputs:c.outputs)for(auto& route:outputs){int invert=0;if(!(in>>route.target>>route.gain>>route.pan>>invert)||(invert!=0&&invert!=1))throw std::runtime_error("Invalid output route");route.invert=invert!=0;}
 if(version>=8)for(auto& c:r.channels){auto& p=c.performer;int enabled=0;if(!(in>>enabled>>p.seed>>p.groove>>p.timing>>p.offset>>p.velocity>>p.phrasing>>p.length>>p.swing)||(enabled!=0&&enabled!=1))throw std::runtime_error("Invalid performer");p.enabled=enabled!=0;}
 if(version>=9)for(auto& c:r.channels)for(auto& route:c.sidechains)if(!(in>>route.source>>route.gain))throw std::runtime_error("Invalid sidechain route");
 if(version>=11)for(auto& c:r.channels)for(auto& route:c.bleed){int invert=0;if(!(in>>route.gain>>route.delayMs>>route.lowpass>>route.highpass>>route.pan>>invert)||(invert!=0&&invert!=1))throw std::runtime_error("Invalid bleed route");route.invert=invert!=0;}
 if(version>=12){int enabled=0;if(!(in>>enabled>>r.room.width>>r.room.depth>>r.room.spill>>r.room.reflection>>r.room.absorption)||(enabled!=0&&enabled!=1))throw std::runtime_error("Invalid room settings");r.room.enabled=enabled!=0;for(auto& c:r.channels){auto& p=c.placement;int source=0,mic=0;if(!(in>>source>>mic>>p.sx>>p.sy>>p.mx>>p.my>>p.angle>>p.directional>>p.isolation)||(source!=0&&source!=1)||(mic!=0&&mic!=1))throw std::runtime_error("Invalid room placement");p.source=source!=0;p.mic=mic!=0;}}else for(size_t i=0;i<r.channels.size();i++)r.channels[i].placement=defaultPlacement(int(i));
 if(version>=13){int e=0,n=0,c=0;auto& t=r.tape;if(!(in>>e>>n>>c>>t.wow>>t.flutter>>t.noiseDb>>t.crosstalkDb>>t.seed)||(e!=0&&e!=1)||(n!=0&&n!=1)||(c!=0&&c!=1))throw std::runtime_error("Invalid tape state");t.enabled=e!=0;t.noise=n!=0;t.crosstalk=c!=0;}
 if(version>=14)for(auto& c:r.channels){auto& m=c.microphones;int e=0;if(!(in>>e>>m.technique>>m.width)||(e!=0&&e!=1))throw std::runtime_error("Invalid microphone settings");m.enabled=e!=0;for(auto& v:m.mic){int inv=0;if(!(in>>v.profile>>v.pattern>>v.gainDb>>v.distance>>v.angle>>v.delayMs>>inv)||(inv!=0&&inv!=1))throw std::runtime_error("Invalid microphone voice");v.invert=inv!=0;}}
 if(version>=15)for(auto& c:r.channels){auto& a=c.calibration;int guard=0;if(!(in>>a.trimDb>>a.referenceDb>>a.ceilingDb>>guard)||(guard!=0&&guard!=1))throw std::runtime_error("Invalid soundcheck state");a.guard=guard!=0;}
 if(version>=2)for(auto& c:r.channels)for(auto& lane:c.automation){int count=0;if(!(in>>count)||count<0||count>256)throw std::runtime_error("Invalid automation length");lane.resize(size_t(count));for(auto& p:lane)if(!(in>>p.step>>p.value))throw std::runtime_error("Invalid automation point");}
 for(auto& p:r.plugins){if(!(in>>p.track>>p.slot>>std::quoted(p.description)>>std::quoted(p.state)))throw std::runtime_error("Invalid rack plugin");if(version<10&&p.track< -1)throw std::runtime_error("Invalid legacy group slot");if(version<6&&p.slot>6)throw std::runtime_error("Invalid legacy plugin slot");if(version>=3){int count=0;if(!(in>>count)||count<0||count>32)throw std::runtime_error("Invalid parameter lane count");p.automation.resize(size_t(count));for(auto& lane:p.automation){int n=0;if(!(in>>lane.index>>std::quoted(lane.name)>>std::quoted(lane.id)>>n)||n<1||n>256)throw std::runtime_error("Invalid parameter lane");lane.points.resize(size_t(n));for(auto& a:lane.points)if(!(in>>a.step>>a.value))throw std::runtime_error("Invalid parameter point");}}}
 if(version>=4){int count=0;if(!(in>>count)||count<0||count>int(clipLimit))throw std::runtime_error("Invalid clip count");r.clips.resize(size_t(count));for(auto& c:r.clips){if(!(in>>c.track>>c.step>>std::quoted(c.path)>>c.offset>>c.length>>c.fadeIn>>c.fadeOut>>c.gain))throw std::runtime_error("Invalid audio clip data");if(version>=5){int take=0;if(!(in>>take)||(take!=0&&take!=1))throw std::runtime_error("Invalid take state");c.take=take!=0;}if(version>=16){int active=0;if(!(in>>active>>std::quoted(c.batch)>>std::quoted(c.date)>>c.rating>>std::quoted(c.comment))||(active!=0&&active!=1))throw std::runtime_error("Invalid take metadata");c.active=active!=0;}}}
 if(version>=17){auto& l=r.log;int count=0;if(!(in>>std::quoted(l.title)>>std::quoted(l.artist)>>std::quoted(l.engineer)>>std::quoted(l.notes)>>l.stage>>l.checks>>count)||count<0||count>128)throw std::runtime_error("Invalid session log");l.entries.resize(size_t(count));for(auto& e:l.entries)if(!(in>>std::quoted(e.date)>>std::quoted(e.text)))throw std::runtime_error("Invalid log entry");}
 if(version>=18){int clock=0,transport=0;auto& h=r.hardware;if(!(in>>clock>>transport>>h.inputTrack>>h.cc>>h.ccChannel)||(clock!=0&&clock!=1)||(transport!=0&&transport!=1))throw std::runtime_error("Invalid hardware configuration");h.clock=clock!=0;h.transport=transport!=0;for(auto& c:r.channels)if(!(in>>c.midiChannel))throw std::runtime_error("Invalid MIDI route");}
 if(version>=19)for(auto& c:r.clips)if(!(in>>std::quoted(c.dryPath)>>std::quoted(c.provenance)))throw std::runtime_error("Invalid recording provenance");
 if(version>=20){size_t count=0;if(!(in>>count)||count>mixSnapshotLimit)throw std::runtime_error("Invalid named mix count");for(size_t i=0;i<count;i++){NamedMix m;if(!(in>>std::quoted(m.name)))throw std::runtime_error("Invalid mix name");m.state=readMix(in,r.channels.size());r.mixes.push_back(std::move(m));}}
 if(version>=21)for(auto& p:r.plugins)if(!(in>>std::quoted(p.comparison.states[0])>>std::quoted(p.comparison.states[1])))throw std::runtime_error("Invalid plugin A/B state");
 if(version>=22){size_t count=0;if(!(in>>count)||count>rehearsalMarkerLimit)throw std::runtime_error("Invalid marker count");for(size_t i=0;i<count;i++){RehearsalMarker m;if(!(in>>m.step>>std::quoted(m.name)))throw std::runtime_error("Invalid rehearsal marker");r.markers.push_back(std::move(m));}}
 if(version>=23)for(auto& p:r.plugins)if(!(in>>p.wet))throw std::runtime_error("Invalid insert wet level");
 if(version>=24){int era=0,technique=0;if(!(in>>era>>technique)||era<0||era>=int(studioEras.size())||technique<0||technique>=int(productionTechniques.size()))throw std::runtime_error("Invalid studio profile");r.profile={StudioEra(era),ProductionTechnique(technique)};}
 if(version>=25){if(!(in>>r.tapeSheet.capacity))throw std::runtime_error("Invalid tape sheet");for(auto& n:r.tapeSheet.allocation)if(!(in>>n))throw std::runtime_error("Invalid tape allocation");}
 if(version>=26&&readGenerationFlag(in)){GenerationPair g;if(!(in>>std::quoted(g.name)>>std::quoted(g.date)))throw std::runtime_error("Invalid generation metadata");g.reducedOn=readGenerationFlag(in);g.original=readGenerationPlayback(in);g.reduced=readGenerationPlayback(in);r.generation=std::move(g);}
 if(version>=27){size_t count=0;if(!(in>>count>>r.generationHistory.selected)||count>generationHistoryLimit)throw std::runtime_error("Invalid generation history header");for(size_t i=0;i<count;i++){GenerationNode n;if(!(in>>n.parent>>std::quoted(n.name)>>std::quoted(n.date)))throw std::runtime_error("Invalid generation node");if(version>=28&&!(in>>std::quoted(n.notes)))throw std::runtime_error("Invalid generation notes");n.state=readGenerationPlayback(in);if(version>=29&&readGenerationFlag(in))n.mix=readMix(in,r.channels.size());if(version>=30&&!(in>>std::quoted(n.equipmentPath)))throw std::runtime_error("Invalid generation equipment reference");r.generationHistory.nodes.push_back(std::move(n));}}else if(r.generation)r.generationHistory=generationHistoryFromPair(*r.generation);
 if(version>=31)for(auto& c:r.clips){int a=0,b=0;if(!(in>>a>>b)||a<0||a>2||b<0||b>2)throw std::runtime_error("Invalid clip fade curves");c.inCurve=FadeCurve(a);c.outCurve=FadeCurve(b);}
 std::string extra;if(in>>extra)throw std::runtime_error("Unexpected rack data");validateRack(r);return r;
}
}
