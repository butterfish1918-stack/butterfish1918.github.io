#pragma once
#include "era_desk.hpp"
namespace orion {
// A production method is independent of era. These are prompts and explicit
// shortcuts, not presets; none of these descriptors changes engine state.
struct MethodStage {
 const char* title;
 const char* task;
 std::array<DeskTool,3> tools;
};
struct MethodAssistant {std::array<MethodStage,3> stages;};
inline constexpr std::array<MethodAssistant,8> methodAssistants{{
 {{{{"Prepare","Confirm sources, gain staging and recording space.",{DT::Layers,DT::Room,DT::Soundcheck}},
    {"Capture","Choose the recording chain and archive policy before printing.",{DT::Insert,DT::RecordDesk,DT::Setups}},
    {"Review","Compare takes and decide what to commit or revise.",{DT::Compare,DT::Takes,DT::Mix}}}}},
 {{{{"Layer the arrangement","Plan distinct doubled parts and registers; avoid identical copies.",{DT::Layers,DT::Timeline,DT::Groups}},
    {"Shared acoustic space","Review room, microphone placement and intentional spill.",{DT::Room,DT::Mic,DT::Bleed}},
    {"Commit and balance","Capture layers, audition the combined sound and check mono compatibility.",{DT::RecordDesk,DT::Compare,DT::Monitor}}}}},
 {{{{"Ensemble layout","Agree seating, microphone separation and desired spill.",{DT::Room,DT::Mic,DT::Bleed}},
    {"Synchronize the performance","Check shared timing, monitor balance and levels.",{DT::Click,DT::Monitor,DT::Soundcheck}},
    {"Capture together","Record a synchronized pass and compare whole takes before comping.",{DT::RecordDesk,DT::Compare,DT::Comp}}}}},
 {{{{"Choose a small mic setup","Choose the fewest useful microphones and listen for room balance.",{DT::Mic,DT::Room,DT::Soundcheck}},
    {"Keep the chain simple","Review inserts and monitor dynamics; avoid unnecessary processing.",{DT::Insert,DT::Monitor,DT::Setups}},
    {"Preserve the performance","Capture and compare complete takes before detailed editing.",{DT::RecordDesk,DT::Compare,DT::Takes}}}}},
 {{{{"Plan the layers","Assign parts and independent performances; reserve space for vocals.",{DT::Layers,DT::Timeline,DT::Groups}},
    {"Record successive passes","Review monitoring and capture each pass with an archive where useful.",{DT::Monitor,DT::Soundcheck,DT::RecordDesk}},
    {"Select and preserve","Compare alternatives, comp carefully and retain original takes.",{DT::Compare,DT::Comp,DT::Takes}}}}},
 {{{{"Prepare instruments","Check MIDI routing, instrument layers and external clock settings.",{DT::Hardware,DT::Layers,DT::Patchbay}},
    {"Shape and synchronize","Check rhythmic alignment, processing and monitored levels.",{DT::Click,DT::Insert,DT::Soundcheck}},
    {"Print and review","Capture performances, retain source options and compare printed results.",{DT::RecordDesk,DT::Compare,DT::Reamp}}}}},
 {{{{"Plan the signal paths","Assign groups and sends; review feedback risk before adding delay.",{DT::Groups,DT::Patchbay,DT::Insert}},
    {"Prepare effects performance","Audition send levels, automation and headroom without committing.",{DT::Mix,DT::Monitor,DT::Setups}},
    {"Capture and compare","Use the recording desk and review results; preserve original sources.",{DT::RecordDesk,DT::Compare,DT::Takes}}}}},
 {{{{"Plan sections and microphones","Choose main and spot microphone groups; consider phase and distance.",{DT::Groups,DT::Mic,DT::Room}},
    {"Check ensemble dynamics","Review spill, levels and monitoring while preserving dynamic range.",{DT::Bleed,DT::Soundcheck,DT::Monitor}},
    {"Capture coherent takes","Record synchronized passes and compare section balance before comping.",{DT::RecordDesk,DT::Compare,DT::Comp}}}}}
}};
inline const MethodAssistant& methodAssistant(StudioProfile p){
 validateStudioProfile(p);return methodAssistants.at(size_t(p.technique));
}
}
