#pragma once
#include "archive_editions.hpp"
namespace orion {
struct AlbumTrack{uint64_t start=0;std::string title;};
struct AlbumPlan{std::string asset,artist,album,year,catalogue;uint32_t firstNumber=1;uint64_t frames=0;std::vector<AlbumTrack> tracks;};
inline void validateAlbum(const AlbumPlan& a){
 if(!validAssetName(a.asset)||!editionText(a.artist,256)||!editionText(a.album,256)||a.year.size()>16||a.catalogue.size()>128||(!a.year.empty()&&!editionText(a.year,16))||(!a.catalogue.empty()&&!editionText(a.catalogue,128))||!a.frames||a.frames>folderAssetLimit/2||a.tracks.empty()||a.tracks.size()>99||!a.firstNumber||a.firstNumber+a.tracks.size()-1>999||a.tracks[0].start!=0)throw std::runtime_error("Invalid album metadata or first boundary");
 for(size_t i=0;i<a.tracks.size();++i)if(a.tracks[i].start>=a.frames||(i&&a.tracks[i].start<=a.tracks[i-1].start)||!editionText(a.tracks[i].title,256))throw std::runtime_error("Track starts must be strictly ascending and inside source");
}
inline std::vector<AlbumTrack> parseAlbumTracks(const std::string& text){
 if(text.size()>32768)throw std::runtime_error("Track list too large");std::istringstream in(text);std::string line;std::vector<AlbumTrack> out;
 while(std::getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;auto sep=line.find('|');if(sep==std::string::npos||out.size()>=99)throw std::runtime_error("Use frame | track title");auto num=line.substr(0,sep);auto title=line.substr(sep+1);auto trim=[](std::string s){auto a=s.find_first_not_of(" \t"),b=s.find_last_not_of(" \t");return a==std::string::npos?std::string{}:s.substr(a,b-a+1);};num=trim(num);title=trim(title);if(num.empty()||num.size()>12||!std::all_of(num.begin(),num.end(),[](unsigned char c){return c>='0'&&c<='9';})||!editionText(title,256))throw std::runtime_error("Invalid track frame or title");out.push_back({std::stoull(num),title});}return out;
}
inline uint64_t trackEnd(const AlbumPlan& a,size_t i){return i+1<a.tracks.size()?a.tracks[i+1].start:a.frames;}
inline std::string writeAlbum(const AlbumPlan& a){validateAlbum(a);std::ostringstream s;s.imbue(std::locale::classic());s<<"ORION_ALBUM 1\n"<<std::quoted(a.asset)<<" "<<std::quoted(a.artist)<<" "<<std::quoted(a.album)<<" "<<std::quoted(a.year)<<" "<<std::quoted(a.catalogue)<<" "<<a.firstNumber<<" "<<a.frames<<" "<<a.tracks.size()<<"\n";for(auto& t:a.tracks)s<<t.start<<" "<<std::quoted(t.title)<<"\n";return s.str();}
inline AlbumPlan readAlbum(const std::string& bytes){if(bytes.size()>65536)throw std::runtime_error("Album plan too large");std::istringstream in(bytes);in.imbue(std::locale::classic());AlbumPlan a;std::string magic,extra;int ver;size_t n;if(!(in>>magic>>ver)||magic!="ORION_ALBUM"||ver!=1||!(in>>std::quoted(a.asset)>>std::quoted(a.artist)>>std::quoted(a.album)>>std::quoted(a.year)>>std::quoted(a.catalogue)>>a.firstNumber>>a.frames>>n)||n<1||n>99)throw std::runtime_error("Invalid album plan");for(size_t i=0;i<n;++i){AlbumTrack t;if(!(in>>t.start>>std::quoted(t.title)))throw std::runtime_error("Invalid track");a.tracks.push_back(t);}if(in>>extra)throw std::runtime_error("Trailing album data");validateAlbum(a);return a;}
}
