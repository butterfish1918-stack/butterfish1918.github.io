#pragma once
#include "patchbay.hpp"
#include "studio_profile.hpp"
#include <sstream>
namespace orion {
struct PreflightTrack {bool activeDryReference=false;};
// Read-only snapshot, not an audio-quality test.
inline std::string recordingPreflight(const PatchSnapshot& patch,StudioProfile profile,const std::vector<PreflightTrack>& tracks,double rate,int block){
 validateStudioProfile(profile);
 if(tracks.size()!=patch.channels.size())throw std::runtime_error("Preflight track state mismatch");
 std::ostringstream out;
 out<<"ORION / RECORDING PREFLIGHT\n"<<studioEra(profile).name<<" | "<<productionTechnique(profile).name<<"\n\n";
 out<<"CONFIGURATION\n"<<patch.channels.size()<<" tracks | Room "<<(patch.room?"ON":"OFF")<<" | Tape "<<(patch.tape?"ON":"OFF")<<"\n";
 if(rate>0&&block>0)out<<"Audio configuration: "<<rate<<" Hz / "<<block<<" frames\n";else out<<"Audio configuration unavailable\n";
 if(patch.totalLatency>=0)out<<"Calculated mix latency: "<<patch.totalLatency<<" samples\n";else out<<"Calculated mix latency unavailable\n";
 auto issues=patchWarnings(patch);
 if(patch.channels.empty())issues.push_back("No tracks in session");
 if(!(rate>0&&block>0))issues.push_back("Audio configuration unavailable");
 out<<"\nROUTING AND PLUGIN CHECK / "<<issues.size()<<" issue(s)\n";
 if(issues.empty())out<<"No issues detected by the routing checks.\n";
 for(auto& issue:issues)out<<" - "<<issue<<"\n";
 out<<"\nTRACK AND TAKE STATUS\n";
 for(size_t i=0;i<tracks.size();i++){
  const auto& c=patch.channels[i];
  out<<patchName(patch,int(i))<<" | "<<(c.committed?"COMMITTED":"SOURCE")<<" | "<<(c.hasTake?"active take":"no active take")<<" | "<<(tracks[i].activeDryReference?"dry archive reference present":"no active dry archive reference")<<"\n";
 }
 out<<"\nPRODUCTION GUIDANCE\n"<<productionTechnique(profile).advice<<"\n";
 out<<"\nMANUAL CHECKS BEFORE CAPTURE\n - Audition levels, peaks, noise and phase in Soundcheck / Control room.\n - Verify intended recording selection, input device, free disk space and dry/wet archive policy.\n - Confirm archive files exist and can be read; a reference alone does not verify them.\n";
 out<<"\nSnapshot only. Does not arm, record, modify routing, test audio or guarantee a successful recording. Refresh after changes.\n";
 return out.str();
}
}
