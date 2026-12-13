#pragma once
#include "archive_original.hpp"
#include <cstdint>
namespace orion {
constexpr uint64_t cdSectorSamples=588,cdMaxFrames=44100ull*100*60;
struct CdTrack {int number;uint64_t first,last;};
inline std::vector<CdTrack> cdTracks(const std::vector<int>& offsets){
 if(offsets.size()<2||offsets.size()>100)throw std::runtime_error("Invalid CD track count");
 std::vector<CdTrack> tracks;
 for(size_t i=0;i<offsets.size();++i){
  if(offsets[i]<0||uint64_t(offsets[i])>cdMaxFrames||uint64_t(offsets[i])%cdSectorSamples||(i&&offsets[i]<=offsets[i-1]))throw std::runtime_error("Invalid CD sector boundaries");
  if(i)tracks.push_back({int(i),uint64_t(offsets[i-1]),uint64_t(offsets[i])});
 }
 return tracks;
}
inline uint64_t cdWaveBytes(CdTrack track){
 if(track.number<1||track.number>99||track.first>=track.last||track.last>cdMaxFrames||track.first%cdSectorSamples||track.last%cdSectorSamples)throw std::runtime_error("Invalid CD track");
 return 44+(track.last-track.first)*4;
}
inline void cdPut16(std::ostream& out,uint16_t n){out.put(char(n&255));out.put(char(n>>8));}
inline void cdPut32(std::ostream& out,uint32_t n){cdPut16(out,uint16_t(n));cdPut16(out,uint16_t(n>>16));}
// Reader supplies signed, left-aligned 16-bit PCM in 32-bit integers.
template<class Read,class Cancel,class Progress>
void writeCdTrack(std::ostream& out,CdTrack track,Read read,Cancel cancel,Progress progress){
 uint32_t bytes=uint32_t(cdWaveBytes(track)-44);
 out.write("RIFF",4);cdPut32(out,36+bytes);out.write("WAVEfmt ",8);cdPut32(out,16);cdPut16(out,1);cdPut16(out,2);cdPut32(out,44100);cdPut32(out,176400);cdPut16(out,4);cdPut16(out,16);out.write("data",4);cdPut32(out,bytes);
 std::array<int32_t,cdSectorSamples*16> l{},r{};
 for(uint64_t pos=track.first;pos<track.last;){
  if(cancel())throw std::runtime_error("CD extraction cancelled");
  int n=int(std::min<uint64_t>(l.size(),track.last-pos));
  if(!read(pos,l.data(),r.data(),n))throw std::runtime_error("CD read failed");
  for(int j=0;j<n;++j){auto a=uint32_t(l[j]),b=uint32_t(r[j]);if((a&65535u)||(b&65535u))throw std::runtime_error("Reader supplied non-CD PCM");cdPut16(out,uint16_t(a>>16));cdPut16(out,uint16_t(b>>16));}
  if(!out)throw std::runtime_error("CD WAV write failed");
  pos+=uint64_t(n);progress(uint64_t(n));
 }
 if(cancel()||!out)throw std::runtime_error("CD extraction cancelled or write failed");
}
}
