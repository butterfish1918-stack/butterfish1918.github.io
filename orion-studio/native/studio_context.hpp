#pragma once
#include "workspace.hpp"
#include <vector>
namespace orion {
enum class StudioAction {OpenSession,Diagnostics,Library,PluginEditor,Inventory,Layers,Outputs,Soundcheck,Preflight,RecordConsole,Takes,Timeline,Comp,BatchReview,InsertChain,EffectAudition,Sidechain,Groups,ControlRoom,MixHistory,Patchbay,PluginComparison};
inline const char* studioActionName(StudioAction a){
 constexpr const char* names[]={"Open arrangement","Diagnostics","Plugin library","Plugin editor","Plugin inventory","Instrument layers","Instrument outputs","Soundcheck","Recording preflight","Recording console","Takes / review","Audio timeline","Graphical comp","Batch review","Insert chain","Effect audition","External sidechain","Group buses","Control room","Mix history","Patchbay","Plugin A/B"};
 auto i=size_t(a);if(i>=sizeof(names)/sizeof(*names))throw std::runtime_error("Invalid studio action");return names[i];
}
struct StudioContext {Workspace workspace=Workspace::Session;bool loaded=false,committed=false,hasTakes=false,linked=false;int slot=0;bool ready=false,deferred=false,busy=false;};
inline std::vector<StudioAction> studioActions(const StudioContext& c){
 using A=StudioAction;std::vector<A> out;
 auto add=[&](A a){if(std::find(out.begin(),out.end(),a)==out.end())out.push_back(a);};
 if(c.busy)return {A::Diagnostics};
 if(!c.loaded)return {A::OpenSession,A::Library,A::Diagnostics};
 bool synth=c.slot==1||(c.slot>=10&&c.slot<=12),mix=c.slot==2||c.slot==3,rec=c.slot>=6&&c.slot<=9,master=c.slot==4||c.slot==5,group=c.slot>=20&&c.slot<28,effect=mix||rec||master||group;
 switch(c.workspace){
 case Workspace::Session:add(A::Preflight);add(A::Patchbay);add(A::Diagnostics);break;
 case Workspace::Sources:if(c.committed){add(A::Takes);}else if(synth){add(A::Layers);if(c.ready)add(A::Outputs);}add(A::Library);break;
 case Workspace::Recording:if(c.committed)add(A::Takes);else{add(A::Soundcheck);add(A::RecordConsole);}add(A::Preflight);break;
 case Workspace::Takes:add(A::Timeline);if(c.hasTakes){add(A::Takes);add(A::Comp);if(c.linked)add(A::BatchReview);}break;
 case Workspace::Mixing:if(mix&&c.ready)add(A::Sidechain);add(A::Groups);add(A::MixHistory);break;
 case Workspace::Mastering:add(A::ControlRoom);add(A::MixHistory);break;
 case Workspace::Equipment:add(A::Patchbay);add(A::Library);break;
 }
 if(c.deferred)add(A::Inventory);
 else if(c.ready){add(A::PluginEditor);if(effect){add(A::InsertChain);add(A::EffectAudition);}add(A::PluginComparison);}
 else if(synth||effect)add(A::Library);
 add(A::Diagnostics);
 return out;
}
}
