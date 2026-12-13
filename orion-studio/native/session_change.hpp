#pragma once
#include <cstdint>
namespace orion {
struct SessionChange {
 bool baseline=false,compositionKnown=false,compositionChanged=false,nativeKnown=false,nativeChanged=false,pluginChanged=false,checked=false,failed=false;
 uint64_t structural=0,full=0;
 void clear()noexcept{*this=SessionChange{};}
 void confirm(uint64_t s,uint64_t f)noexcept{clear();baseline=true;structural=s;full=f;}
 void composition(bool changed)noexcept{compositionKnown=true;compositionChanged=changed;if(changed)checked=false;}
 void native(uint64_t value)noexcept{nativeKnown=true;nativeChanged=value!=structural;if(nativeChanged)checked=false;}
 void verify(uint64_t value)noexcept{checked=true;pluginChanged=value!=full;}
 enum class State {Unsaved,Checking,Saving,Modified,Failed,MatchAtCheck,Unverified};
 State state(bool saving,bool checking)const noexcept{
  if(saving)return State::Saving;if(checking)return State::Checking;if(failed)return State::Failed;if(!baseline)return State::Unsaved;
  if(compositionChanged||nativeChanged||pluginChanged)return State::Modified;
  if(checked&&compositionKnown&&nativeKnown)return State::MatchAtCheck;
  return State::Unverified;
 }
};
}
