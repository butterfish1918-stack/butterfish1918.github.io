#pragma once
#include "project_folder.hpp"
#include <cstring>
namespace orion {
struct InterruptedStream {int track=0;bool dry=false;std::string partial,finalPath;};
struct RecordingJournal {std::string id,date;uint32_t rate=48000;uint64_t frames=0;std::vector<InterruptedStream> streams;bool direct=false;int channels=2;};
constexpr uint64_t directRecordingByteLimit=0xffffffffull-65536ull;
inline uint64_t directRecordingFrameLimit(int channels) noexcept{return channels==1||channels==2?directRecordingByteLimit/(uint64_t(channels)*3):0;}
inline bool validRecordingId(const std::string& id){return id.size()==32&&std::all_of(id.begin(),id.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
inline std::string partialName(const std::string& id,int track,bool dry){return "ORION-"+id+"-"+std::to_string(track+1)+(dry?"-dry":"-wet")+".partial.wav";}
inline void validateRecordingJournal(const RecordingJournal& j){
 if(!validRecordingId(j.id)||j.date.empty()||j.date.size()>128||j.rate<8000||j.rate>192000||!j.frames||j.frames>(j.direct?directRecordingFrameLimit(j.channels):uint64_t(j.rate)*600)||(!j.direct&&j.channels!=2)||(j.direct&&j.streams.size()!=1)||j.streams.empty()||j.streams.size()>32)throw std::runtime_error("Invalid recording journal");
 std::set<std::pair<int,bool>> used;std::set<std::string> paths;
 for(auto& s:j.streams){auto p=std::filesystem::u8path(s.partial),f=std::filesystem::u8path(s.finalPath);
  if(j.direct){if(s.track!=0||s.dry||s.partial!=s.finalPath||s.partial.size()>4096||!p.is_absolute()||p.extension()!=".wav")throw std::runtime_error("Invalid direct recording source");continue;}
  if(s.track<0||s.track>=16||!used.insert({s.track,s.dry}).second||s.partial.size()>4096||s.finalPath.size()>4096||!p.is_absolute()||!f.is_absolute()||p.parent_path()!=f.parent_path()||p.filename().u8string()!=partialName(j.id,s.track,s.dry)||!paths.insert(s.partial).second||!paths.insert(s.finalPath).second||f.extension()!=".wav")throw std::runtime_error("Invalid recording stream path");
 }
}
inline void writeRecordingJournal(std::ostream& out,const RecordingJournal& j){
 validateRecordingJournal(j);out<<"ORION_RECORDING "<<(j.direct?2:1)<<'\n'<<std::quoted(j.id)<<' '<<std::quoted(j.date)<<' '<<j.rate<<' '<<j.frames<<' '<<j.streams.size();if(j.direct)out<<' '<<j.channels;out<<'\n';
 for(auto& s:j.streams)out<<s.track<<' '<<int(s.dry)<<' '<<std::quoted(s.partial)<<' '<<std::quoted(s.finalPath)<<'\n';if(!out)throw std::runtime_error("Recording journal write failed");
}
inline RecordingJournal readRecordingJournal(std::istream& in){
 std::string magic,extra;int version=0;size_t count=0;RecordingJournal j;
 if(!(in>>magic>>version>>std::quoted(j.id)>>std::quoted(j.date)>>j.rate>>j.frames>>count)||magic!="ORION_RECORDING"||(version!=1&&version!=2)||count<1||count>32)throw std::runtime_error("Invalid recording journal");
 j.direct=version==2;if(j.direct&&!(in>>j.channels))throw std::runtime_error("Invalid direct recording format");
 for(size_t i=0;i<count;i++){InterruptedStream s;int dry=0;if(!(in>>s.track>>dry>>std::quoted(s.partial)>>std::quoted(s.finalPath))||(dry!=0&&dry!=1))throw std::runtime_error("Invalid journal stream");s.dry=dry!=0;j.streams.push_back(std::move(s));}
 if(in>>extra)throw std::runtime_error("Unexpected journal data");validateRecordingJournal(j);return j;
}
inline uint16_t getU16(std::istream& in){uint16_t v=0;for(int i=0;i<2;i++){int c=in.get();if(c==std::char_traits<char>::eof())throw std::runtime_error("Truncated WAV format");v|=uint16_t(c)<<(8*i);}return v;}
inline void putU16(std::ostream& out,uint16_t v){out.put(char(v&255));out.put(char(v>>8));}
struct SalvageInfo {uint64_t offset=0,frames=0;uint32_t rate=0;int channels=2;};
// Only the known ORION mono/stereo 24-bit PCM writer layout is supported.
// A crash can leave RIFF/data size fields stale. Use physical complete frames
// after the data header, capped at the journal's expected length.
inline SalvageInfo inspectInterruptedWave(std::istream& in,uint64_t physical,uint32_t rate,uint64_t expected,bool finalized=false,int expectedChannels=2,bool direct=false){
 auto limit=direct?directRecordingFrameLimit(expectedChannels):uint64_t(rate)*600;auto stride=uint64_t(expectedChannels==1?3:6);
 if((expectedChannels!=1&&expectedChannels!=2)||(!direct&&expectedChannels!=2)||physical<44||physical>(direct?0xffffffffull+8:folderAssetLimit)||rate<8000||rate>192000||!expected||expected>limit)throw std::runtime_error("Invalid interrupted WAV size or journal rate");
 char tag[4];auto readTag=[&](){if(!in.read(tag,4))throw std::runtime_error("Truncated WAV header");return std::string(tag,4);};
 if(readTag()!="RIFF")throw std::runtime_error("Unsupported interrupted WAV container");auto riffBytes=getU32(in);if(finalized&&uint64_t(riffBytes)+8!=physical)throw std::runtime_error("Final WAV RIFF size mismatch");if(readTag()!="WAVE")throw std::runtime_error("Not a WAV file");
 bool fmt=false;uint64_t pos=12;
 while(pos+8<=physical&&pos<1048576){auto type=readTag();auto len=getU32(in);pos+=8;
  if(type=="data"){if(!fmt)throw std::runtime_error("Missing WAV format");
   if(finalized){if(uint64_t(len)+(len&1)>physical-pos||len%stride||uint64_t(len)/stride!=expected)throw std::runtime_error("Final destination is not an exact-length finalized WAV");return {pos,expected,rate,expectedChannels};}
   // A cleanly finalized direct capture may have a RIFF pad byte or trailing metadata.
   if(direct&&uint64_t(riffBytes)+8==physical&&len>0&&len%stride==0&&uint64_t(len)+(len&1)<=physical-pos)return {pos,std::min(expected,uint64_t(len)/stride),rate,expectedChannels};
   return {pos,std::min(expected,(physical-pos)/stride),rate,expectedChannels};}
  if(uint64_t(len)+(len&1)>physical-pos||pos+len>1048576)throw std::runtime_error("Invalid WAV chunk");
  if(type=="fmt "){if(fmt||len<16)throw std::runtime_error("Invalid PCM format");auto format=getU16(in),channels=getU16(in);auto sr=getU32(in),br=getU32(in);auto align=getU16(in),bits=getU16(in);if(channels!=expectedChannels||sr!=rate||br!=rate*stride||align!=stride||bits!=24)throw std::runtime_error("Recovery requires matching ORION 24-bit PCM format");
   if(format==0xfffe){if(len<40||getU16(in)<22||getU16(in)!=24)throw std::runtime_error("Invalid extensible PCM format");auto mask=getU32(in);if(mask!=0&&mask!=(expectedChannels==1?4u:3u))throw std::runtime_error("Invalid PCM speaker mask");const unsigned char pcm[16]={1,0,0,0,0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};char guid[16];if(!in.read(guid,16)||std::memcmp(guid,pcm,16)!=0)throw std::runtime_error("Unsupported extensible WAV encoding");}
   else if(format!=1)throw std::runtime_error("Recovery supports PCM WAV only");fmt=true;}
  pos+=uint64_t(len)+(len&1);in.seekg(std::streamoff(pos));if(!in)throw std::runtime_error("Cannot seek WAV chunk");
 }throw std::runtime_error("Missing WAV data chunk");
}
inline void salvageWave(std::istream& in,std::ostream& out,const SalvageInfo& info){
 if(!info.frames||info.rate<8000||info.rate>192000||info.frames>directRecordingFrameLimit(info.channels)||info.offset<44)throw std::runtime_error("No complete recoverable audio frames");
 auto stride=uint32_t(info.channels*3);auto bytes=uint32_t(info.frames*stride);out.write("RIFF",4);putU32(out,36+bytes+(bytes&1));out.write("WAVEfmt ",8);putU32(out,16);putU16(out,1);putU16(out,uint16_t(info.channels));putU32(out,info.rate);putU32(out,info.rate*stride);putU16(out,uint16_t(stride));putU16(out,24);out.write("data",4);putU32(out,bytes);
 in.clear();in.seekg(std::streamoff(info.offset));std::array<char,65536> buf{};uint64_t remaining=bytes;
 while(remaining){auto n=std::min<uint64_t>(remaining,buf.size());if(!in.read(buf.data(),std::streamsize(n)))throw std::runtime_error("Interrupted source changed during recovery");out.write(buf.data(),std::streamsize(n));if(!out)throw std::runtime_error("Recovery WAV write failed");remaining-=n;}
 if(bytes&1)out.put(0);if(!out)throw std::runtime_error("Recovery WAV write failed");
}
}
