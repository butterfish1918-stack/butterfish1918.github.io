#pragma once
#include "tape_sheet.hpp"
#include "take_comp.hpp"
#include <set>
#include <map>
#include <optional>
#include "mix_history.hpp"
#include "latency.hpp"
namespace orion {
inline std::vector<size_t> bounceTakeIndices(const TapeSheet& sheet,size_t channels,const std::vector<int>& positions,int destination,const std::vector<AudioClip>& clips,double rate,uint64_t frames){
 auto sources=tapeBounceSources(sheet,channels,positions,destination);
 std::vector<size_t> result;std::set<std::string> paths;
 for(auto track:sources){
  size_t found=clips.size();
  for(size_t i=0;i<clips.size();i++)if(clips[i].spec.take&&clips[i].spec.active&&clips[i].spec.track==int(track)){
   if(found!=clips.size())throw std::runtime_error("Multiple active takes on a bounce source channel");
   found=i;
  }
  if(found==clips.size()||!fullCompTake(clips[found],rate,frames))throw std::runtime_error("Bounce requires one active, untrimmed full-length take per source at the same sample rate");
  if(!paths.insert(clips[found].spec.path).second)throw std::runtime_error("Duplicate bounce WAV source");
  result.push_back(found);
 }
 return result;
}
inline void addBounceBlock(float* l,float* r,const float* a,const float* b,int n,size_t sources,bool mono){
 if(sources<2||sources>16||n<0)throw std::runtime_error("Invalid bounce block");
 const float gain=1.f/float(sources);
 for(int i=0;i<n;i++){
  if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i])>1.f||std::abs(b[i])>1.f)throw std::runtime_error("Invalid bounce source sample");
  if(mono){float m=(a[i]+b[i])*.5f*gain;l[i]+=m;r[i]+=m;}else{l[i]+=a[i]*gain;r[i]+=b[i]*gain;}
 }
}
struct BounceStrip {float db=0,pan=0;bool mute=false,invert=false;};
struct BounceMix {std::array<BounceStrip,16> strips{};float masterDb=0,outputDb=0;int recordingChain=-1;std::array<float,4> insertMix{1,1,1,1};};
inline void validateBounceMix(const BounceMix& mix){
 if(!std::isfinite(mix.outputDb)||mix.outputDb< -48||mix.outputDb>0)throw std::runtime_error("Invalid reduction output trim");
 for(float wet:mix.insertMix)if(!std::isfinite(wet)||wet<0||wet>1)throw std::runtime_error("Invalid reduction insert mix");
 if(mix.recordingChain< -1||mix.recordingChain>=16)throw std::runtime_error("Invalid reduction recording chain");
 if(!std::isfinite(mix.masterDb)||mix.masterDb< -48||mix.masterDb>0)throw std::runtime_error("Invalid reduction master trim");
 for(auto& s:mix.strips)if(!std::isfinite(s.db)||s.db< -48||s.db>12||!std::isfinite(s.pan)||s.pan< -1||s.pan>1)throw std::runtime_error("Invalid reduction strip");
}
inline void mixBounceBlock(float* l,float* r,const float* a,const float* b,int n,size_t sources,bool mono,const BounceStrip& s,float masterDb){
 if(sources<2||sources>16||n<0||!std::isfinite(s.db)||s.db< -48||s.db>12||!std::isfinite(s.pan)||s.pan< -1||s.pan>1||!std::isfinite(masterDb)||masterDb< -48||masterDb>0)throw std::runtime_error("Invalid reduction controls");
 if(s.mute)return;
 float gain=std::pow(10.f,(s.db+masterDb)/20.f)/float(sources)*(s.invert?-1.f:1.f);
 float gl=gain*(1.f-std::max(0.f,s.pan)),gr=gain*(1.f+std::min(0.f,s.pan));
 for(int i=0;i<n;i++){
  if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i])>1.f||std::abs(b[i])>1.f)throw std::runtime_error("Invalid bounce source sample");
  if(mono){float m=(a[i]+b[i])*.5f*gain;l[i]+=m;r[i]+=m;}else{l[i]+=a[i]*gl;r[i]+=b[i]*gr;}
 }
}
inline void validateBounceInsert(int inputs,int outputs,int latency,float wet,bool automation){
 if(inputs!=2||outputs!=2||latency<0||latency>maxCompensation||!std::isfinite(wet)||wet<0||wet>1||automation)throw std::runtime_error("Reduction inserts require stereo I/O, bounded latency, valid wet mix and no host automation");
}
inline int appendBounceLatency(int total,int next){
 if(total<0||next<0||total>maxCompensation||next>maxCompensation-total)throw std::runtime_error("Reduction chain latency exceeds supported bounds");
 return total+next;
}
struct BounceWindow {int offset=0,count=0;};
inline BounceWindow bounceOutputWindow(uint64_t pos,int n,uint64_t frames,int latency){
 if(n<0||latency<0||latency>maxCompensation||frames>UINT64_MAX-uint64_t(latency)||pos>UINT64_MAX-uint64_t(n))throw std::runtime_error("Invalid reduction output window");
 auto first=std::max(pos,uint64_t(latency)),last=std::min(pos+uint64_t(n),frames+uint64_t(latency));
 if(last<=first)return {};
 return {int(first-pos),int(last-first)};
}
inline void blendBounceInsert(float* l,float* r,const float* dryL,const float* dryR,int n,float wet){
 for(int i=0;i<n;i++){l[i]=wet==0?dryL[i]:wet==1?l[i]:dryL[i]*(1-wet)+l[i]*wet;r[i]=wet==0?dryR[i]:wet==1?r[i]:dryR[i]*(1-wet)+r[i]*wet;}
}
struct ReductionRms {
 double energy=0;uint64_t frames=0;
 void add(const float* l,const float* r,int n){
  if(n<0)throw std::runtime_error("Invalid audition block");
  for(int i=0;i<n;i++){if(!std::isfinite(l[i])||!std::isfinite(r[i]))throw std::runtime_error("Invalid audition sample");energy+=double(l[i])*l[i]+double(r[i])*r[i];}
  frames+=uint64_t(n);
 }
 double rms()const{return frames?std::sqrt(energy/(2.*double(frames))):0.;}
};
inline std::array<float,2> reductionMatch(double a,double b){
 if(!std::isfinite(a)||!std::isfinite(b)||a<0||b<0)throw std::runtime_error("Invalid audition RMS");
 // Never amplify either version; don't silence a usable version to match silence.
 if(a<1e-8||b<1e-8)return {1,1};
 return {float(std::min(1.,b/a)),float(std::min(1.,a/b))};
}
inline float bouncePeak(const float* l,const float* r,int n){
 float peak=0;for(int i=0;i<n;i++){if(!std::isfinite(l[i])||!std::isfinite(r[i]))throw std::runtime_error("Invalid reduction sample");peak=std::max({peak,std::abs(l[i]),std::abs(r[i])});}return peak;
}
inline std::string bounceMixManifest(const std::vector<AudioClip>& clips,const std::vector<size_t>& indices,const TapeSheet& sheet,int dest,double rate,uint64_t frames,bool mono,const BounceMix& mix,float peak){
 validateBounceMix(mix);std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9);
 s<<"ORION_BOUNCE 3\n"<<"Destination tape position "<<dest<<" / "<<sheet.capacity<<"\n"<<rate<<" Hz / "<<frames<<" frames\n"<<(mono?"Dual mono; pan ignored":"Stereo balance")<<" / fixed 1/N source scale / 24-bit PCM\nMaster trim "<<mix.masterDb<<" dB / output trim "<<mix.outputDb<<" dB / sample peak "<<peak<<" linear\n"<<"Recording chain source "<<mix.recordingChain+1<<" (0 = none)\n";
 for(auto i:indices){auto& c=clips.at(i).spec;auto& strip=mix.strips.at(size_t(c.track));s<<"Source channel "<<c.track+1<<" / tape "<<sheet.allocation.at(size_t(c.track))<<" / "<<std::quoted(c.path)<<" / trim "<<strip.db<<" dB / balance "<<strip.pan<<" / mute "<<strip.mute<<" / invert "<<strip.invert<<" / provenance "<<std::quoted(c.provenance)<<"\n";}
 return s.str();
}
struct BounceArchiveHeader {int version=0,destination=0,capacity=0;double rate=0;uint64_t frames=0;};
inline BounceArchiveHeader readBounceArchiveHeader(const std::string& bytes){
 if(bytes.empty()||bytes.size()>256*1024)throw std::runtime_error("Invalid reduction manifest size");
 std::istringstream in(bytes);in.imbue(std::locale::classic());std::string line,magic,extra;BounceArchiveHeader h;
 auto read=[&]{if(!std::getline(in,line))throw std::runtime_error("Truncated reduction manifest");return std::istringstream(line);};
 auto first=read();first.imbue(std::locale::classic());if(!(first>>magic>>h.version)||magic!="ORION_BOUNCE"||h.version<1||h.version>3||first>>extra)throw std::runtime_error("Unsupported reduction manifest version");
 auto second=read();std::string a,b,c,slash; if(!(second>>a>>b>>c>>h.destination>>slash>>h.capacity)||a!="Destination"||b!="tape"||c!="position"||slash!="/"||second>>extra)throw std::runtime_error("Invalid reduction destination");
 if(h.destination<1||h.destination>h.capacity||std::find(tapeCapacities.begin(),tapeCapacities.end(),h.capacity)==tapeCapacities.end())throw std::runtime_error("Invalid reduction tape capacity");
 auto third=read();third.imbue(std::locale::classic());std::string hz,frames; if(!(third>>h.rate>>hz>>slash>>h.frames>>frames)||hz!="Hz"||slash!="/"||frames!="frames"||third>>extra||!std::isfinite(h.rate)||h.rate<8000||h.rate>192000||!h.frames||double(h.frames)>h.rate*600)throw std::runtime_error("Invalid reduction audio format");
 return h;
}
struct BounceArchiveSource {int channel=0,tape=0;std::string path;};
inline std::vector<BounceArchiveSource> readBounceArchiveSources(const std::string& bytes){
 auto header=readBounceArchiveHeader(bytes);std::istringstream in(bytes);std::string line;std::vector<BounceArchiveSource> out;std::set<int> channels;
 while(std::getline(in,line)){if(line.rfind("Source channel ",0)!=0)continue;std::istringstream row(line);std::string a,b,slash,tape,slash2;BounceArchiveSource s;
  if(!(row>>a>>b>>s.channel>>slash>>tape>>s.tape>>slash2>>std::quoted(s.path))||a!="Source"||b!="channel"||slash!="/"||tape!="tape"||slash2!="/"||s.channel<1||s.channel>16||s.tape<1||s.tape>header.capacity||s.tape==header.destination||s.path.empty()||s.path.size()>4096||!channels.insert(s.channel).second)throw std::runtime_error("Invalid archive source lineage");
  --s.channel;out.push_back(std::move(s));
 }
 if(out.size()<2)throw std::runtime_error("Archive source lineage incomplete");return out;
}
inline TapeSheet planGenerationImport(const TapeSheet& sheet,size_t channels,int target,int destination,const std::vector<BounceArchiveSource>& sources,const std::vector<ClipSpec>& clips,bool reclaim){
 auto counts=tapeOccupancy(sheet,channels);if(target<0||size_t(target)>=channels||destination<1||destination>sheet.capacity||sheet.allocation[size_t(target)]!=0||counts[size_t(destination)])throw std::runtime_error("Choose an unassigned channel and a free destination tape position");
 auto next=sheet;next.allocation[size_t(target)]=destination;
 if(reclaim){if(sources.size()<2)throw std::runtime_error("Source lineage unavailable");
  std::set<int> seen;for(auto& source:sources){
   if(source.channel<0||size_t(source.channel)>=channels||source.channel==target||source.tape<1||source.tape>sheet.capacity||sheet.allocation[size_t(source.channel)]!=source.tape||!seen.insert(source.channel).second)throw std::runtime_error("Current source allocation differs from archive");
   size_t matches=0;for(auto& c:clips)if(c.take&&c.active&&c.track==source.channel&&c.path==source.path)++matches;
   if(matches!=1)throw std::runtime_error("Archived source no longer matches the active project take");
   next.allocation[size_t(source.channel)]=0;
  }
 }
 validateTapeSheet(next,channels);return next;
}
struct GenerationPlayback {
 TapeSheet sheet;std::array<bool,16> mute{},solo{},committed{};std::vector<bool> active;
};
inline bool sameGenerationPlayback(const GenerationPlayback& a,const GenerationPlayback& b){
 return sameTapeSheet(a.sheet,b.sheet)&&a.mute==b.mute&&a.solo==b.solo&&a.committed==b.committed&&a.active==b.active;
}
struct GenerationPair {
 GenerationPlayback original,reduced;bool reducedOn=false;std::string name,date;
};
inline void validateGenerationPlayback(const GenerationPlayback& p,size_t channels,const std::vector<ClipSpec>& clips){
 validateTapeSheet(p.sheet,channels);if(p.active.size()!=clips.size())throw std::runtime_error("Generation take count mismatch");
 std::array<int,16> count{};std::map<std::string,std::pair<bool,bool>> batches;
 for(size_t i=channels;i<16;i++)if(p.mute[i]||p.solo[i]||p.committed[i])throw std::runtime_error("Generation contains absent channel flags");
 for(size_t i=0;i<clips.size();i++){auto& c=clips[i];if(c.track<0||size_t(c.track)>=channels)throw std::runtime_error("Generation clip channel invalid");
  if(!c.take&&!p.active[i])throw std::runtime_error("Generation cannot deactivate an ordinary clip");
  if(c.take&&p.active[i]&&++count[size_t(c.track)]>1)throw std::runtime_error("Generation has multiple active takes");
  if(c.take&&!c.batch.empty()){auto flags=std::make_pair(bool(p.active[i]),bool(p.active[i])&&p.committed[size_t(c.track)]);auto result=batches.emplace(c.batch,flags);if(!result.second&&result.first->second!=flags)throw std::runtime_error("Generation splits synchronized batch");}
 }
 for(size_t i=0;i<channels;i++)if(p.committed[i]&&!count[i])throw std::runtime_error("Generation committed channel lacks a take");
}
inline void validateGenerationPair(const GenerationPair& pair,size_t channels,const std::vector<ClipSpec>& clips,const GenerationPlayback& current){
 if(pair.name.empty()||pair.name.size()>160||pair.date.size()>80)throw std::runtime_error("Invalid generation description");
 validateGenerationPlayback(pair.original,channels,clips);validateGenerationPlayback(pair.reduced,channels,clips);
 if(!sameGenerationPlayback(current,pair.reducedOn?pair.reduced:pair.original))throw std::runtime_error("Saved generation selection does not match project playback");
 size_t changes=0;for(size_t i=0;i<clips.size();i++)if(pair.original.active[i]!=pair.reduced.active[i]){
  if(!clips[i].take||pair.original.active[i]||!pair.reduced.active[i]||!clips[i].batch.empty())throw std::runtime_error("Invalid generation take transition");++changes;
 }
 if(changes!=1)throw std::runtime_error("Generation pair must activate exactly one reduction take");
}
inline void writeGenerationPlayback(std::ostream& o,const GenerationPlayback& p){
 o<<p.sheet.capacity;for(int n:p.sheet.allocation)o<<' '<<n;o<<'\n';
 for(size_t i=0;i<16;i++)o<<p.mute[i]<<' '<<p.solo[i]<<' '<<p.committed[i]<<' ';o<<'\n';
 o<<p.active.size();for(bool a:p.active)o<<' '<<a;o<<'\n';
}
inline bool readGenerationFlag(std::istream& in){int n=0;if(!(in>>n)||(n!=0&&n!=1))throw std::runtime_error("Invalid generation flag");return n!=0;}
inline GenerationPlayback readGenerationPlayback(std::istream& in){
 GenerationPlayback p;if(!(in>>p.sheet.capacity))throw std::runtime_error("Missing generation tape sheet");for(auto& n:p.sheet.allocation)if(!(in>>n))throw std::runtime_error("Missing generation tape allocation");
 for(size_t i=0;i<16;i++){p.mute[i]=readGenerationFlag(in);p.solo[i]=readGenerationFlag(in);p.committed[i]=readGenerationFlag(in);}
 size_t count=0;if(!(in>>count)||count>clipLimit)throw std::runtime_error("Invalid generation take count");for(size_t i=0;i<count;i++)p.active.push_back(readGenerationFlag(in));return p;
}
constexpr size_t generationHistoryLimit=16;
struct GenerationNode {int parent=-1;std::string name,date;GenerationPlayback state;std::string notes;std::optional<MixState> mix;std::string equipmentPath;};
struct GenerationHistory {std::vector<GenerationNode> nodes;size_t selected=0;};
inline GenerationHistory generationHistoryFromPair(const GenerationPair& pair){
 GenerationHistory h;h.nodes.push_back({-1,"Original multitrack",pair.date,pair.original});h.nodes.push_back({0,pair.name,pair.date,pair.reduced});h.selected=pair.reducedOn?1:0;return h;
}
inline MixState generationMixForPlayback(MixState mix,const GenerationPlayback& p,size_t channels){
 validateMix(mix,channels);for(size_t i=0;i<channels;i++){mix.channels[i].mute=p.mute[i];mix.channels[i].solo=p.solo[i];}return mix;
}
inline void validateGenerationMix(const MixState& mix,const GenerationPlayback& p,size_t channels){
 validateMix(mix,channels);for(size_t i=0;i<channels;i++)if(mix.channels[i].mute!=p.mute[i]||mix.channels[i].solo!=p.solo[i])throw std::runtime_error("Generation mix conflicts with playback mute or solo state");
}
inline void validateGenerationHistory(const GenerationHistory& h,size_t channels,const std::vector<ClipSpec>& clips,const GenerationPlayback& current){
 if(h.nodes.empty()){if(h.selected)throw std::runtime_error("Invalid empty generation history");return;}
 if(h.nodes.size()>generationHistoryLimit||h.selected>=h.nodes.size())throw std::runtime_error("Invalid generation history size or selection");
 for(size_t i=0;i<h.nodes.size();i++){auto& n=h.nodes[i];if(n.name.empty()||n.name.size()>160||n.date.size()>80||n.notes.size()>4096||n.equipmentPath.size()>4096||(i==0?n.parent!=-1:n.parent<0||size_t(n.parent)>=i))throw std::runtime_error("Invalid generation ancestry or metadata");
  validateGenerationPlayback(n.state,channels,clips);if(n.mix)validateGenerationMix(*n.mix,n.state,channels);
  if(i){auto& parent=h.nodes[size_t(n.parent)];validateGenerationPair({parent.state,n.state,true,n.name,n.date},channels,clips,n.state);}
 }
 if(!sameGenerationPlayback(h.nodes[h.selected].state,current))throw std::runtime_error("Generation history differs from project playback");
}
inline bool sameGenerationClip(const ClipSpec& a,const ClipSpec& b){
 return a.track==b.track&&a.step==b.step&&a.path==b.path&&a.offset==b.offset&&a.length==b.length&&a.fadeIn==b.fadeIn&&a.fadeOut==b.fadeOut&&a.gain==b.gain&&a.take==b.take&&a.batch==b.batch&&a.dryPath==b.dryPath&&a.provenance==b.provenance&&a.date==b.date;
}
inline GenerationHistory remapGenerationHistory(GenerationHistory h,const std::vector<ClipSpec>& oldClips,const std::vector<ClipSpec>& clips,size_t channels,const GenerationPlayback& current){
 if(h.nodes.empty())return h;
 std::vector<size_t> mapping;std::vector<bool> used(clips.size(),false);
 for(auto& old:oldClips){size_t found=clips.size();for(size_t i=0;i<clips.size();i++)if(sameGenerationClip(old,clips[i])){if(found!=clips.size())throw std::runtime_error("Ambiguous generation take reference");found=i;}
  if(found==clips.size()||used[found])throw std::runtime_error("A historical take was removed or changed");mapping.push_back(found);used[found]=true;}
 for(size_t i=0;i<clips.size();i++)if(!used[i]&&(!clips[i].take||clips[i].active))throw std::runtime_error("New material affects historical playback");
 for(auto& n:h.nodes){if(n.state.active.size()!=oldClips.size())throw std::runtime_error("History take reference mismatch");std::vector<bool> next(clips.size(),false);for(size_t i=0;i<mapping.size();i++)next[mapping[i]]=n.state.active[i];n.state.active=std::move(next);}
 validateGenerationHistory(h,channels,clips,current);return h;
}
inline void editGenerationMetadata(GenerationHistory& h,size_t index,const std::string& name,const std::string& notes){
 if(index>=h.nodes.size()||name.empty()||name.size()>160||notes.size()>4096)throw std::runtime_error("Generation name must contain 1-160 bytes; notes maximum 4096 bytes");
 h.nodes[index].name=name;h.nodes[index].notes=notes;
}
inline GenerationHistory appendGenerationNode(GenerationHistory h,const GenerationPlayback& original,const GenerationPlayback& reduced,const std::string& name,const std::string& date,size_t channels,const std::vector<ClipSpec>& clips){
 if(h.nodes.empty()){h.nodes.push_back({-1,"Original multitrack",date,original});h.selected=0;}
 else{for(auto& n:h.nodes){if(n.state.active.size()+1!=original.active.size())throw std::runtime_error("Generation history take list changed");n.state.active.push_back(false);}validateGenerationHistory(h,channels,clips,original);}
 if(h.nodes.size()>=generationHistoryLimit)throw std::runtime_error("Generation history is full (16 states)");
 h.nodes.push_back({int(h.selected),name,date,reduced});h.selected=h.nodes.size()-1;validateGenerationHistory(h,channels,clips,reduced);return h;
}
inline GenerationPlayback planReducedPlayback(const GenerationPlayback& original,size_t channels,int target,int destination,size_t reduction,const std::vector<BounceArchiveSource>& sources,const std::vector<ClipSpec>& clips,bool reclaim){
 if(original.active.size()!=clips.size()||target<0||size_t(target)>=channels||reduction>=clips.size()||!clips[reduction].take||clips[reduction].track!=target||clips[reduction].active||original.active[reduction]||!clips[reduction].batch.empty())throw std::runtime_error("Invalid inactive reduction take");
 for(size_t i=0;i<channels;i++)if(original.solo[i])throw std::runtime_error("Clear channel solos before reversible commitment");
 if(original.committed[size_t(target)])throw std::runtime_error("Choose a spare source channel, not an already committed channel");
 for(size_t i=0;i<clips.size();i++){if(clips[i].active!=original.active[i])throw std::runtime_error("Take selection changed");if(i!=reduction&&clips[i].track==target)throw std::runtime_error("Destination channel must be empty except for the new reduction");}
 // Validate source identities even when the operator keeps their tape positions.
 auto next=original;auto released=planGenerationImport(original.sheet,channels,target,destination,sources,clips,true);
 next.sheet=reclaim?released:planGenerationImport(original.sheet,channels,target,destination,sources,clips,false);
 for(auto& s:sources){if(!original.committed[size_t(s.channel)])throw std::runtime_error("Commit each original source take before reduction switching");next.mute[size_t(s.channel)]=true;}
 next.committed[size_t(target)]=true;next.mute[size_t(target)]=false;next.active[reduction]=true;return next;
}
inline std::string bounceArchiveWaveName(const BounceArchiveHeader& h){return "Tape "+std::to_string(h.destination)+" - reduction.wav";}
inline std::string bounceManifest(const std::vector<AudioClip>& clips,const std::vector<size_t>& indices,const TapeSheet& sheet,int dest,double rate,uint64_t frames,bool mono){
 std::ostringstream s;s.imbue(std::locale::classic());
 s<<"ORION_BOUNCE 1\n"<<"Destination tape position "<<dest<<" / "<<sheet.capacity<<"\n"<<rate<<" Hz / "<<frames<<" frames\n"<<(mono?"Dual mono":"Stereo")<<" / equal-weight average / 24-bit PCM / no added processing\n";
 for(auto i:indices){auto& c=clips.at(i).spec;s<<"Source channel "<<c.track+1<<" / tape "<<sheet.allocation.at(size_t(c.track))<<" / "<<std::quoted(c.path)<<" / provenance "<<std::quoted(c.provenance)<<"\n";}
 return s.str();
}
}
