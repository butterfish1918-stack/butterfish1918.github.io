#pragma once
#include <array>
#include <vector>
#include <string>
#include <stdexcept>
#include <sstream>
namespace orion {
// Advisory tape allocation. Zero is unassigned. No audio routing is implied.
inline constexpr std::array<int,7> tapeCapacities{0,1,2,4,8,16,24};
struct TapeSheet {int capacity=0;std::array<int,16> allocation{};};
inline bool sameTapeSheet(const TapeSheet& a,const TapeSheet& b){return a.capacity==b.capacity&&a.allocation==b.allocation;}
inline void validateTapeSheet(const TapeSheet& s,size_t channels){
 if(channels>s.allocation.size())throw std::runtime_error("Invalid tape sheet channel count");
 bool valid=false;for(int n:tapeCapacities)valid|=n==s.capacity;
 if(!valid)throw std::runtime_error("Unsupported tape capacity");
 for(size_t i=0;i<s.allocation.size();i++)if(s.allocation[i]<0||s.allocation[i]>s.capacity||(i>=channels&&s.allocation[i]!=0))throw std::runtime_error("Invalid tape allocation");
}
inline std::array<int,25> tapeOccupancy(const TapeSheet& s,size_t channels){
 validateTapeSheet(s,channels);std::array<int,25> counts{};
 for(size_t i=0;i<channels;i++)++counts[size_t(s.allocation[i])];return counts;
}
inline std::string tapeSheetReport(const TapeSheet& s,const std::vector<std::string>& names){
 auto counts=tapeOccupancy(s,names.size());std::ostringstream out;
 if(!s.capacity){out<<"Tape planning disabled. All session channels remain available.\n";return out.str();}
 int occupied=0;for(int i=1;i<=s.capacity;i++)occupied+=counts[i]>0;
 out<<occupied<<" / "<<s.capacity<<" tape positions allocated; "<<s.capacity-occupied<<" free; "<<counts[0]<<" unassigned session channels.\n\n";
 for(int i=1;i<=s.capacity;i++){
  out<<"Tape "<<i<<" | ";if(!counts[i])out<<"FREE";else{
   bool first=true;for(size_t j=0;j<names.size();j++)if(s.allocation[j]==i){if(!first)out<<" + ";out<<j+1<<": "<<names[j];first=false;}
   if(counts[i]>1)out<<" [planned reduction; not rendered]";
  }out<<"\n";
 }
 out<<"\nPlanning only. Shared positions are proposals, not recorded mixes. Nothing is muted, moved or overwritten.\n";
 return out.str();
}
// Plan a reduction from distinct occupied tape positions to a free one.
inline std::vector<size_t> tapeBounceSources(const TapeSheet& s,size_t channels,const std::vector<int>& sources,int destination){
 auto counts=tapeOccupancy(s,channels);
 if(destination<1||destination>s.capacity||counts[destination])throw std::runtime_error("Bounce destination must be a free tape position");
 if(sources.size()<2||sources.size()>size_t(s.capacity))throw std::runtime_error("Choose at least two occupied tape positions");
 std::array<bool,25> selected{};
 for(int n:sources){if(n<1||n>s.capacity||!counts[n]||selected[n])throw std::runtime_error("Invalid or duplicate bounce source");selected[n]=true;}
 std::vector<size_t> result;for(size_t i=0;i<channels;i++)if(selected[size_t(s.allocation[i])])result.push_back(i);
 return result;
}
}
