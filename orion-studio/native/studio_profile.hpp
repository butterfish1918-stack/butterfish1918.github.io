#pragma once
#include "workspace.hpp"
#include <array>
namespace orion {
enum class StudioEra {Mono,EarlyMultitrack,Analogue1970s,Hybrid1980s,Digital1990s,Modern};
enum class ProductionTechnique {Neutral,WallOfSound,LiveEnsemble,Minimalist,Overdub,Electronic,Dub,Orchestral};
struct StudioProfile {StudioEra era=StudioEra::Analogue1970s;ProductionTechnique technique=ProductionTechnique::Neutral;};
struct EraDescriptor {const char* name;std::array<const char*,7> tabs;std::array<Workspace,7> order;Workspace home;const char* advice;};
inline constexpr std::array<EraDescriptor,6> studioEras{{
 {"Early mono / direct recording",{"Session","Performers","Recording","Discs / takes","Balance","Master","Equipment"},{Workspace::Session,Workspace::Sources,Workspace::Recording,Workspace::Mixing,Workspace::Takes,Workspace::Mastering,Workspace::Equipment},Workspace::Recording,"Prepare the ensemble and balance before recording; audition the mono result deliberately."},
 {"Early multitrack / 1960s",{"Session","Sources","Tape desk","Tape edits","Console","Master","Patchbay"},{Workspace::Session,Workspace::Sources,Workspace::Recording,Workspace::Takes,Workspace::Mixing,Workspace::Mastering,Workspace::Equipment},Workspace::Recording,"Plan track assignments, overdubs and group balances before committing."},
 {"Analogue multitrack / 1970s",{"Session","Sources","Recording","Takes / audio","Mixing","Mastering","Equipment"},{Workspace::Session,Workspace::Sources,Workspace::Recording,Workspace::Takes,Workspace::Mixing,Workspace::Mastering,Workspace::Equipment},Workspace::Recording,"Perform, soundcheck, capture dry and wet takes, review, then mix."},
 {"Hybrid studio / 1980s",{"Session","MIDI / sources","Tracking","Tape / takes","Console","Master","Rack / patch"},{Workspace::Session,Workspace::Sources,Workspace::Equipment,Workspace::Recording,Workspace::Takes,Workspace::Mixing,Workspace::Mastering},Workspace::Sources,"Prepare electronic instruments and external synchronization before tracking."},
 {"Digital studio / 1990s",{"Session","Sources","Record","Edit / takes","Mix","Master","Processors"},{Workspace::Session,Workspace::Sources,Workspace::Recording,Workspace::Takes,Workspace::Mixing,Workspace::Equipment,Workspace::Mastering},Workspace::Takes,"Record and organise takes before detailed digital editing and mix recall."},
 {"Modern DAW / hybrid",{"Project","Instruments","Capture","Timeline / takes","Mix","Master","Plugins / routing"},{Workspace::Session,Workspace::Takes,Workspace::Sources,Workspace::Recording,Workspace::Mixing,Workspace::Equipment,Workspace::Mastering},Workspace::Takes,"Use the timeline, non-destructive comping, automation and flexible recall."}
}};
struct TechniqueDescriptor {const char* name;const char* advice;};
inline constexpr std::array<TechniqueDescriptor,8> productionTechniques{{
 {"Neutral / user defined","No production method imposed."},
 {"Wall of Sound","Plan doubled instruments, shared acoustic space, layered arrangements and a deliberate mono balance."},
 {"Live ensemble","Prioritise shared timing, room capture, spill relationships and synchronized takes."},
 {"Minimalist recording","Use few microphones and inserts; retain dynamics and spatial detail."},
 {"Layered overdubbing","Organise successive performance layers and preserve alternative takes."},
 {"Electronic production","Plan MIDI layers, rhythmic precision, synthesis and deliberate processing."},
 {"Dub / effects performance","Plan sends, echo and delay, intentional dropouts and performed mixing."},
 {"Orchestral / acoustic","Prioritise coherent microphone groups, dynamic range and section balance."}
}};
inline void validateStudioProfile(StudioProfile p){
 if(int(p.era)<0||int(p.era)>=int(studioEras.size())||int(p.technique)<0||int(p.technique)>=int(productionTechniques.size()))throw std::runtime_error("Invalid studio workflow profile");
}
inline const EraDescriptor& studioEra(StudioProfile p){validateStudioProfile(p);return studioEras[size_t(p.era)];}
inline const TechniqueDescriptor& productionTechnique(StudioProfile p){validateStudioProfile(p);return productionTechniques[size_t(p.technique)];}
struct WorkspaceGuide {const char* purpose;const char* nextTask;};
inline constexpr std::array<WorkspaceGuide,7> workspaceGuides{{
 {"Project preparation","Open or save a project; choose studio era and production method."},
 {"Performance sources","Prepare MIDI, instrument layers and output routing."},
 {"Recording desk","Check gain and routing, rehearse, then print dry/wet takes."},
 {"Recording review","Audition, edit, comp and manage recording generations."},
 {"Mixing console","Balance committed takes, groups, sends and mixing inserts."},
 {"Mastering / delivery","Check monitoring and gain, apply mastering and capture output."},
 {"Equipment and routing","Inspect plugins, insert chains, presets and patchbay."}
}};
inline size_t workspacePosition(StudioProfile p,Workspace w){
 auto& order=studioEra(p).order;auto it=std::find(order.begin(),order.end(),w);if(it==order.end())throw std::runtime_error("Invalid workspace");return size_t(it-order.begin());
}
inline Workspace adjacentWorkspace(StudioProfile p,Workspace w,int direction){
 auto pos=int(workspacePosition(p,w));if(direction!=1&&direction!=-1)throw std::runtime_error("Invalid navigation direction");return studioEra(p).order[size_t(std::clamp(pos+direction,0,6))];
}
}
