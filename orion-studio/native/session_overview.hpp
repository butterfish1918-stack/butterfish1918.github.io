#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace orion {
struct SessionReadiness {
 bool loaded=false,busy=false,device=false,audition=false;
 size_t channels=0,committed=0,deferred=0,unavailable=0;
 double seconds=0;
};
inline std::vector<std::string> recordingBlockers(const SessionReadiness& s){
 if(!s.loaded)return {"Open or send an arrangement to the native studio."};
 std::vector<std::string> out;
 if(s.busy)out.push_back("Stop transport, review, recording or plugin loading.");
 if(!s.device)out.push_back("Configure an audio device.");
 if(s.deferred)out.push_back("Resolve deferred plugins.");
 if(s.unavailable)out.push_back("Resolve unavailable plugin instances.");
 if(s.audition)out.push_back("Clear effect audition bypass and trim.");
 if(!s.channels||s.committed>=s.channels)out.push_back("Select or restore a live source channel.");
 if(s.seconds<=0||s.seconds>600)out.push_back("Recording length must be between zero and ten minutes.");
 return out;
}
}
