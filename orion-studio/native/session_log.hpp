#pragma once
#include <array>
#include <string>
#include <vector>
#include <stdexcept>
namespace orion {
inline constexpr std::array<const char*,7> productionStages{"Composition","Rehearsal","Soundcheck","Recording","Comping","Mixing","Mastering"};
inline constexpr std::array<const char*,8> sessionChecks{"Arrangement reviewed","Performers and instruments ready","Recording routes checked","Soundcheck completed","Recording takes reviewed","Comp and mono compatibility checked","Mix reviewed","Master and backups verified"};
struct LogEntry {std::string date,text;};
struct SessionLog {std::string title,artist,engineer,notes;int stage=0;unsigned checks=0;std::vector<LogEntry> entries;};
inline void validateLog(const SessionLog& l){
 if(l.title.size()>200||l.artist.size()>200||l.engineer.size()>200||l.notes.size()>8192||l.stage<0||l.stage>=int(productionStages.size())||l.checks>255||l.entries.size()>128)throw std::runtime_error("Invalid session log");
 for(auto& e:l.entries)if(e.date.size()>80||e.text.empty()||e.text.size()>1024)throw std::runtime_error("Invalid session log entry");
}
}
