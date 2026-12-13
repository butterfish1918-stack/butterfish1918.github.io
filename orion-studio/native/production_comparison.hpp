#pragma once
#include "generation_equipment.hpp"
namespace orion {
inline std::string productionComparison(const GenerationNode& a,const GenerationNode& b,const std::vector<ClipSpec>& clips,const std::vector<std::string>& names){
 validateGenerationPlayback(a.state,names.size(),clips);validateGenerationPlayback(b.state,names.size(),clips);
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::fixed<<std::setprecision(2);
 o<<"A: "<<a.name<<"\n"<<a.notes<<"\nB: "<<b.name<<"\n"<<b.notes<<"\n\nRECORDING DIFFERENCES (A -> B)\n";
 if(a.state.sheet.capacity!=b.state.sheet.capacity)o<<"Tape capacity: "<<a.state.sheet.capacity<<" -> "<<b.state.sheet.capacity<<"\n";
 size_t changes=0;
 for(size_t i=0;i<names.size();i++){
  auto& x=a.state;auto& y=b.state;
  if(x.sheet.allocation[i]!=y.sheet.allocation[i]||x.mute[i]!=y.mute[i]||x.solo[i]!=y.solo[i]||x.committed[i]!=y.committed[i]){
   ++changes;o<<i+1<<" "<<names[i]<<": tape "<<x.sheet.allocation[i]<<" -> "<<y.sheet.allocation[i]<<", mute "<<x.mute[i]<<" -> "<<y.mute[i]<<", solo "<<x.solo[i]<<" -> "<<y.solo[i]<<", committed "<<x.committed[i]<<" -> "<<y.committed[i]<<"\n";
  }
 }
 for(size_t i=0;i<clips.size();i++)if(a.state.active[i]!=b.state.active[i]){++changes;o<<"Take "<<clips[i].path<<": "<<(a.state.active[i]?"active":"inactive")<<" -> "<<(b.state.active[i]?"active":"inactive")<<"\n";}
 if(!changes&&a.state.sheet.capacity==b.state.sheet.capacity)o<<"No recording differences.\n";
 o<<"\nMIXER DIFFERENCES\n";
 if(!a.mix||!b.mix)o<<"A saved mixer: "<<bool(a.mix)<<" / B saved mixer: "<<bool(b.mix)<<"\nBoth snapshots required for comparison.\n";
 else{validateGenerationMix(*a.mix,a.state,names.size());validateGenerationMix(*b.mix,b.state,names.size());auto& x=*a.mix;auto& y=*b.mix;bool changed=false;
  for(size_t i=0;i<names.size();i++){auto& p=x.channels[i];auto& q=y.channels[i];if(p.gain!=q.gain||p.pan!=q.pan||p.send!=q.send||p.group!=q.group){changed=true;o<<i+1<<" "<<names[i]<<": gain "<<p.gain<<" -> "<<q.gain<<", pan "<<p.pan<<" -> "<<q.pan<<", send "<<p.send<<" -> "<<q.send<<", group "<<p.group<<" -> "<<q.group<<"\n";}}
  for(size_t i=0;i<x.groups.size();i++){auto& p=x.groups[i];auto& q=y.groups[i];if(p.name!=q.name||p.gain!=q.gain||p.mute!=q.mute){changed=true;o<<"Group "<<i+1<<": "<<p.name<<" -> "<<q.name<<", gain "<<p.gain<<" -> "<<q.gain<<", mute "<<p.mute<<" -> "<<q.mute<<"\n";}}
  if(x.master!=y.master||x.mastering.input!=y.mastering.input||x.mastering.output!=y.mastering.output||x.mastering.legacySaturation!=y.mastering.legacySaturation){changed=true;o<<"Master gain "<<x.master<<" -> "<<y.master<<", input "<<x.mastering.input<<" -> "<<y.mastering.input<<", output "<<x.mastering.output<<" -> "<<y.mastering.output<<", legacy saturation "<<x.mastering.legacySaturation<<" -> "<<y.mastering.legacySaturation<<"\n";}
  if(!changed)o<<"No mixer level, group or master differences. Mute and solo differences are reported above.\n";
 }
 return o.str();
}
inline std::string equipmentComparison(const Rack& a,const Rack& b){
 validateGenerationEquipment(a);validateGenerationEquipment(b);std::ostringstream o;
 using Key=std::pair<int,int>;std::map<Key,const RackPlugin*> x,y;std::set<Key> keys;
 for(auto& p:a.plugins){Key k{p.track,p.slot};x[k]=&p;keys.insert(k);}for(auto& p:b.plugins){Key k{p.track,p.slot};y[k]=&p;keys.insert(k);}
 size_t changed=0;for(auto& k:keys){auto p=x.count(k)?x[k]:nullptr;auto q=y.count(k)?y[k]:nullptr;
 if(!p||!q||p->description!=q->description||p->state!=q->state||p->wet!=q->wet||p->comparison.states!=q->comparison.states){++changed;o<<"Rack track "<<k.first<<" / slot "<<k.second<<": "<<(!p?"added":!q?"removed":p->description!=q->description?"descriptor changed":"state, wet mix or A/B changed")<<"\n";}}
 if(!changed)o<<"No plugin descriptor, stored state, wet mix or A/B differences detected.\n";
 o<<"Room enabled: "<<a.room.enabled<<" -> "<<b.room.enabled<<"\nTape enabled: "<<a.tape.enabled<<" -> "<<b.tape.enabled<<"\n";
 o<<"Full room, microphone, routing and automation differences are not enumerated.\n";return o.str();
}
}
