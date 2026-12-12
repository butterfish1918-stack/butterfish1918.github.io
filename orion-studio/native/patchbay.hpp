#pragma once
#include "output_routes.hpp"
#include "sidechain.hpp"
#include <array>
#include <string>
#include <vector>
namespace orion {
enum class PatchState {Empty,Ready,Unavailable,Deferred};
struct PatchSlot {std::string name;PatchState state=PatchState::Empty;int latency=0,keyChannels=0;std::array<int,8> buses{};};
struct PatchChannel {
 std::string name;bool committed=false,hasTake=false;int group=-1;float send=0;
 std::array<PatchSlot,4> instruments,recording;std::array<PatchSlot,2> mix;
 std::array<OutputRoutes,4> outputs;std::array<Sidechain,2> keys{};
};
struct PatchSnapshot {
 std::vector<PatchChannel> channels;std::array<std::string,4> groupNames;std::array<std::array<PatchSlot,2>,4> groupFx;std::array<PatchSlot,2> master;
 std::array<std::array<bool,16>,16> dependencies{};bool room=false,tape=false;int totalLatency=-1;
};
inline std::string patchName(const PatchSnapshot& p,int track){
 if(track<0||track>=int(p.channels.size()))return "Invalid destination";
 return "Track "+std::to_string(track+1)+(p.channels[track].name.empty()?"":" / "+p.channels[track].name);
}
inline std::vector<std::string> patchWarnings(const PatchSnapshot& p){
 std::vector<std::string> issues;int n=int(p.channels.size());
 auto check=[&](const PatchSlot& s,std::string prefix){if(s.state==PatchState::Deferred||s.state==PatchState::Unavailable)issues.push_back(prefix+": "+(s.state==PatchState::Deferred?"deferred":"unavailable")+" plugin "+s.name);};
 for(int i=0;i<n;i++){auto& c=p.channels[i];auto prefix=patchName(p,i);
 if(c.committed&&!c.hasTake)issues.push_back(prefix+": committed without active take");
 for(int k=0;k<4;k++){auto& sl=c.instruments[k];check(sl,prefix+" instrument "+std::to_string(k+1));check(c.recording[k],prefix+" recording insert "+std::to_string(k+1));
 if(c.committed||sl.state!=PatchState::Ready)continue;
 for(int b=0;b<8;b++){int dest=outputTarget(c.outputs[k][b],i);if(dest==-1)continue;auto route=prefix+" layer "+std::to_string(k+1)+" output "+std::to_string(b+1);
 if(dest<0||dest>=n)issues.push_back(route+": invalid destination");else if(sl.buses[b]!=1&&sl.buses[b]!=2)issues.push_back(route+": output unavailable");else if(p.channels[dest].committed)issues.push_back(route+": destination is committed; live signal suppressed");}}
 for(int k=0;k<2;k++){auto& sl=c.mix[k];check(sl,prefix+" mix insert "+std::to_string(k+1));auto source=c.keys[k].source;if(source>=0&&(source>=n||source==i||sl.state!=PatchState::Ready||sl.keyChannels<1||sl.keyChannels>2))issues.push_back(prefix+" mix insert "+std::to_string(k+1)+": assigned sidechain unavailable");}
 }
 for(int g=0;g<4;g++)for(int k=0;k<2;k++)check(p.groupFx[g][k],"Group "+std::to_string(g+1)+" insert "+std::to_string(k+1));
 for(int k=0;k<2;k++)check(p.master[k],"Master insert "+std::to_string(k+1));
 if(p.totalLatency<0)issues.push_back("Latency plan unavailable or exceeds supported bounds");
 return issues;
}
}
