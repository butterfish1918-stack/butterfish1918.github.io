#pragma once
#include "archive_album.hpp"
namespace orion {
struct AssemblySource{std::string asset;uint64_t frames=0;uint32_t rate=0,bits=0,channels=0;};
struct AssemblyTrack{size_t source=0;uint64_t first=0,last=0;std::string title;};
inline void validateAssembly(const std::vector<AssemblySource>& sources,const std::vector<AssemblyTrack>& tracks,bool flac){
 if(sources.empty()||sources.size()>1024||tracks.empty()||tracks.size()>999)throw std::runtime_error("Invalid assembly size");
 for(auto& t:tracks){if(t.source>=sources.size()||!editionText(t.title,256))throw std::runtime_error("Invalid track source or title");auto& s=sources[t.source];if(!validAssetName(s.asset)||s.rate<8000||s.rate>384000||s.channels<1||s.channels>2||(s.bits!=16&&s.bits!=24&&s.bits!=32)||s.frames>folderAssetLimit/(s.channels*(s.bits/8))||t.first>=t.last||t.last>s.frames||(flac&&s.bits>24))throw std::runtime_error("Invalid range or unsupported export format");}
}
inline std::vector<AssemblyTrack> parseAssembly(const std::string& bytes){
 if(bytes.size()>350000)throw std::runtime_error("Assembly too large");std::istringstream in(bytes);std::vector<AssemblyTrack> tracks;std::string line;while(std::getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;std::array<std::string,4> fields;size_t at=0;for(int j=0;j<3;++j){auto p=line.find('|',at);if(p==std::string::npos)throw std::runtime_error("Use source | first frame | end frame | title");fields[j]=line.substr(at,p-at);at=p+1;}fields[3]=line.substr(at);auto trim=[](std::string s){auto a=s.find_first_not_of(" \t"),b=s.find_last_not_of(" \t");return a==std::string::npos?std::string{}:s.substr(a,b-a+1);};for(auto& f:fields)f=trim(f);
 auto number=[](const std::string& s){if(s.empty()||s.size()>12||!std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';}))throw std::runtime_error("Invalid assembly number");return uint64_t(std::stoull(s));};auto id=number(fields[0]);if(!id||id>1024||tracks.size()>=999)throw std::runtime_error("Invalid source ID or track limit");tracks.push_back({size_t(id-1),number(fields[1]),number(fields[2]),fields[3]});}return tracks;
}
inline std::string assemblyManifest(const std::vector<AssemblySource>& sources,const std::vector<AssemblyTrack>& tracks,const std::string& artist,const std::string& album,bool flac){
 validateAssembly(sources,tracks,flac);if(!editionText(artist,256)||!editionText(album,256))throw std::runtime_error("Enter artist and album");std::ostringstream s;s.imbue(std::locale::classic());s<<"ORION_ASSEMBLY 1\n"<<std::quoted(artist)<<" "<<std::quoted(album)<<" "<<(flac?"FLAC":"WAV")<<" "<<tracks.size()<<"\n";for(auto& t:tracks){auto& a=sources[t.source];s<<std::quoted(a.asset)<<" "<<a.rate<<" "<<a.bits<<" "<<a.channels<<" "<<a.frames<<" "<<t.first<<" "<<t.last<<" "<<std::quoted(t.title)<<"\n";}return s.str();
}
}
