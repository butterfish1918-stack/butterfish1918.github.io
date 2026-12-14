#pragma once
#include "engine.hpp"
#include "layers.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace orion {
// Independent MIDI timeline for the native host. Construct outside audio callback.
struct MidiEvent {
 uint64_t frame=0;uint8_t status=0,data1=0,data2=0;
};
class MidiTimeline {
 std::vector<MidiEvent> events;size_t next=0;uint64_t cursor=0;
 public:
 void load(const Session& s,int track,double sr,const LayerSettings& layer=LayerSettings{},const Performer& performer=Performer{},uint32_t ensemble=1977) {
  validate(s);validateLayer(layer);validatePerformer(performer);
  if(track<0||track>=int(s.tracks.size())||!std::isfinite(sr)||sr<8000||sr>192000)throw std::runtime_error("Invalid MIDI track or rate");
  std::vector<MidiEvent> staged;
  // This prototype uses one MIDI channel and rounds microtones to semitones.
  struct Note {uint64_t start,end;int pitch,vel;};std::vector<Note> notes;
  for(auto& n:s.notes)if(n.track==track){int p=std::clamp(int(std::lround(n.pitch+n.cents/100.)),0,127);auto played=performNote(performer,ensemble,track,n.step,n.duration,n.pitch,n.velocity,sr,s.bpm,s.bars*16);p=layerPitch(layer,p,played.velocity);if(p<0)continue;notes.push_back({played.start,played.end,p,played.velocity});}
  std::stable_sort(notes.begin(),notes.end(),[](auto& a,auto& b){return a.start<b.start;});
  // Retrigger overlapping same-pitch notes without an old note-off cutting the new one.
  std::array<int,128> last;last.fill(-1);
  for(size_t i=0;i<notes.size();i++){auto& n=notes[i];int prev=last[n.pitch];if(prev>=0&&notes[prev].end>n.start)notes[prev].end=n.start;last[n.pitch]=int(i);}
  staged.reserve(notes.size()*2);
  for(auto& n:notes)if(n.end>n.start){staged.push_back({n.start,0x90,uint8_t(n.pitch),uint8_t(n.vel)});staged.push_back({n.end,0x80,uint8_t(n.pitch),0});}
  std::stable_sort(staged.begin(),staged.end(),[](auto& a,auto& b){return a.frame==b.frame?a.status<b.status:a.frame<b.frame;});events.swap(staged);reset();
 }
 void reset() noexcept {next=0;cursor=0;}
 // The sink may allocate or throw (e.g. JUCE MidiBuffer). Propagate to the host fault boundary.
 template<class Emit> void block(int count,Emit&& emit) {
  if(count<=0)return;uint64_t end=cursor+uint64_t(count);
  while(next<events.size()&&events[next].frame<end){auto& e=events[next];if(e.frame>=cursor)emit(e,int(e.frame-cursor));++next;}
  cursor=end;
 }
 bool done()const noexcept{return next==events.size();}
 size_t size()const noexcept{return events.size();}
};
}
