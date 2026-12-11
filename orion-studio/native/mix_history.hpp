#pragma once
#include "mastering.hpp"
#include "groups.hpp"
#include <vector>
#include <iomanip>
#include <sstream>
namespace orion {
struct MixChannelState {float gain=.55f,pan=0,send=0;bool mute=false,solo=false;int group=-1;};
struct MixState {std::vector<MixChannelState> channels;float master=.7f;MasterSettings mastering;std::array<GroupSettings,groupCount> groups;};
struct NamedMix {std::string name;MixState state;};
constexpr size_t mixHistoryLimit=64,mixSnapshotLimit=16;
inline void validateMix(const MixState& s,size_t tracks){
 if(tracks<1||tracks>16||s.channels.size()!=tracks||!std::isfinite(s.master)||s.master<0||s.master>1)throw std::runtime_error("Invalid mix state");
 validateMaster(s.mastering);for(auto& g:s.groups)validateGroup(g);
 for(auto& c:s.channels){if(!std::isfinite(c.gain)||c.gain<0||c.gain>1.5f||!std::isfinite(c.pan)||c.pan< -1||c.pan>1||!std::isfinite(c.send)||c.send<0||c.send>1)throw std::runtime_error("Invalid mix channel");validateGroupRoute(c.group);}
}
inline void writeMix(std::ostream& out,const MixState& s){
 validateMix(s,s.channels.size());out<<s.channels.size()<<' '<<s.master<<' '<<s.mastering.input<<' '<<s.mastering.output<<' '<<int(s.mastering.legacySaturation)<<'\n';
 for(auto& g:s.groups)out<<std::quoted(g.name)<<' '<<g.gain<<' '<<int(g.mute)<<'\n';
 for(auto& c:s.channels)out<<c.gain<<' '<<c.pan<<' '<<c.send<<' '<<int(c.mute)<<' '<<int(c.solo)<<' '<<c.group<<'\n';
}
inline MixState readMix(std::istream& in,size_t tracks){
 MixState s;size_t n=0;int legacy=0;if(!(in>>n>>s.master>>s.mastering.input>>s.mastering.output>>legacy)||n!=tracks||tracks<1||tracks>16||(legacy!=0&&legacy!=1))throw std::runtime_error("Invalid mix snapshot header");s.mastering.legacySaturation=legacy!=0;
 for(auto& g:s.groups){int m=0;if(!(in>>std::quoted(g.name)>>g.gain>>m)||(m!=0&&m!=1))throw std::runtime_error("Invalid snapshot group");g.mute=m!=0;}
 s.channels.resize(n);for(auto& c:s.channels){int m=0,o=0;if(!(in>>c.gain>>c.pan>>c.send>>m>>o>>c.group)||(m!=0&&m!=1)||(o!=0&&o!=1))throw std::runtime_error("Invalid snapshot channel");c.mute=m!=0;c.solo=o!=0;}
 validateMix(s,tracks);return s;
}
inline bool sameMix(const MixState& a,const MixState& b){std::ostringstream x,y;x<<std::setprecision(17);y<<std::setprecision(17);writeMix(x,a);writeMix(y,b);return x.str()==y.str();}
struct MixHistory{
 std::vector<MixState> past,future;
 void clear(){past.clear();future.clear();}
 static void push(std::vector<MixState>& v,MixState s){if(v.size()==mixHistoryLimit)v.erase(v.begin());v.push_back(std::move(s));}
 void record(MixState s){if(past.empty()||!sameMix(past.back(),s))push(past,std::move(s));future.clear();}
 bool undo(const MixState& current,MixState& next){while(!past.empty()&&sameMix(past.back(),current))past.pop_back();if(past.empty())return false;push(future,current);next=std::move(past.back());past.pop_back();return true;}
 bool redo(const MixState& current,MixState& next){if(future.empty())return false;push(past,current);next=std::move(future.back());future.pop_back();return true;}
};
inline void validateNamedMixes(const std::vector<NamedMix>& snapshots,size_t tracks){
 if(snapshots.size()>mixSnapshotLimit)throw std::runtime_error("Too many named mix snapshots");
 for(size_t i=0;i<snapshots.size();i++){auto& n=snapshots[i];if(n.name.empty()||n.name.size()>100)throw std::runtime_error("Invalid mix snapshot name");for(size_t j=0;j<i;j++)if(snapshots[j].name==n.name)throw std::runtime_error("Duplicate mix snapshot name");validateMix(n.state,tracks);}
}
}
