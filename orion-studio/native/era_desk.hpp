#pragma once
#include "studio_profile.hpp"
#include <cstdint>
namespace orion {
enum class DeskTool {Room,Mic,Bleed,Soundcheck,Tape,RecordDesk,Rehearse,Monitor,Layers,Hardware,Patchbay,Timeline,Takes,Compare,Reamp,Groups,Mix,Setups,Library,Comp,Click,Insert};
inline constexpr std::array<const char*,22> deskToolNames{"Live room","Mic locker","Spill","Soundcheck","Tape machine","Recording desk","Rehearse","Control room","Instrument layers","Hardware MIDI","Patchbay","Audio timeline","Take archive","Compare takes","Reamp batch","Group buses","Mixing workspace","Recording setups","Plugin library","Graphical comp","Monitor click","Insert chain"};
struct EraDesk {const char* name;uint32_t accent;std::array<int,3> capacity;std::array<const char*,3> stages;std::array<DeskTool,9> tools;};
using DT=DeskTool;
inline constexpr std::array<EraDesk,6> eraDesks{{
 {"Direct recording desk",0xffb9a078,{0,1,2},{"Ensemble and room","Balance and rehearsal","Record and review"},{DT::Room,DT::Mic,DT::Bleed,DT::Soundcheck,DT::Monitor,DT::Rehearse,DT::RecordDesk,DT::Takes,DT::Compare}},
 {"Early multitrack tape desk",0xffb6a374,{0,4,8},{"Track allocation","Tape and overdubs","Tape edits and balance"},{DT::Layers,DT::Patchbay,DT::Groups,DT::Tape,DT::Soundcheck,DT::Rehearse,DT::RecordDesk,DT::Comp,DT::Mix}},
 {"Analogue multitrack studio",0xffb5a06f,{0,8,16},{"Live room and microphones","Recording rack and tape","Review and mix"},{DT::Room,DT::Mic,DT::Soundcheck,DT::Insert,DT::Tape,DT::RecordDesk,DT::Compare,DT::Setups,DT::Mix}},
 {"Hybrid MIDI and tape studio",0xff83a7a6,{0,8,16},{"MIDI and equipment","Tracking","Console and recall"},{DT::Hardware,DT::Layers,DT::Patchbay,DT::Click,DT::Tape,DT::RecordDesk,DT::Groups,DT::Setups,DT::Reamp}},
 {"Digital multitrack workstation",0xff8da8b9,{0,8,16},{"Capture","Editing workstation","Digital processing"},{DT::Soundcheck,DT::RecordDesk,DT::Takes,DT::Timeline,DT::Comp,DT::Compare,DT::Insert,DT::Mix,DT::Setups}},
 {"Contemporary production desk",0xff8eae96,{0,8,16},{"Arrange and capture","Non-destructive editing","Processing and routing"},{DT::Timeline,DT::Layers,DT::RecordDesk,DT::Comp,DT::Compare,DT::Reamp,DT::Patchbay,DT::Library,DT::Mix}}
}};
inline const EraDesk& eraDesk(StudioProfile p){validateStudioProfile(p);return eraDesks[size_t(p.era)];}
inline bool validCapacityGuide(const EraDesk& d,int n){return std::find(d.capacity.begin(),d.capacity.end(),n)!=d.capacity.end();}
inline const char* deskToolName(DeskTool t){return deskToolNames.at(size_t(t));}
}
