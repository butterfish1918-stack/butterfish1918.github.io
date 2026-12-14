#include "recall_policy.hpp"
#include "session_change.hpp"
#include "project_save_target.hpp"
#include "hardware_preflight.hpp"
#include "hardware_alignment.hpp"
#include "take_destination.hpp"
#include "input_meter.hpp"
#include "record_input.hpp"
#include "engine.hpp"
#include "audio_health.hpp"
#include "read_ahead.hpp"
#include "effect_audition.hpp"
#include "plugin_library.hpp"
#include "chain_preset.hpp"
#include "workspace.hpp"
#include "usability_flow.hpp"
#include "studio_context.hpp"
#include "session_overview.hpp"
#include "timeline.hpp"
#include "passage.hpp"
#include "rehearsal.hpp"
#include "punch.hpp"
#include "take_comp.hpp"
#include "patchbay.hpp"
#include "modular_insert.hpp"
#include "batch_review.hpp"
#include "recording_snapshot.hpp"
#include "generation_equipment.hpp"
#include "production_comparison.hpp"
#include "studio_profile.hpp"
#include "era_desk.hpp"
#include "method_assistant.hpp"
#include "historical_equipment.hpp"
#include "recording_preflight.hpp"
#include "tape_bounce.hpp"
#include "midi_timeline.hpp"
#include "mixer.hpp"
#include "rack.hpp"
#include "latency.hpp"
#include "package.hpp"
#include "project_folder.hpp"
#include "archive_original.hpp"
#include "archive_cd.hpp"
#include "archive_vinyl.hpp"
#include "archive_inspection.hpp"
#include "archive_restoration.hpp"
#include "archive_editions.hpp"
#include "archive_album.hpp"
#include "archive_assembly.hpp"
#include "archive_flac_tags.hpp"
#include "archive_backup.hpp"
#include "device_watch.hpp"
#include "plugin_crash_journal.hpp"
#include "performance_profile.hpp"
#include "release_update.hpp"
#include "recovery.hpp"
#include "recording_recovery.hpp"
#include "print.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <chrono>
#include <array>
using namespace orion;
static void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
static void write16(std::ostream& f,uint16_t n){f.put(char(n&255));f.put(char(n>>8));}
static void write32(std::ostream& f,uint32_t n){write16(f,uint16_t(n));write16(f,uint16_t(n>>16));}
static void wavHeader(std::ostream& f,uint32_t n,uint32_t sr){f.write("RIFF",4);write32(f,36+n*4);f.write("WAVEfmt ",8);write32(f,16);write16(f,1);write16(f,2);write32(f,sr);write32(f,sr*4);write16(f,4);write16(f,16);f.write("data",4);write32(f,n*4);}
static void render(Session s,const char* path){auto e=std::make_unique<Engine>();e->load(std::move(s),48000);auto frames=e->frames();check(frames<0x3ffffff0,"WAV too large");std::ofstream f(path,std::ios::binary);check(bool(f),"Cannot open output");wavHeader(f,uint32_t(frames),48000);e->start();std::array<float,512> l{},r{};for(uint64_t i=0;i<frames;i+=512){int n=int(std::min<uint64_t>(512,frames-i));e->process(l.data(),r.data(),n);for(int j=0;j<n;j++){write16(f,uint16_t(int16_t(std::lround(std::clamp(l[j],-1.f,1.f)*32767))));write16(f,uint16_t(int16_t(std::lround(std::clamp(r[j],-1.f,1.f)*32767))));}}check(bool(f),"Write failed");}
static void testCd(){
 auto tracks=cdTracks({0,588,1764});check(tracks.size()==2&&tracks[1].first==588&&tracks[1].last==1764,"CD TOC sector mapping");
 auto reader=[](uint64_t,int32_t* l,int32_t* r,int n){for(int i=0;i<n;++i){l[i]=INT32_MIN;r[i]=2147418112;}return true;};
 std::ostringstream a,b;uint64_t count=0;writeCdTrack(a,tracks[0],reader,[]{return false;},[&](uint64_t n){count+=n;});writeCdTrack(b,tracks[0],reader,[]{return false;},[](uint64_t){});
 auto bytes=a.str();check(count==588&&bytes.size()==44+588*4&&bytes==b.str()&&bytes.substr(0,4)=="RIFF"&&uint8_t(bytes[44])==0&&uint8_t(bytes[45])==128&&uint8_t(bytes[46])==255&&uint8_t(bytes[47])==127,"CD PCM exact signed extrema and repeat output");
 bool failed=false;try{cdTracks({0,589});}catch(...){failed=true;}check(failed,"Non-sector TOC rejected");
 failed=false;try{std::ostringstream out;writeCdTrack(out,tracks[0],reader,[]{return true;},[](uint64_t){});}catch(...){failed=true;}check(failed,"CD cancellation");
 failed=false;try{std::ostringstream out;writeCdTrack(out,tracks[0],[](uint64_t,int32_t*,int32_t*,int){return false;},[]{return false;},[](uint64_t){});}catch(...){failed=true;}check(failed,"CD read failure");
 std::cout<<"CD extraction PCM and boundary tests passed\\n";
}
static void testVinyl(){
 float l[]={-.5f,-1.f,.2f},r[]={.4f,.1f,.8f};auto v=vinylLevel(l,r,3);check(v.valid&&v.left==1.f&&v.right==.8f&&v.clipped==1,"Vinyl stereo peak and clipping");
 l[0]=2;check(!vinylLevel(l,r,3).valid,"Vinyl invalid input rejected");
 check(vinylRate(96000)&&!vinylRate(0)&&!vinylRate(44100.5),"Vinyl device rate validation");
 auto report=vinylReport(96000,1000,1,{10,500},"Interface / L: 1 / R: 2");check(report.find("96000 1000 1")!=std::string::npos,"Vinyl marker report");
 bool rejected=false;try{vinylReport(96000,1000,0,{500,500},"Interface");}catch(...){rejected=true;}check(rejected,"Vinyl duplicate marker rejected");
 rejected=false;try{vinylReport(96000,1000,1001,{},"Interface");}catch(...){rejected=true;}check(rejected,"Vinyl invalid clipped count rejected");
 std::cout<<"Vinyl capture validation and metering tests passed\\n";
}
static void testArchiveInspection(){
 ArchiveInspection a(4,44100);float l[]={0,1,0,0},r[]={.1f,.1f,.1f,.1f};a.add(l,r,2);a.add(l+2,r+2,2);check(a.seen==4&&a.clipped[0]==1&&a.impulses[0]==1&&std::abs(a.dc(0)-.25)<1e-9&&std::abs(a.rms(0)-.5)<1e-9,"Archive analysis exact stats and cross-block impulse");
 bool bad=false;try{a.add(l,r,1);}catch(...){bad=true;}check(bad,"Analysis rejects excess frames");
 ArchiveInspection tone(8192,8192);std::array<float,8192> signal{};for(size_t i=0;i<signal.size();++i)signal[i]=.5f*float(std::sin(2*3.141592653589793*50*i/8192));tone.spectrum(signal.data(),signal.data(),8192);check(tone.spectrumDb(2)>tone.spectrumDb(3)+30,"50 Hz frequency probe distinguishes 60 Hz");
 std::cout<<"Archive waveform, metrics and frequency probes passed\\n";
}
static void testArchiveRestoration(){
 RestorationRecipe r;r.dc=true;r.click=.5;RestoreChannel c(r,44100,.1);check(std::abs(c.process(.1,.1,.1,true))<1e-12,"DC removal");check(std::abs(c.process(.1,.9,.1,true))<1e-12&&c.clicks==1,"Isolated click repair");check(c.process(.1,.9,.6,true)>.7,"Musical transient protection");
 RestorationRecipe hum;hum.hum=50;RestoreChannel notch(hum,44100,0);double e=0;for(int i=0;i<88200;++i){double x=.2*std::sin(2*3.141592653589793*50*i/44100),y=notch.process(x,x,x,false);if(i>=44100)e+=y*y;}check(e/44100<1e-5,"50 Hz notch attenuation");
 AssetFingerprint f;f.bytes=4096;RestorationVersion v{f.name(),f.name(),f.name(),"2026-12-13",r,1};auto saved=readRestoration(writeRestoration(v));check(saved.recipe.dc&&saved.recipe.click==.5&&saved.clicks==1,"Restoration recipe persistence");bool failed=false;try{readRestoration(writeRestoration(v)+"extra");}catch(...){failed=true;}check(failed,"Trailing recipe data rejected");
 std::cout<<"Archive restoration DSP and recipe tests passed\\n";
}
static void testAdvancedRestoration(){
 RestorationRecipe r;r.crackle=.5;RestoreChannel c(r,44100,0);auto y=c.process(.01,.12,.01,true);check(y<.12&&y>.01&&c.crackles==1,"Conservative de-crackle");
 check(c.process(.01,.12,.09,true)==.12&&c.crackles==1,"De-crackle transient protection");
 RestorationRecipe hum;hum.hum=50;hum.harmonics=3;RestoreChannel notch(hum,44100,0);double e=0;for(int i=0;i<88200;++i){double x=.1*std::sin(2*3.141592653589793*150*i/44100),y=notch.process(x,x,x,false);if(i>=44100)e+=y*y;}check(e/44100<1e-5,"Third harmonic rejection");
 auto g=restorationMatch(.5,.25);check(g[0]==.5f&&g[1]==1.f,"Attenuation-only RMS matching");
 AssetFingerprint f;f.bytes=4096;RestorationVersion v{f.name(),f.name(),f.name(),"2026-12-13",r,0};v.crackles=3;v.originalRms=.5;v.restoredRms=.25;auto saved=readRestoration(writeRestoration(v));check(saved.crackles==3&&saved.recipe.crackle==.5&&saved.originalRms==.5,"V2 restoration roundtrip");
 std::ostringstream legacy;legacy<<"ORION_RESTORATION 1\n"<<std::quoted(f.name())<<" "<<std::quoted(f.name())<<" "<<std::quoted(f.name())<<" "<<std::quoted(std::string("2026-12-13"))<<"\n1 0 0 0 0 0\n";auto old=readRestoration(legacy.str());check(old.recipe.harmonics==1&&old.recipe.crackle==0&&old.originalRms==-1,"V1 migration");
 std::cout<<"Advanced restoration, matching and migration passed\n";
}
static void testSpectralRestoration(){
 std::array<float,noiseFFT> s{};for(int i=0;i<noiseFFT;++i)s[i]=.1f*float(std::sin(2*3.14159265358979323846*51*i/noiseFFT));NoiseProfile p;p.add(s.data());std::array<double,noiseFFT> out{};p.apply(s.data(),0,out);double err=0;for(int i=0;i<noiseFFT;++i)err=std::max(err,std::abs(out[i]-s[i]*noiseWindow(i)*noiseWindow(i)));check(err<1e-9,"FFT inverse reconstruction");{auto invalid=s;invalid[0]=std::numeric_limits<float>::quiet_NaN();bool rejected=false;try{p.apply(invalid.data(),12,out);}catch(...){rejected=true;}check(rejected,"Nonfinite spectral input rejected");}p.apply(s.data(),12,out);double before=0,after=0;for(int i=0;i<noiseFFT;++i){double a=s[i]*noiseWindow(i)*noiseWindow(i);before+=a*a;after+=out[i]*out[i];}check(after<before*.08&&after>before*.05,"Profile attenuation floor");
 RestorationRecipe r;r.noiseDb=6;r.profileFrames=4096;AssetFingerprint f;f.bytes=4096;RestorationVersion v{f.name(),f.name(),f.name(),"2026-12-13",r,0};auto back=readRestoration(writeRestoration(v));check(back.recipe.noiseDb==6&&back.recipe.profileFrames==4096,"Spectral recipe persistence");
 std::cout<<"Spectral restoration passed\n";
}
static void testExternalEditions(){
 EditionMeter m;m.add(.5f);m.add(-.5f);auto a=m.result();check(a.peak==.5&&a.rms==.5,"Edition peak and RMS");
 AssetFingerprint f;f.bytes=4096;ExternalEdition e{f.name(),f.name(),f.name(),"2026-12-13","mastering","Ozone","User declared EQ",24,a,a};auto v=readEdition(writeEdition(e));check(v.kind=="mastering"&&v.software=="Ozone"&&v.before.rms==.5,"Edition provenance roundtrip");
 bool rejected=false;try{e.kind="original";writeEdition(e);}catch(...){rejected=true;}check(rejected,"External edition cannot declare itself original");
 std::cout<<"External edition provenance and metrics passed\n";
}
static void testArchiveAlbum(){
 AssetFingerprint f;f.bytes=4096;AlbumPlan p{f.name(),"Artist","Album","1974","LP-1",4,1000,parseAlbumTracks("0 | First\n320 | Second\n720 | Third")};auto a=readAlbum(writeAlbum(p));check(a.firstNumber==4&&a.tracks.size()==3&&trackEnd(a,0)==320&&trackEnd(a,2)==1000,"Gapless album boundaries and plan");
 bool bad=false;try{a.tracks[1].start=0;writeAlbum(a);}catch(...){bad=true;}check(bad,"Reject overlapping or empty tracks");
 bad=false;try{parseAlbumTracks("-1 | Invalid");}catch(...){bad=true;}check(bad,"Reject negative start");
 std::cout<<"Album plan validation passed\n";
}
static void testArchiveAssembly(){
 AssetFingerprint f;f.bytes=4096;std::vector<AssemblySource> s{{f.name(),1000,44100,16,2},{f.name(),2000,96000,24,2}};auto t=parseAssembly("2 | 10 | 200 | Side B\n1 | 0 | 1000 | CD track");validateAssembly(s,t,true);check(t[0].source==1&&t[1].last==1000&&assemblyManifest(s,t,"Artist","Album",true).find("Side B")!=std::string::npos,"Multi-source assembly order and provenance");
 bool bad=false;try{t[0].last=2001;validateAssembly(s,t,true);}catch(...){bad=true;}check(bad,"Reject out of bounds assembly");
 t[0].last=200;s[1].bits=32;bad=false;try{validateAssembly(s,t,true);}catch(...){bad=true;}check(bad,"Reject unsupported FLAC resolution");validateAssembly(s,t,false);
 std::cout<<"Multi-source assembly validation passed\n";
}
static void testArchiveCompletion(){
 {auto root=std::filesystem::temp_directory_path()/("orion-flac-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));if(!std::filesystem::create_directory(root))throw std::runtime_error("Cannot create FLAC fixture folder");struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};auto file=root/"track.flac";auto put=[&](const std::string& s){std::ofstream o(file,std::ios::binary);o.write(s.data(),s.size());};auto read=[&](){std::ifstream i(file,std::ios::binary);return std::string(std::istreambuf_iterator<char>(i),{});};std::string original="fLaC";original.push_back(char(128));original.push_back(0);original.push_back(0);original.push_back(34);original+=std::string(34,'\0');original+="PCMFRAMES";put(original);tagFlacFile(file,{{"TITLE","Verified"}});auto tagged=read();check(tagged.find("TITLE=Verified")!=std::string::npos&&tagged.substr(tagged.size()-9)=="PCMFRAMES","Staged FLAC replacement preserves frames");put("bad FLAC");bool failed=false;try{tagFlacFile(file,{{"TITLE","Test"}});}catch(...){failed=true;}check(failed&&read()=="bad FLAC"&&!std::filesystem::exists(root/"track.flac.tagging"),"Failed tag rewrite leaves original and clears staging");put(original);{std::ofstream stage(root/"track.flac.tagging");stage<<"existing";}failed=false;try{tagFlacFile(file,{{"TITLE","Test"}});}catch(...){failed=true;}check(failed&&read()==original&&std::filesystem::exists(root/"track.flac.tagging"),"Existing tag staging and source preserved");}
 check(cdWaveBytes({1,0,588})==44+588*4,"Exact CD WAV size");
 std::string f="fLaC";f.push_back(char(128));f.push_back(0);f.push_back(0);f.push_back(34);f+=std::string(34,'\0');f+="AUDIOFRAMES";std::istringstream in(f);std::ostringstream out;auto t=flacComments({{"ARTIST","Artist"},{"TITLE","Track"}});rewriteFlacMetadata(in,out,{t});auto v=out.str();check(v.substr(0,4)=="fLaC"&&v.find("ARTIST=Artist")!=std::string::npos&&v.substr(v.size()-11)=="AUDIOFRAMES","FLAC comments preserve encoded frames");check((static_cast<unsigned char>(v[42])&127)==4&&(static_cast<unsigned char>(v[42])&128),"FLAC last metadata flag");
 std::vector<BackupItem> a{{"a.wav",4,5},{"b.wav",8,9}},b{{"a.wav",4,6},{"c.wav",8,9}};auto diff=backupDifferences(a,b);check(diff.size()==3&&backupDifferences(a,a).empty()&&backupManifest(a).find("FNV1A64")!=std::string::npos,"Backup inventory comparison");
 std::cout<<"FLAC tagging and backup comparison passed\n";
}
static void testDeviceWatch(){
 check(validDeviceFormat(48000,256,2,2)&&!validDeviceFormat(0,256,2,2)&&!validDeviceFormat(48000,256,2,1),"Device format validation");
 DeviceWatch w;w.begin(100,48000,256,true);check(w.ready(110)&&!w.poll(1100)&&w.poll(1101)&&!w.ready(1101)&&!w.poll(1200)&&w.stalls==1,"Callback watchdog one event per stall");w.beat(1300);check(!w.poll(1300)&&!w.ready(1300),"Recovered callbacks remain gated until notice handled");w.notice=false;check(w.ready(1300),"Callback recovery permits manual restart after notice");check(!validDeviceFormat(384000,256,2,2),"Unsupported engine sample rate rejected");DeviceWatch gap;gap.begin(100,48000,256,true);gap.beat(1101);check(gap.stalls==1&&gap.notice&&!gap.ready(1101),"Returning callback detects gap before UI poll");gap.beat(1102);check(gap.stalls==1&&!gap.poll(1102)&&!gap.ready(1102),"Returning callbacks cannot clear unhandled interruption");gap.notice=false;check(gap.ready(1102),"Explicit interruption handling allows manual restart");check(deviceTimeout(1e-300,256)==1000&&deviceTimeout(48000,2147483647)==1000,"Invalid device values cannot overflow watchdog deadline");w.end();check(!w.ready(1301)&&w.stops==1&&w.notice,"Device stop latch");w.begin(1400,48000,256,false);check(!w.ready(1400),"Invalid setup rejected");
 std::cout<<"Device lifecycle and callback watchdog passed\n";
}
static void testPluginCrashJournal(){
 auto path=std::filesystem::absolute("Test effect.vst3").u8string();PluginCrashJournal j;j.add(path);j.add(path);auto saved=writePluginCrashJournal(j);check(readPluginCrashJournal(saved).candidates.size()==1,"Plugin crash journal deduplication");
 bool bad=false;try{readPluginCrashJournal(saved+"extra");}catch(...){bad=true;}check(bad,"Crash journal rejects trailing data");bad=false;try{j.add("relative.vst3");}catch(...){bad=true;}check(bad,"Crash journal rejects relative paths");
 PluginLibrary lib;lib.begin(path,"2026-12-13");check(lib.recover()&&lib.blocked(path),"Interrupted specific load remains quarantined");lib.retry(path);check(!lib.blocked(path),"Explicit retry releases only individual quarantine");
 std::cout<<"Plugin session crash journal passed\n";
}
static void testPerformanceProfile(){
 ClipTrackIndex index;std::array<int,6> tracks{2,0,2,1,0,2};check(index.build(tracks.size(),[&](size_t i){return tracks[i];}),"Build fixed clip index");check(index.counts[2]==3&&index.indices[2][0]==0&&index.indices[2][1]==2&&index.indices[2][2]==5&&index.indices[0][1]==4,"Preserve clip mix order by track");check(!index.build(1,[](size_t){return 16;})&&index.counts[2]==0,"Reject invalid track");check(!index.build(clipLimit+1,[](size_t){return 0;}),"Reject oversized clip index");
 StageProfiler p;for(int i=0;i<32;++i){ProfileBlock b(p);b.mark(AudioStage::Setup);b.mark(AudioStage::Master);}check(p.stages[size_t(AudioStage::Setup)].count==2&&p.stages[size_t(AudioStage::Master)].count==2,"Sample 1 in 16 transport blocks");p.reset();check(p.stages[0].count==0,"Reset performance counters");
 std::cout<<"Fixed clip index and sampled performance profiler passed\n";
}
// Composed signal-path fixture: synthetic processors are exact delays, not third-party VST3s.
static void testComposedSignalPath(){
 constexpr int sourceFrames=128,renderFrames=256;
 const std::array<int,4> pulses{0,17,95,127};
 auto pulse=[&](int f){return std::find(pulses.begin(),pulses.end(),f)!=pulses.end();};
 for(const auto& schedule:std::array<std::array<int,5>,4>{{{{1,1,1,1,1}},{{7,7,7,7,7}},{{64,64,64,64,64}},{{3,31,2,17,11}}}}){
  std::array<int,16> recording{},effects{};recording[0]=13;recording[1]=21;effects[0]=11;effects[1]=2;
  const auto group=planGroups({9,5,0,0});auto timing=planMixTiming(3,recording,effects,group.maximum+7);
  check(timing.boundary==21&&timing.final.maximum==32&&timing.final.total()==48,"Composed compensation plan");
  StereoDelay layerA,layerB,alignA,alignB,source1,rec0,rec1,firstFX,secondFX,otherFX,keyDelay,group0,group1,groupAlign0,groupAlign1,direct,master;
  layerA.prepare(3);layerB.prepare(8);alignA.prepare(5);alignB.prepare(0);source1.prepare(8);rec0.prepare(5);rec1.prepare(13);
  firstFX.prepare(7);secondFX.prepare(4);otherFX.prepare(2);keyDelay.prepare(7);group0.prepare(9);group1.prepare(5);groupAlign0.prepare(group.delay[0]);groupAlign1.prepare(group.delay[1]);direct.prepare(group.maximum);master.prepare(7);
  std::array<StereoDelay,3> pre,post;for(int i=0;i<3;i++){pre[i].prepare(timing.pre[i]);post[i].prepare(timing.final.channelDelay[i]);}
  std::array<PrintProgress,2> dryProgress,wetProgress;std::array<AudioData,2> dry,wet;
  for(int i=0;i<2;i++){dryProgress[i].skip=8;wetProgress[i].skip=recording[i];dry[i].left.resize(sourceFrames);dry[i].right.resize(sourceFrames);wet[i].left.resize(sourceFrames);wet[i].right.resize(sourceFrames);}
  for(int base=0,block=0;base<renderFrames;++block){
   const int n=std::min(schedule[size_t(block)%schedule.size()],renderFrames-base);
   std::array<std::array<float,64>,3> l{},r{},keysL{},keysR{};std::array<float,64> al{},ar{},bl{},br{},kl{},kr{},outL{},outR{};
   for(int j=0;j<n;++j)if(pulse(base+j)){al[j]=bl[j]=.0625f;ar[j]=br[j]=.03125f;l[1][j]=.25f;r[1][j]=.125f;l[2][j]=.125f;r[2][j]=.0625f;}
   layerA.process(al.data(),ar.data(),n);layerB.process(bl.data(),br.data(),n);alignA.process(al.data(),ar.data(),n);alignB.process(bl.data(),br.data(),n);
   sumOutput({0,1,0,false},LayerSettings{},al.data(),ar.data(),l[0].data(),r[0].data(),n);sumOutput({0,1,0,false},LayerSettings{},bl.data(),br.data(),l[0].data(),r[0].data(),n);
   source1.process(l[1].data(),r[1].data(),n);
   for(int i=0;i<2;i++)dryProgress[i].capture(dry[i],l[i].data(),r[i].data(),n,base);
   rec0.process(l[0].data(),r[0].data(),n);rec1.process(l[1].data(),r[1].data(),n);
   for(int i=0;i<2;i++)wetProgress[i].capture(wet[i],l[i].data(),r[i].data(),n,base);
   for(int i=0;i<3;i++){pre[i].process(l[i].data(),r[i].data(),n);keysL[i]=l[i];keysR[i]=r[i];}
   copySidechain({1,.5f},2,keysL[1].data(),keysR[1].data(),kl.data(),kr.data(),n);
   firstFX.process(l[0].data(),r[0].data(),n);keyDelay.process(kl.data(),kr.data(),n);
   for(int j=0;j<n;j++){bool on=pulse(base+j-28);check(l[0][j]==(on?.125f:0.f)&&kl[j]==(on?.125f:0.f)&&kr[j]==(on?.0625f:0.f),"Second insert key and main aligned across variable blocks");}
   secondFX.process(l[0].data(),r[0].data(),n);otherFX.process(l[1].data(),r[1].data(),n);
   for(int i=0;i<3;i++)post[i].process(l[i].data(),r[i].data(),n);
   group0.process(l[0].data(),r[0].data(),n);groupAlign0.process(l[0].data(),r[0].data(),n);group1.process(l[1].data(),r[1].data(),n);groupAlign1.process(l[1].data(),r[1].data(),n);direct.process(l[2].data(),r[2].data(),n);
   for(int j=0;j<n;j++){outL[j]=l[2][j];outR[j]=r[2][j];}
   sumGroup({"Group A",1,false},l[0].data(),r[0].data(),outL.data(),outR.data(),n);sumGroup({"Group B",1,false},l[1].data(),r[1].data(),outL.data(),outR.data(),n);master.process(outL.data(),outR.data(),n);
   for(int j=0;j<n;j++){bool on=pulse(base+j-48);check(outL[j]==(on?.5f:0.f)&&outR[j]==(on?.25f:0.f),"Composed master impulse alignment and no spurious samples");}
   base+=n;
  }
  for(int i=0;i<2;i++){check(dryProgress[i].ready&&!dryProgress[i].failed&&wetProgress[i].ready&&!wetProgress[i].failed,"Complete compensated dry and wet print");for(int f=0;f<sourceFrames;f++){float v=pulse(f)?(i==0?.125f:.25f):0.f;check(dry[i].left[f]==v&&wet[i].left[f]==v&&dry[i].right[f]==v*.5f&&wet[i].right[f]==v*.5f,"Print starts at source sample zero and retains last impulse");}}
 }
 std::cout<<"Composed signal path passed: layers, prints, clips, sidechain, groups, master, variable blocks\\n";
}
static void testFractionalClipEdits(){
 auto audio=std::make_shared<AudioData>();audio->rate=32000;audio->left.resize(64000);audio->right.resize(64000);
 for(size_t i=0;i<audio->left.size();i++){audio->left[i]=float(.5*std::sin(double(i)*.071));audio->right[i]=float(.3*std::cos(double(i)*.097));}
 for(double bpm:{113.5,137.,179.})for(double rate:{44100.,48000.,96000.}){
  ClipSpec original;original.path="fixture.wav";original.step=3;original.offset=.12345;original.length=.93;original.fadeIn=.04;original.fadeOut=.05;
  auto pieces=editTimelineClip(original,TimelineEdit::Split,7,1,64,bpm);
  auto full=clipSampleWindow(original,rate,bpm),left=clipSampleWindow(pieces[0],rate,bpm),right=clipSampleWindow(pieces[1],rate,bpm);
  check(left.first==full.first&&left.last==right.first&&right.last==full.last,"Adjacent split shares absolute sample boundary");
  size_t count=size_t(full.last+17);
  std::vector<float> wholeL(count),wholeR(count),splitL(count),splitR(count),streamL(count),streamR(count);
  AudioClip whole{original,audio};whole.mix(wholeL.data(),wholeR.data(),int(count),0,rate,bpm);
  for(auto& spec:pieces){
   AudioClip clip{spec,audio};StereoReadAhead cache(audio->left.size()+1,0);check(cache.write(audio->left.data(),audio->right.data(),audio->left.size())==audio->left.size(),"Fixture cache fill");
   for(size_t pos=0,block=0;pos<count;++block){
    constexpr int sizes[]={7,127,1,511,64};int n=int(std::min<size_t>(sizes[block%5],count-pos));
    clip.mix(splitL.data()+pos,splitR.data()+pos,n,pos,rate,bpm);
    check(mixReadAhead(spec,cache,audio->left.size(),audio->rate,streamL.data()+pos,streamR.data()+pos,n,pos,rate,bpm),"Fractional split stream available");pos+=size_t(n);
   }
  }
  for(size_t f=0;f<count;f++){check(std::abs(wholeL[f]-splitL[f])<2e-6f&&std::abs(wholeR[f]-splitR[f])<2e-6f,"Split preserves original sample phase and fades");check(splitL[f]==streamL[f]&&splitR[f]==streamR[f],"Resident and streamed split samples match exactly");}
  auto trimmed=editTimelineClip(original,TimelineEdit::TrimStart,7,1,64,bpm,2.).front();trimmed.fadeIn=0;
  auto noFade=original;noFade.fadeIn=0;std::fill(wholeL.begin(),wholeL.end(),0);std::fill(wholeR.begin(),wholeR.end(),0);std::fill(splitL.begin(),splitL.end(),0);std::fill(splitR.begin(),splitR.end(),0);
  AudioClip{noFade,audio}.mix(wholeL.data(),wholeR.data(),int(count),0,rate,bpm);AudioClip{trimmed,audio}.mix(splitL.data(),splitR.data(),int(count),0,rate,bpm);
  for(size_t f=size_t(right.first);f<full.last;f++)check(std::abs(wholeL[f]-splitL[f])<2e-6f&&std::abs(wholeR[f]-splitR[f])<2e-6f,"Trim preserves stationary source phase");
  auto constant=std::make_shared<AudioData>();constant->rate=audio->rate;constant->left.assign(64000,.5f);constant->right.assign(64000,.25f);
  ClipSpec ca;ca.path="a.wav";ca.step=3;ca.length=.85;ClipSpec cb=ca;cb.path="b.wav";cb.step=7;cb.length=1.;
  auto cross=timelineCrossfade({ca,cb},0,7,1,64,bpm);auto wa=clipSampleWindow(cross.first,rate,bpm),wb=clipSampleWindow(cross.second,rate,bpm);
  count=size_t(wb.last+1);std::vector<float> cl(count),cr(count);AudioClip{cross.first,constant}.mix(cl.data(),cr.data(),int(count),0,rate,bpm);AudioClip{cross.second,constant}.mix(cl.data(),cr.data(),int(count),0,rate,bpm);
  for(size_t f=wb.first;f<wa.last;f++)check(std::abs(cl[f]-.5f)<1e-6f&&std::abs(cr[f]-.25f)<1e-6f,"Complementary crossfade constant level at fractional grid");
 }
 std::cout<<"Fractional clip splits, trims, resident/streamed parity and crossfades passed\\n";
}
static void selfTest(){testComposedSignalPath();testFractionalClipEdits();
 {ClipSpec c;c.step=8;c.offset=.5;c.length=2;auto w=waveformWindow(c,12,20,120,4);check(w.visible()&&w.firstStep==12&&w.lastStep==20&&w.sourceFirst==1&&w.sourceLast==2,"Trimmed waveform maps visible intersection to source");
 auto shortFile=waveformWindow(c,0,32,120,1.5);check(shortFile.visible()&&shortFile.firstStep==8&&shortFile.lastStep==16&&shortFile.sourceLast==1.5,"Shortened source waveform occupies only its actual timeline interval");
 check(!waveformWindow(c,0,8,120,4).visible()&&!waveformWindow(c,24,32,120,4).visible()&&!waveformWindow(c,0,32,120,.5).visible(),"No waveform for disjoint or unavailable source");}
 {ClipSpec a;a.take=true;a.track=0;ClipSpec b=a;b.path="donor.wav";std::vector<ClipSpec> clips{a,b};bool rejected=false;
 try{validateCompRecipe({{1,{0,12,0}}},clips,0,16,120,48000,48000);}catch(...){rejected=true;}check(rejected,"Comp cannot silently truncate requested passage");
 validateCompRecipe({{1,{0,16,0}}},clips,0,16,120,48000,95999);
 AudioClip invalid;invalid.spec.take=true;check(!fullCompTake(invalid,0,0)&&!fullCompTake(invalid,48000,0),"Empty comp sources rejected");}
 {namespace fs=std::filesystem;auto root=fs::temp_directory_path()/("orion-journal-archive-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));if(!fs::create_directory(root))throw std::runtime_error("Cannot create journal fixture directory");struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};auto pending=root/"Plugin session pending.txt",archived=root/"Plugin session report.txt";auto put=[](const fs::path& f,const std::string& s){std::ofstream o(f,std::ios::binary);o<<s;if(!o)throw std::runtime_error("Fixture write failed");};auto get=[](const fs::path& f){std::ifstream in(f,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};put(pending,"original journal");put(archived,"previous report");bool rejected=false;try{archivePluginCrashJournal(pending,archived);}catch(...){rejected=true;}check(rejected&&get(pending)=="original journal"&&get(archived)=="previous report","Conflicting archive retains both journals");fs::remove(archived);archivePluginCrashJournal(pending,archived);check(!fs::exists(pending)&&get(archived)=="original journal","Recovery acknowledgement retains exact previous journal bytes");rejected=false;try{archivePluginCrashJournal(pending,root/"new report.txt");}catch(...){rejected=true;}check(rejected&&!fs::exists(root/"new report.txt"),"Missing journal cannot be acknowledged");}  {ClipSpec a,b;check(sameTimelineEdit(a,b),"Identical timeline edit is a no-op");b.inCurve=FadeCurve::Smooth;check(!sameTimelineEdit(a,b),"Fade curve change is a real edit");}  {InsertTiming a{10,2,2},b{20,4,2};check(a.matches({10,2,2})&&!a.matches({15,2,2})&&!b.matches({15,4,2}),"Opposite insert latency changes detected independently");check(!a.matches({10,3,2})&&!a.matches({10,2,4})&&!InsertTiming{10,1,2}.validEffect(),"Changed insert layout rejected");BusTopology stereo;stereo.inputs[0]=2;stereo.outputs[0]=2;check(stereo.valid(false),"Stereo main insert supported");auto aux=stereo;aux.inputs[1]=2;check(aux.valid(false)&&!stereo.matches(aux,false),"Auxiliary bus activation changes topology");auto wrong=aux;wrong.inputs[0]=1;wrong.inputs[1]=1;wrong.inputs[2]=2;check(!wrong.valid(false)&&!aux.matches(wrong,false),"Same total input count cannot conceal invalid bus topology");auto moved=aux;moved.inputs[1]=0;moved.inputs[2]=2;check(!moved.valid(false),"Aux input must be first auxiliary bus");BusTopology synth;synth.outputs[0]=2;synth.outputs[1]=1;check(synth.valid(true),"Mono and stereo instrument outputs supported");auto shifted=synth;shifted.outputs[1]=0;shifted.outputs[2]=1;check(shifted.valid(true)&&!synth.matches(shifted,true),"Same total outputs but changed bus order rejected");shifted.extraEnabled=true;check(!shifted.valid(true),"Enabled bus outside renderer capacity rejected");synth.inputs[0]=1;check(!synth.valid(true),"Unexpected instrument input rejected");float l[]={1.f,.25f},r[]={.5f,-.5f};check(finiteStereoGain(l,r,2,4),"Finite master gain");l[0]=std::numeric_limits<float>::max();check(!finiteStereoGain(l,r,2,4),"Master overflow detected before sanitizing");l[0]=std::numeric_limits<float>::quiet_NaN();check(!finiteStereoGain(l,r,2,0),"Nonfinite mix detected even at zero gain");l[0]=r[0]=std::numeric_limits<float>::max();monitorMaster(l,r,1,1,true,false,false);check(l[0]==1&&r[0]==1,"Mono monitor avoids overflow in stereo average");}  {constexpr uint64_t maxStereo=(0xffffffffull-65536ull)/6;check(recordingBlockFits(maxStereo-32,32,2)&&!recordingBlockFits(maxStereo-31,32,2)&&!recordingBlockFits(UINT64_MAX,32,2),"RIFF recording limit");check(finalizedRecordingMatches(48000,48000,2,2,48000,48000)&&!finalizedRecordingMatches(48000,47999,2,2,48000,48000)&&!finalizedRecordingMatches(0,0,2,2,48000,48000)&&!finalizedRecordingMatches(48000,48000,2,1,48000,48000),"Final WAV verification requires expected frames, channels, rate and nonempty audio");}  {std::atomic<int> pending{2};retryMidiTransport(pending,1);check(pending.load()==2,"Newer external Stop survives requeued Start");pending=0;retryMidiTransport(pending,2);check(pending.load()==2,"Uncontended external command requeued");retryMidiTransport(pending,0);check(pending.load()==2,"Empty command preserves pending transport");}  {float left[]={0,.1f,0,.2f,.3f,.4f,0},right[]={0,0,0,0,0,0,0};check(hardwareTransient(left,right,7,.15)==3,"Transient candidate ignores isolated spikes");check(hardwareTransient(left,right,7,.8)==-1,"No transient detected");check(hardwareDelayMs(52.5,20)==32.5,"Reference delay calculation");auto c=alignedHardwareClip("return.wav",0,8,12.5,48000,96000,2,16,120);check(c.step==8&&std::abs(c.offset-.0125)<1e-12&&c.length==1&& !c.take,"Sample-rounded non-destructive return alignment");bool bad=false;try{alignedHardwareClip("return.wav",0,0,-1,48000,96000,2,16,120);}catch(...){bad=true;}check(bad,"Negative correction rejected");bad=false;try{alignedHardwareClip("return.wav",0,0,3000,48000,96000,2,16,120);}catch(...){bad=true;}check(bad,"Entire source trim rejected");} check(orion::timelineZoomAt(160,1,80,.5).span==1&&orion::timelineNudge(0,-1,1,160)==0&&orion::timelineNudge(159,1,4,160)==160&&orion::timelineNudge(8,-1,4,160)==4,"Step-level navigation clamps boundaries");{auto a=orion::timelineZoomAt(160,64,80,.5);check(a.first==48&&a.span==64,"Timeline zoom preserves anchor");check(orion::timelineZoomAt(160,64,1,.5).first==0&&orion::timelineZoomAt(160,64,159,.5).first==96,"Timeline zoom clamps boundaries");check(orion::timelineRulerInterval(16,800)==2&&orion::timelineRulerInterval(512,800)==64,"Adaptive ruler spacing");}using RI=orion::RecallItem;check(orion::recallItem(false,false,false)==RI::Empty&&orion::recallItem(true,false,true)==RI::Ready&&orion::recallItem(true,true,true)==RI::Deferred&&orion::recallItem(true,false,false)==RI::Unavailable,"Recall inventory classification preserves deferred precedence");using SR=orion::StartupRecovery;check(orion::startupRecovery(false,true,true)==SR::OtherInstance&&orion::startupRecovery(true,false,false)==SR::Fresh&&orion::startupRecovery(true,true,true)==SR::Interrupted&&orion::startupRecovery(true,true,false)==SR::Invalid,"Interrupted-session marker classification and other-instance protection");{orion::CompositionDraft p{"{\"schema\":\"orion-studio\"}","2026-12-13","draft:a",""};std::ostringstream out;orion::writeDraft(out,p);std::istringstream in(out.str());auto q=orion::readDraft(in);check(q.composition==p.composition&&q.projectKey==p.projectKey,"Separate composition draft roundtrip");check(orion::recoverySlotOwned("draft:a","draft:a")&&!orion::recoverySlotOwned("draft:b","draft:a")&&!orion::recoverySlotOwned("","draft:a"),"Other projects and legacy slots protected");}for(int bits=0;bits<8;++bits)check(orion::recallBaselineAllowed(bits&1,bits&2,bits&4)==(bits==3),"Recall baseline requires saved project and editor acknowledgement without plugin relink");check(orion::recallVersionDiffers("1","2")&&!orion::recallVersionDiffers("1","1")&&!orion::recallVersionDiffers("","2"),"Known plugin version mismatch");check(!orion::recallTimedOut(15000,0)&&orion::recallTimedOut(15001,0),"Recall handshake timeout");{using S=orion::SessionChange::State;orion::SessionChange c;check(c.state(false,false)==S::Unsaved,"No baseline");c.confirm(1,2);check(c.state(false,false)==S::Unverified&&c.state(true,false)==S::Saving,"Confirmed save not current-state guarantee");c.composition(false);c.native(1);c.verify(2);check(c.state(false,false)==S::MatchAtCheck,"Matching combined check");c.native(3);check(c.state(false,false)==S::Modified,"Native structural change");c.native(1);check(c.state(false,false)==S::Unverified,"Reverted structural change requires recheck");c.verify(4);check(c.state(false,false)==S::Modified,"Plugin state change");c.failed=true;check(c.state(false,false)==S::Failed,"Failed save distinct");c.clear();check(c.state(false,false)==S::Unsaved,"New project clears baseline");}for(int bits=0;bits<8;++bits){bool force=bits&1,known=bits&2,available=bits&4;auto expected=force||!known?orion::SaveTarget::ChooseFolder:available?orion::SaveTarget::ReuseFolder:orion::SaveTarget::UnavailableFolder;check(orion::folderSaveTarget(force,known,available)==expected,"Confirmed folder save target selection");}check(orion::recordingRequestCurrent(1,2,3,1,2,3)&&!orion::recordingRequestCurrent(1,2,3,2,2,3)&&!orion::recordingRequestCurrent(1,2,3,1,4,3)&&!orion::recordingRequestCurrent(1,2,3,1,2,4),"Recording request invalidates on project, route or device generation change");{std::array<int,16> routes{};std::array<bool,16> committed{};routes[0]=1;routes[1]=2;committed[1]=true;auto a=orion::hardwarePreflight(routes,committed,2,false,false,true,false);check(a.liveExternal==1&&a.missingOutput()&&a.missingInput()&&a.printOmitsExternal()&&!a.printOmitsExternal(true),"External MIDI missing route and internal print omission");auto b=orion::hardwarePreflight(routes,committed,2,false,true,false,false);check(!b.missingOutput()&&!b.missingInput()&&b.printOmitsExternal(),"Connected hardware is still not captured by internal print");committed[0]=true;auto c=orion::hardwarePreflight(routes,committed,2,true,false,false,false);check(!c.printOmitsExternal()&&c.missingOutput(),"Committed external tracks excluded, clock still needs output");}{auto root=std::filesystem::temp_directory_path()/("orion-take-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(root);struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{root};auto first=orion::nextTakePath(root,101);check(first.filename()=="Input_2_Take_001.wav"&&orion::reserveNewTake(first)&&!orion::reserveNewTake(first),"Exclusive recording reservation");auto later=root/"input_2_take_009.WAV";check(orion::reserveNewTake(later)&&orion::nextTakePath(root,101).filename()=="Input_2_Take_010.wav"&&orion::nextTakePath(root,2).filename()=="Master_Take_001.wav","Independent take numbering, case-insensitive collision scan");}{orion::InputMeter m;float x[]={.5f,-.5f},y[]={1.f,0.f};m.add(x,2);m.add(y,2);auto v=m.drain();check(v.measured&&v.signal()&&v.clipped&&v.peak==1.f&&v.held==1.f&&std::abs(v.rms-std::sqrt(.375f))<1e-6f,"Raw input meter RMS, peak and clip hold");auto empty=m.drain();check(!empty.measured&&empty.clipped&&empty.held==1.f,"Meter hold across display intervals");m.add(x,2);check(m.drain().peak==.5f,"Fresh meter block");m.reset();check(!m.drain().clipped,"Explicit meter reset");float quiet[]={0.f,0.f};m.add(quiet,2);check(!m.drain().signal(),"Silence detection");}{std::array<int,2> a{{1,-1}},b{{0,1}};auto one=orion::resolveRecordInput(101,a,1),two=orion::resolveRecordInput(101,b,2),pair=orion::resolveRecordInput(1,b,2);check(one.channels==1&&one.packed==0&&two.channels==1&&two.packed==1&&pair.channels==2&&pair.packed==0&&orion::resolveRecordInput(1,a,1).channels==0&&orion::resolveRecordInput(100,a,1).channels==0&&orion::resolveRecordInput(2,a,0).tap==1&&orion::resolveRecordInput(3,a,0).tap==2,"Physical input selection and native mono/stereo mapping");float good[]={.1f,-.2f},bad[]={2.f,0.f};check(orion::validRecordSamples(good,nullptr,2,1)&&orion::validRecordSamples(good,bad,2,1)&&!orion::validRecordSamples(good,bad,2,2)&&!orion::validRecordSamples(good,nullptr,2,2),"Mono validates only selected input; stereo validates both");}check(chainSlotIds[0]==1&&chainSlotIds[3]==12&&chainSlotIds[4]==6&&chainSlotIds[9]==3&&chainSlotInstrument(3)&&!chainSlotInstrument(4),"Visible chain maps distinct instrument and effect slots");check(transitionChoice(1,true)==TransitionChoice::Save&&transitionChoice(2,true)==TransitionChoice::Discard&&transitionChoice(0,true)==TransitionChoice::Cancel&&!mayContinueAfterSave(false,false,true)&&!mayContinueAfterSave(true,true,true)&&!mayContinueAfterSave(true,false,false)&&mayContinueAfterSave(true,false,true),"Close/update transition gates");auto hash=std::string(64,'a');auto file=releaseInstallerName("1.0.0-rc.3");check(parseReleaseChecksum(hash+"  "+file+"\r\n",file)==hash&&validUpdateLength(100,100)&&!validUpdateLength(99,100),"Update checksum and length validation");{bool wrongChecksum=false;try{parseReleaseChecksum(hash+"  other.exe",file);}catch(...){wrongChecksum=true;}check(wrongChecksum,"Update checksum rejects wrong file");}auto a=parseReleaseVersion("1.0.0-rc.2"),b=parseReleaseVersion("1.0.0-rc.10"),c=parseReleaseVersion("1.0.0"),d=parseReleaseVersion("1.1.0-rc.1");check(a&&b&&c&&d&&*a<*b&&*b<*c&&*c<*d&&!parseReleaseVersion("1.0.0-rc.0")&&!parseReleaseVersion("01.0.0")&&!parseReleaseVersion("1.0.0-rc.2/evil"),"Release version ordering and validation");testPerformanceProfile();testCd();testVinyl();testArchiveInspection();testArchiveRestoration();testAdvancedRestoration();testSpectralRestoration();testExternalEditions();testArchiveAlbum();testArchiveAssembly();testArchiveCompletion();testDeviceWatch();testPluginCrashJournal();auto e=std::make_unique<Engine>();std::array<float,256> l{},r{};for(int mode=0;mode<engineCount;mode++){Session s;s.bars=1;s.bpm=120;Sound t;t.mode=mode;s.tracks.push_back(t);s.notes.push_back({0,0,4,60,100,25});e->load(s,48000);e->start();double energy=0;for(int block=0;block<120;block++){e->process(l.data(),r.data(),256);for(int j=0;j<256;j++){check(std::isfinite(l[j])&&std::isfinite(r[j]),"Nonfinite sample");energy+=l[j]*l[j]+r[j]*r[j];}}check(energy>1e-8,"Silent mode");e->stop();e->process(l.data(),r.data(),256);check(std::all_of(l.begin(),l.end(),[](float v){return v==0;}),"Stop not silent");std::cout<<"mode "<<mode<<" energy "<<energy<<"\n";}
 std::istringstream input("ORION_RENDER 1 120 2 .7 1 1\n0 .55 0 3200 .015 .12 .18 1 1 .2 .35 .2 .4 .3 4 0 1 0 1 0\n0 16 4 69 100 25\n");auto s=readSession(input);e->load(s,48000);e->start();for(int k=0;k<700;k++){e->process(l.data(),r.data(),256);if(k<375)check(std::all_of(l.begin(),l.end(),[](float x){return x==0;}),"Early trigger");}bool rejected=false;try{std::istringstream bad("ORION_RENDER 1 0 1 1 1 0");readSession(bad);}catch(...){rejected=true;}check(rejected,"Bad input accepted");
 // Verify fractional tuning by counting positive crossings after the attack.
 Session tone;tone.bars=1;tone.bpm=120;Sound pure;pure.mode=Sine;pure.cutoff=16000;tone.tracks.push_back(pure);tone.notes.push_back({0,0,16,69,100,25});e->load(tone,48000);e->start();int crossings=0;float prev=0;for(int k=0;k<375;k++){e->process(l.data(),r.data(),256);for(int j=0;j<256;j++){int i=k*256+j;if(i>=24000&&i<72000&&prev<=0&&l[j]>0)crossings++;prev=l[j];}}check(std::abs(crossings-440*std::pow(2.,25./1200))<2,"Microtonal pitch inaccurate");std::cout<<"Microtonal 440 Hz +25 cents: "<<crossings<<" crossings per second\n";
 Session midi;midi.bars=2;midi.bpm=120;midi.tracks.resize(2);midi.notes={{0,0,8,60,90,0},{0,4,4,60,95,0},{1,0,1,72,100,0},{0,16,2,64,80,75}};
 MidiTimeline timeline;timeline.load(midi,0,48000);std::vector<std::pair<uint64_t,MidiEvent>> seen;uint64_t cursor=0;
 for(int k=0;k<750;k++){timeline.block(256,[&](const MidiEvent& x,int offset){seen.push_back({cursor+offset,x});});cursor+=256;}
 check(seen.size()==6,"MIDI event count");check(seen[0].first==0&&seen[0].second.status==0x90,"MIDI note-on");
 check(seen[1].first==24000&&seen[1].second.status==0x80&&seen[2].first==24000&&seen[2].second.status==0x90,"MIDI retrigger order");
 check(seen[4].first==96000&&seen[4].second.data1==65,"MIDI pitch rounding");check(timeline.done(),"MIDI completion");timeline.reset();int count=0;timeline.block(256,[&](const MidiEvent&,int){count++;});check(count==1,"MIDI reset");std::cout<<"MIDI timeline tests passed\n";
 {Session m;m.bars=1;m.bpm=137;m.tracks.resize(1);m.notes={{0,0,8,60,80,0},{0,0,2,60,95,0},{0,1,7,60,110,0},{0,15,128,64,100,0}};
 MidiTimeline t;t.load(m,0,44100);check(t.size()==6,"Simultaneous duplicate pitch collapses and overlapping pitch retriggers");
 bool sinkFailed=false;try{t.block(1,[](const MidiEvent&,int){throw std::runtime_error("MIDI sink failure");});}catch(...){sinkFailed=true;}
 check(sinkFailed,"MIDI sink failure reaches caller");int retried=0;t.block(1,[&](const MidiEvent& e,int pos){check(pos==0&&e.status==0x90&&e.data2==95,"First event can be retried after sink failure");++retried;});check(retried==1,"Failed first emission was not consumed");
 auto oldSize=t.size();auto invalid=m;invalid.notes.front().velocity=0;bool rejected=false;try{t.load(invalid,0,44100);}catch(...){rejected=true;}check(rejected&&t.size()==oldSize,"Invalid MIDI reload preserves prior schedule");
 auto collect=[&](const std::vector<int>& blocks){MidiTimeline u;u.load(m,0,44100);std::vector<MidiEvent> result;uint64_t cursor=0;size_t k=0;while(!u.done()&&cursor<1000000){int n=blocks[k++%blocks.size()];u.block(n,[&](const MidiEvent& e,int at){check(at>=0&&at<n&&cursor+uint64_t(at)==e.frame,"MIDI offset inside half-open block");result.push_back(e);});cursor+=uint64_t(n);}check(u.done(),"MIDI timeline completes");return result;};
 auto fixed=collect({256}),irregular=collect({1,7,511,64,3});check(fixed.size()==irregular.size(),"MIDI block-independent event count");
 std::array<int,128> held{};for(size_t i=0;i<fixed.size();i++){auto a=fixed[i],b=irregular[i];check(a.frame==b.frame&&a.status==b.status&&a.data1==b.data1&&a.data2==b.data2,"MIDI event parity across block schedules");if(a.status==0x90){check(held[a.data1]==0,"No doubled note-on");held[a.data1]=1;}else{check(held[a.data1]==1,"No orphan note-off");held[a.data1]=0;}}
 check(std::all_of(held.begin(),held.end(),[](int h){return h==0;}),"No held scheduled notes at arrangement end");
 std::array<int,16> channels{};channels[0]=16;std::array<Performer,16> performers{};auto external=hardwareEvents(m,44100,channels,performers,1977,true);size_t noteCount=0;for(auto& x:external)if((x.status&0xf0)==0x80||(x.status&0xf0)==0x90){check((x.status&15)==15&&x.frame==fixed[noteCount].frame&&x.data1==fixed[noteCount].data1,"External channel and local event timing match");++noteCount;}check(noteCount==fixed.size()&&external.back().status==0xfc,"Hardware schedule preserves final note-off before stop");
 for(int cc:{64,66,67,120,121,123})check(liveMidiController(cc),"Pedal and channel-mode releases forwarded");for(int cc:{0,1,7,10,122,127})check(!liveMidiController(cc),"Unmapped CC excluded from instrument queue");
 check(midiInputLossStops(true,false,false,false)&&midiInputLossStops(false,true,true,false)&&!midiInputLossStops(false,true,false,false)&&!midiInputLossStops(true,true,true,true),"MIDI input loss only stops dependent transport");}

 Session stemTest;stemTest.bars=1;stemTest.bpm=120;stemTest.tracks.resize(2);stemTest.tracks[0].mode=Sine;stemTest.tracks[1].mode=Sine;stemTest.notes={{0,0,4,60,90,0},{1,4,4,72,90,0}};
 e->load(stemTest,48000);e->start();std::array<float,256> l0{},r0{},l1{},r1{},ml{},mr{},sl{},sr{};float* ls[]={l0.data(),l1.data()},*rs[]={r0.data(),r1.data()};
 e->processStems(ls,rs,256);check(std::any_of(l0.begin(),l0.end(),[](float x){return x!=0;}),"Silent first stem");check(std::all_of(l1.begin(),l1.end(),[](float x){return x==0;}),"Track leakage");
 ChannelMix mix;mix.gain=1;mix.pan=-1;mix.send=.5f;mix.reset();l0.fill(.5f);r0.fill(.5f);
 for(int k=0;k<8;k++){ml.fill(0);mr.fill(0);sl.fill(0);sr.fill(0);mix.add(l0.data(),r0.data(),ml.data(),mr.data(),sl.data(),sr.data(),256,false);}
 check(ml.back()>.6f&&std::abs(mr.back())<.001f&&std::abs(sl.back()-.5f*ml.back())<.001f,"Fader/pan/send");
 mix.mute=true;for(int k=0;k<12;k++){ml.fill(0);mr.fill(0);mix.add(l0.data(),r0.data(),ml.data(),mr.data(),sl.data(),sr.data(),256,false);}check(std::abs(ml.back())<.001f,"Mute");
 mix.mute=false;mix.solo=false;mix.reset();ml.fill(0);mr.fill(0);mix.add(l0.data(),r0.data(),ml.data(),mr.data(),sl.data(),sr.data(),256,true);check(ml.back()==0,"Solo exclusion");
 mix.solo=true;mix.add(l0.data(),r0.data(),ml.data(),mr.data(),sl.data(),sr.data(),256,true);check(ml.back()>0,"Solo inclusion");
 auto delay=std::make_unique<SendDelay>();delay->reset(48000);std::vector<float> dl(12001),dr(12001),inl(12001),inr(12001);inl[0]=1;delay->mix(dl.data(),dr.data(),inl.data(),inr.data(),12001,.35f);check(dl[11999]==0&&std::abs(dl[12000]-.35f)<.00001f,"Delay timing");
 std::cout<<"Native stem isolation, fader, mute, solo, send and delay tests passed\n";
 Rack rack;rack.session=stemTest;rack.master=.63f;rack.channels={{"track-A","Lead \"one\"",.8f,-.2f,.3f,false,true},{"track-B","Bass\nline",1.25f,.6f,0,true,false}};rack.plugins={{0,0,"<PLUGIN name=\"Synth\"/>","opaque-state"},{0,1,"<PLUGIN name=\"EQ\"/>",""},{-1,2,"<PLUGIN name=\"Master\"/>","state"}};
 auto recovered=readRack(writeRack(rack));check(recovered.master==rack.master&&recovered.channels[0].name==rack.channels[0].name&&recovered.channels[1].name==rack.channels[1].name&&recovered.channels[1].gain==1.25f&&recovered.channels[0].solo&&recovered.channels[1].mute&&recovered.plugins[0].description==rack.plugins[0].description&&recovered.plugins[0].state=="opaque-state"&&recovered.session.notes.size()==2,"Rack roundtrip");
 check(sessionText(recovered.session)==sessionText(rack.session),"Session serialization");
 auto rejectRack=[&](Rack invalid){bool failed=false;try{writeRack(invalid);}catch(...){failed=true;}check(failed,"Invalid rack accepted");};
 auto badRack=rack;badRack.plugins.push_back(badRack.plugins[0]);rejectRack(badRack);badRack=rack;badRack.channels[1].id="track-A";rejectRack(badRack);badRack=rack;badRack.channels[0].gain=2;rejectRack(badRack);badRack=rack;badRack.plugins[0].track=-1;rejectRack(badRack);
 bool malformed=false;try{readRack(writeRack(rack)+"unexpected");}catch(...){malformed=true;}check(malformed,"Trailing data accepted");
 std::cout<<"Native rack persistence and validation tests passed\n";
 Automation lanes;lanes[0]={{4,0},{8,1}};lanes[1]={{0,-1},{16,1}};lanes[2]={{0,.2f},{16,.8f}};validateAutomation(lanes,32);
 check(automationAt(lanes[0],0,.55f)==.55f&&automationAt(lanes[0],4,.55f)==0&&std::abs(automationAt(lanes[0],6,.55f)-.5f)<.00001f&&automationAt(lanes[0],20,.55f)==1,"Automation interpolation");
 check(std::abs(automationAt(lanes[1],8,0))<.00001f&&std::abs(automationAt(lanes[2],8,0)-.5f)<.00001f,"Pan/send interpolation");
 rack.channels[0].automation=lanes;auto ar=readRack(writeRack(rack));check(ar.channels[0].automation[0].size()==2&&ar.channels[0].automation[1][1].value==1,"Automation persistence");
 std::ostringstream legacy;legacy<<"ORION_RACK 1\n"<<std::quoted(sessionText(rack.session))<<"\n.7 2 0\n\"a\" \"A\" .5 0 0 0 0\n\"b\" \"B\" .5 0 0 0 0\n";auto oldRack=readRack(legacy.str());check(oldRack.channels[0].automation[0].empty(),"Legacy rack migration");
 auto invalidAuto=rack;invalidAuto.channels[0].automation[0].push_back({8,.4f});rejectRack(invalidAuto);invalidAuto=rack;invalidAuto.channels[0].automation[1][0].value=-1.1f;rejectRack(invalidAuto);
 mix=ChannelMix{};mix.gain=1;mix.reset();Automation fade;fade[0]={{0,0},{16,1}};fade[1]={{0,-1},{16,1}};fade[2]={{0,0},{16,1}};
 std::array<float,256> al{},aright{},asl{},asr{};l0.fill(.5f);r0.fill(.5f);for(int k=0;k<64;k++){al.fill(0);aright.fill(0);asl.fill(0);asr.fill(0);mix.add(l0.data(),r0.data(),al.data(),aright.data(),asl.data(),asr.data(),256,false,&fade,k*.25,1./1024);}
 check(aright.back()>.6f&&al.back()<.08f&&asr.back()>.6f,"Continuous mixer automation");
 std::cout<<"Automation interpolation, continuous mixer, v1 compatibility and v2 rack tests passed\n";
 rack.session.bars=2; // The following plugin curve spans two bars.
 rack.plugins[0].automation={{17,"Filter cutoff","cutoff-id",{{0,.2f},{16,.8f},{32,.4f}}},{21,"Resonance","",{{4,.3f}}}};
 auto pr=readRack(writeRack(rack));check(pr.plugins[0].automation.size()==2&&pr.plugins[0].automation[0].index==17&&pr.plugins[0].automation[0].name=="Filter cutoff"&&pr.plugins[0].automation[0].id=="cutoff-id","Parameter identity roundtrip");
 check(std::abs(automationAt(pr.plugins[0].automation[0].points,8,.1f)-.5f)<.00001f,"Plugin curve interpolation");
 auto invalidParam=rack;invalidParam.plugins[0].automation.push_back(invalidParam.plugins[0].automation[0]);rejectRack(invalidParam);invalidParam=rack;invalidParam.plugins[0].automation[0].points[0].value=1.1f;rejectRack(invalidParam);invalidParam=rack;invalidParam.plugins[0].automation[0].points[2].step=33;rejectRack(invalidParam);
 std::ostringstream v2;v2<<"ORION_RACK 2\n"<<std::quoted(sessionText(rack.session))<<"\n.7 2 1\n\"a\" \"A\" .5 0 0 0 0\n\"b\" \"B\" .5 0 0 0 0\n0\n0\n0\n0\n0\n0\n0 0 \"description\" \"state\"\n";
 auto migratedV2=readRack(v2.str());check(migratedV2.plugins.size()==1&&migratedV2.plugins[0].automation.empty(),"Rack v2 migration");
 std::cout<<"Plugin parameter automation identity, curves, validation and rack v3 roundtrip passed\n";
 auto audio=std::make_shared<AudioData>();audio->rate=8000;audio->left.resize(8000);audio->right.resize(8000);for(size_t i=0;i<8000;i++){audio->left[i]=float(i)/8000;audio->right[i]=-.5f;}
 AudioClip clip{{0,4,"C:/takes/voice.wav",.25,.5,.1,.1,.8f},audio};validateClip(clip.spec,2,32,120);clip.validateSource();
 std::vector<float> cl(12001),cr(12001);clip.mix(cl.data(),cr.data(),int(cl.size()),7000,16000,120);
 // starts at sample 8000, source position 2000, fades over 1600 output samples.
 check(cl[999]==0&&cl[1000]==0&&std::abs(cl[1800]-.12f)<.0001f,"Clip start/fade/resampling");
 check(std::abs(cl[5000]-.4f)<.0001f&&std::abs(cr[5000]+.4f)<.0001f,"Clip source offset and stereo");
 check(std::abs(cr[8200]+.2f)<.0001f&&cl[9000]==0&&cr[9000]==0,"Clip fade out and end");
 std::array<float,256> blockL{},blockR{};clip.mix(blockL.data(),blockR.data(),256,12000,16000,120);check(std::abs(blockL[0]-cl[5000])<.0001f,"Clip block continuity");
 rack.clips={clip.spec};auto clipRack=readRack(writeRack(rack));check(clipRack.clips.size()==1&&clipRack.clips[0].path==clip.spec.path&&clipRack.clips[0].offset==.25&&clipRack.clips[0].fadeIn==.1,"Clip rack persistence");
 auto badClip=rack;badClip.clips[0].fadeOut=.5;rejectRack(badClip);badClip=rack;badClip.clips[0].step=32;rejectRack(badClip);badClip=rack;badClip.clips[0].track=2;rejectRack(badClip);
 bool invalidSource=false;try{auto c=clip;c.spec.offset=.75;c.validateSource();}catch(...){invalidSource=true;}check(invalidSource,"Source bounds");for(double offset:{-1.,std::numeric_limits<double>::quiet_NaN()}){bool rejectedOffset=false;try{auto c=clip;c.spec.offset=offset;c.validateSource();}catch(...){rejectedOffset=true;}check(rejectedOffset,"Invalid source offset rejected");}for(double length:{0.,-1.,std::numeric_limits<double>::infinity()}){bool rejectedLength=false;try{auto c=clip;c.spec.length=length;c.validateSource();}catch(...){rejectedLength=true;}check(rejectedLength,"Invalid source length rejected");}
 std::cout<<"Audio clip positioning, source trim, resampling, fades, stereo and rack tests passed\n";
 std::array<int,16> synthLatency{},fxLatency{};synthLatency[1]=7;fxLatency[1]=11;fxLatency[2]=4;
 auto plan=planLatency(3,synthLatency,fxLatency,5);check(plan.maximum==18&&plan.total()==23&&plan.channelDelay[0]==18&&plan.channelDelay[1]==0&&plan.channelDelay[2]==14&&plan.clipDelay[1]==7,"Latency plan");
 std::array<StereoDelay,3> alignment,fxSimulation;StereoDelay synthSimulation,clipAlignment,masterSimulation;
 for(int i=0;i<3;i++){alignment[i].prepare(plan.channelDelay[i]);fxSimulation[i].prepare(fxLatency[i]);}
 synthSimulation.prepare(7);clipAlignment.prepare(7);masterSimulation.prepare(5);
 std::array<float,64> finalL{},finalR{};
 for(int base=0;base<64;base+=8){std::array<std::array<float,8>,3> tl{},tr{};std::array<float,8> clipL{},clipR{},outL{},outR{};
  if(base==0){for(int i=0;i<3;i++){tl[i][0]=1;tr[i][0]=.5f;}clipL[0]=.25f;clipR[0]=.125f;}
  synthSimulation.process(tl[1].data(),tr[1].data(),8);clipAlignment.process(clipL.data(),clipR.data(),8);
  for(int j=0;j<8;j++){tl[1][j]+=clipL[j];tr[1][j]+=clipR[j];}
  for(int i=0;i<3;i++){fxSimulation[i].process(tl[i].data(),tr[i].data(),8);alignment[i].process(tl[i].data(),tr[i].data(),8);for(int j=0;j<8;j++){outL[j]+=tl[i][j];outR[j]+=tr[i][j];}}
  masterSimulation.process(outL.data(),outR.data(),8);for(int j=0;j<8;j++){finalL[base+j]=outL[j];finalR[base+j]=outR[j];}}
 for(int i=0;i<64;i++){check(std::abs(finalL[i]-(i==23?3.25f:0.f))<.00001f,"Aligned impulse left");check(std::abs(finalR[i]-(i==23?1.625f:0.f))<.00001f,"Aligned impulse right");}
 StereoDelay testDelay;testDelay.prepare(5);float xl[3]={1,0,0},xr[3]={1,0,0};testDelay.process(xl,xr,3);testDelay.clear();std::fill(xl,xl+3,0);std::fill(xr,xr+3,0);testDelay.process(xl,xr,3);check(xl[2]==0&&xr[2]==0,"Delay reset");
 bool invalidLatency=false;try{synthLatency[0]=maxCompensation;fxLatency[0]=1;planLatency(3,synthLatency,fxLatency,0);}catch(...){invalidLatency=true;}check(invalidLatency,"Latency bounds");
 std::cout<<"Plugin latency graph, cross-block stereo alignment, clip alignment and reset tests passed\n";
 ProjectPackage pkg;pkg.composition=R"({"schema":"orion-studio","version":5,"tracks":[]})";pkg.rack=rack;pkg.rack.clips[0].path=assetName(0);pkg.waves={std::string("RIFF\0\0\0\0WAVE",12)+std::string("\0\xff\x01",3)};
 std::ostringstream packageOut(std::ios::binary|std::ios::out);writePackage(packageOut,pkg);std::istringstream packageIn(packageOut.str(),std::ios::binary|std::ios::in);auto restoredPackage=readPackage(packageIn);{std::istringstream exact(packageOut.str());verifyPackageReadback(exact,pkg);auto different=pkg;different.composition+=" ";bool mismatch=false;try{std::istringstream other(packageOut.str());verifyPackageReadback(other,different);}catch(...){mismatch=true;}check(mismatch,"Valid but wrong saved package readback rejected");}
 check(restoredPackage.composition==pkg.composition&&restoredPackage.waves==pkg.waves&&restoredPackage.rack.clips[0].path=="audio-1.wav"&&restoredPackage.rack.plugins[0].automation[0].index==17,"Complete project package roundtrip");
 verifyCompositionSnapshot(restoredPackage.rack,restoredPackage.rack.session,{"track-A","track-B"});
 auto rejectPackage=[&](ProjectPackage bad){bool rejected=false;try{std::ostringstream o;writePackage(o,bad);}catch(...){rejected=true;}check(rejected,"Invalid project package accepted");};
 auto badPackage=pkg;badPackage.rack.clips[0].path="../outside.wav";rejectPackage(badPackage);badPackage=pkg;badPackage.waves[0]="not a WAV";rejectPackage(badPackage);badPackage=pkg;badPackage.waves.push_back(pkg.waves[0]);rejectPackage(badPackage);
 bool truncated=false;try{auto bytes=packageOut.str();bytes.pop_back();std::istringstream input(bytes);readPackage(input);}catch(...){truncated=true;}check(truncated,"Truncated project accepted");
 bool mismatch=false;try{auto changed=restoredPackage.rack.session;changed.bpm+=1;verifyCompositionSnapshot(restoredPackage.rack,changed,{"track-A","track-B"});}catch(...){mismatch=true;}check(mismatch,"Mismatched arrangement accepted");
 bool badIds=false;try{verifyCompositionSnapshot(restoredPackage.rack,restoredPackage.rack.session,{"track-B","track-A"});}catch(...){badIds=true;}check(badIds,"Mismatched track identity accepted");
 std::cout<<"Unified package, binary WAV preservation, snapshot consistency and malformed archive tests passed\n";
 {
 std::istringstream wav(pkg.waves[0]);std::ostringstream copy;auto fp=fingerprintWave(wav,&copy);check(fp.bytes==pkg.waves[0].size()&&copy.str()==pkg.waves[0]&&validAssetName(fp.name()),"Streamed asset fingerprint and exact copy");
 std::istringstream modified(pkg.waves[0]+"x");check(fingerprintWave(modified).name()!=fp.name(),"Changed asset detection");check(!validAssetName("../"+fp.name())&&!validAssetName("audio-0000000000000000-999999999999999999.wav"),"Managed path validation");
 {AssetFingerprint original;original.bytes=4096;ArchiveOriginal a{"Album side A","side-a.wav","2026-12-13",original.name(),44100,2,16,100};auto restored=readArchiveOriginal(writeArchiveOriginal(a));check(restored.asset==a.asset&&restored.frames==100&&restored.rate==44100,"Archive original metadata roundtrip");a.asset="../original.wav";bool refused=false;try{writeArchiveOriginal(a);}catch(...){refused=true;}check(refused,"Archive rejects unsafe original reference");}
 FolderManifest manifest{pkg.composition,pkg.rack};manifest.rack.clips[0].path=fp.name();std::ostringstream out;writeFolderManifest(out,manifest);std::istringstream in(out.str());auto restored=readFolderManifest(in);check(restored.composition==manifest.composition&&restored.rack.clips[0].path==fp.name(),"Directory manifest roundtrip");
 {auto root=std::filesystem::temp_directory_path()/("orion-recovery-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));auto primary=root/"original",alternate=root/"backup";std::filesystem::create_directories(primary);std::filesystem::create_directories(alternate);struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};
 auto missing=inspectFolderAssets(manifest,primary);check(missing.failures.size()==1&&missing.resolved.empty(),"Missing asset inspection");
 {std::ofstream w(alternate/std::filesystem::u8path(fp.name()),std::ios::binary);w.write(pkg.waves[0].data(),std::streamsize(pkg.waves[0].size()));}
 auto found=inspectFolderAssets(manifest,primary,alternate);check(found.failures.empty()&&found.recovered==1,"Alternate folder exact match");auto recovered=restoreFolderReferences(manifest,found);check(std::filesystem::u8path(recovered.rack.clips[0].path).is_absolute()&&manifest.rack.clips[0].path==fp.name(),"Recovery leaves original manifest intact");
 {std::ofstream w(alternate/std::filesystem::u8path(fp.name()),std::ios::binary|std::ios::app);w.put('x');}auto corrupt=inspectFolderAssets(manifest,primary,alternate);check(corrupt.failures.size()==1,"Corrupt alternate refused");bool fail=false;try{restoreFolderReferences(manifest,corrupt);}catch(...){fail=true;}check(fail,"Incomplete recovery cannot open project");}
 bool rejected=false;manifest.rack.clips[0].path="../evil.wav";try{std::ostringstream bad;writeFolderManifest(bad,manifest);}catch(...){rejected=true;}check(rejected,"Directory traversal rejection");
 std::cout<<"Directory session snapshots, streamed fingerprints and asset path validation passed\n";
 {
 auto paired=pkg;paired.rack.clips[0].take=true;paired.rack.clips[0].dryPath=assetName(1);paired.rack.clips[0].provenance="Performance print";paired.waves.push_back(pkg.waves[0]+"dry");std::ostringstream o;writePackage(o,paired);std::istringstream in(o.str());auto restored=readPackage(in);check(restored.rack.clips[0].dryPath==assetName(1)&&restored.rack.clips[0].provenance=="Performance print"&&restored.waves.size()==2,"Dry asset portable package roundtrip");
 auto bad=paired;bad.waves.pop_back();rejectPackage(bad);bad=paired;bad.rack.clips[0].take=false;rejectPackage(bad);
 auto identical=paired;identical.rack.clips[0].dryPath=assetName(0);identical.waves.pop_back();validatePackage(identical);check(identical.waves.size()==1,"Identical dry and wet content can share a managed asset");
 size_t count=0;forEachAsset(restored.rack,[&](std::string& ref){++count;ref="new-"+ref;});check(count==2&&restored.rack.clips[0].dryPath=="new-audio-2.wav","Remap wet and dry asset references");
 std::cout<<"Dry/wet recording provenance, portable assets and reference remapping passed\n";
 {
 MixState a;a.channels.resize(pkg.rack.channels.size());a.groups=pkg.rack.groups;auto b=a;b.channels[0].gain=.2f;b.channels[0].group=2;auto c=b;c.master=.3f;
 MixHistory history;history.record(a);history.record(b);MixState next;check(history.undo(c,next)&&sameMix(next,b)&&history.undo(b,next)&&sameMix(next,a),"Mix undo");check(history.redo(a,next)&&sameMix(next,b),"Mix redo");history.record(b);check(history.future.empty(),"New edit clears redo");
 auto saved=pkg.rack;saved.mixes.push_back({"A",a});saved.mixes.push_back({"B",b});auto round=readRack(writeRack(saved));check(round.mixes.size()==2&&sameMix(round.mixes[1].state,b)&&oldRack.mixes.empty(),"Named mix persistence and migration");check(studioTemplate(saved).mixes.empty(),"Template strips named mixes");
 auto invalid=saved;invalid.mixes[1].name="A";rejectRack(invalid);invalid=saved;invalid.mixes[0].state.channels[0].gain=2;rejectRack(invalid);
 std::cout<<"Mixer undo/redo, named snapshot recall, migration and validation passed\n";
 {
 PluginAB comparison;check(!comparison.has(0)&&!comparison.has(1),"Empty comparison banks");comparison.store(0,"opaque-A");comparison.store(1,"opaque-B");check(comparison.recall(0)=="opaque-A"&&comparison.recall(1)=="opaque-B","Independent plugin banks");comparison.clear(0);bool absent=false;try{comparison.recall(0);}catch(...){absent=true;}check(absent&&comparison.has(1),"Missing bank rejected");
 auto saved=pkg.rack;saved.plugins[0].comparison=comparison;auto round=readRack(writeRack(saved));check(round.plugins[0].comparison.recall(1)=="opaque-B"&&!round.plugins[0].comparison.has(0),"Plugin bank persistence");check(!studioTemplate(saved).plugins[0].comparison.has(1),"Template strips comparison banks");check(oldRack.plugins.empty(),"Legacy rack remains readable");
 auto invalid=saved;invalid.plugins[0].comparison.states[1].resize(pluginStateLimit+1);rejectRack(invalid);
 std::cout<<"Plugin comparison bank persistence, limits and independent state handling passed\n";
 check(deferPlugin(true,true)&&deferPlugin(true,false)&&deferPlugin(false,false)&&!deferPlugin(false,true),"Safe opening / missing plugin decision");
 {auto p=pkg.rack.plugins[0];auto saved=pkg.rack;auto deferred=p;deferred.comparison.store(0,"opaque state");saved.plugins[0]=deferred;auto restored=readRack(writeRack(saved));check(restored.plugins[0].description==p.description&&restored.plugins[0].state==p.state&&restored.plugins[0].comparison.recall(0)=="opaque state","Deferred plugin opaque state survives save");}
 std::cout<<"Safe plugin opening decision and preserved rack state passed\n";
 {
 PluginLibrary lib;auto path=(std::filesystem::current_path()/"test.vst3").u8string();lib.begin(path,"2026-12-11 20:00");lib.ensure(path).name="Test instrument";lib.ensure(path).type=1;lib.ensure(path).favourite=true;
 std::ostringstream o;writeLibrary(o,lib);std::istringstream in(o.str());auto restored=readLibrary(in);check(restored.recover()&&restored.blocked(path)&&restored.find(path)->favourite,"Interrupted plugin quarantined and favourite retained");
 bool blocked=false;try{restored.begin(path,"later");}catch(...){blocked=true;}check(blocked,"Quarantine prevents retry");restored.retry(path);restored.begin(path,"later");restored.finish(path,PluginResult::Ready,"prepared");check(!restored.blocked(path)&&restored.find(path)->type==1,"Explicit retry and success");
 restored.finish(path,PluginResult::Failed,"bus layout");check(restored.blocked(path),"Failed plugin blocked");
 {PluginLibrary candidates;auto original=(std::filesystem::current_path()/"old"/"test.vst3").u8string();auto relocated=(std::filesystem::current_path()/"new"/"test.vst3").u8string();auto& e=candidates.ensure(relocated);e.name="Test";e.type=1;e.result=PluginResult::Ready;check(relocationCandidates(candidates,original,"Test",true)==std::vector<std::string>{relocated},"Known ready relocation candidate");check(relocationCandidates(candidates,original,"Test",false).empty(),"Wrong plugin type excluded");candidates.ensure(original).result=PluginResult::Quarantined;check(relocationCandidates(candidates,original,"Test",true).empty(),"No quarantine bypass");}
 std::cout<<"Plugin library persistence, crash-marker recovery and explicit retry passed\n";
 {
 auto source=rack;source.channels[0].outputs[0][1].target=1;source.channels[0].layers[0].gain=.8f;source.channels[0].calibration.trimDb=-4;source.plugins.push_back({0,3,"recording effect","rec-state"});
 auto instrument=captureChainPreset(source,PresetScope::Instrument,0);check(instrument.rack.plugins.size()==1&&instrument.rack.channels[0].outputs[0][1].target==-1,"Instrument preset strips external routes");
 auto recording=readChainPreset(writeChainPreset(captureChainPreset(source,PresetScope::Recording,0)));auto next=applyChainPreset(recording,rack,1);
 check(next.channels[1].calibration.trimDb==-4&&next.channels[1].id==rack.channels[1].id&&sessionText(next.session)==sessionText(rack.session)&&next.plugins.size()==rack.plugins.size()+1&&next.plugins.back().track==1&&next.plugins.back().slot==3,"Recording preset scope and destination identity");
 auto mixing=captureChainPreset(source,PresetScope::Mixing,0);auto mixed=applyChainPreset(mixing,source,1);check(mixed.channels[1].gain==source.channels[0].gain&&mixed.channels[1].mute==source.channels[1].mute&&mixed.channels[1].calibration.trimDb==source.channels[1].calibration.trimDb,"Mix preset preserves source chain and mute");
 auto master=captureChainPreset(source,PresetScope::Mastering,0);check(master.rack.plugins.size()==1&&master.rack.plugins[0].track==-1,"Master preset scope");
 bool rejected=false;recording.rack.plugins.push_back({0,1,"wrong",""});try{writeChainPreset(recording);}catch(...){rejected=true;}check(rejected,"Out-of-scope preset rejected");
 std::cout<<"Scoped chain preset capture, migration, routing and merge tests passed\n";
 StreamPrintProgress progress;check(streamCaptureFraction(progress)==0.,"Empty capture progress");progress.total=100;progress.written=25;check(streamCaptureFraction(progress)==.25,"Capture fraction");progress.written=110;check(streamCaptureFraction(progress)==1.,"Capture fraction bounded");
 {StudioContext c;using A=StudioAction;auto has=[](const std::vector<A>& v,A a){return std::find(v.begin(),v.end(),a)!=v.end();};check(has(studioActions(c),A::OpenSession)&&has(studioActions(c),A::Library)&&has(studioActions(c),A::Diagnostics),"Empty session context permits discovery and recovery");c.loaded=true;c.workspace=Workspace::Recording;c.slot=6;c.ready=true;auto live=studioActions(c);check(has(live,A::Soundcheck)&&has(live,A::RecordConsole)&&has(live,A::EffectAudition),"Live recording context");c.committed=true;auto committed=studioActions(c);check(has(committed,A::Takes)&&!has(committed,A::Soundcheck)&&!has(committed,A::RecordConsole),"Committed track context");c.workspace=Workspace::Takes;c.hasTakes=true;c.linked=true;check(has(studioActions(c),A::BatchReview),"Linked takes context");c.workspace=Workspace::Mixing;c.slot=2;c.deferred=true;c.ready=false;check(has(studioActions(c),A::Inventory)&&!has(studioActions(c),A::Sidechain),"Deferred slot context");for(int i=0;i<7;++i){c.workspace=Workspace(i);check(has(studioActions(c),A::Diagnostics),"Diagnostics accessible in every workspace");}c.busy=true;check(studioActions(c)==std::vector<A>{A::Diagnostics},"Busy context safe actions");}
 {SessionReadiness s;check(recordingBlockers(s).size()==1,"No arrangement readiness");s.loaded=true;s.device=true;s.channels=4;s.seconds=120;check(recordingBlockers(s).empty(),"Ready for arming");s.committed=4;s.deferred=1;s.busy=true;s.audition=true;check(recordingBlockers(s).size()==4,"Independent readiness blockers");s.seconds=601;check(recordingBlockers(s).size()==5,"Long arrangement blocker");}
 auto regular=workspaceLayout(900,true,false),expanded=workspaceLayout(900,true,true),native=workspaceLayout(650,false,false);
 check(regular.composerHeight==415&&regular.nativeHeight==485&&expanded.composerHeight==680&&native.nativeHeight==650&&workspaceNames.size()==7,"Workspace allocation and expansion");
 std::cout<<"Workspace layout allocation passed\n";
 {ClipSpec c;c.path="audio.wav";c.step=4;c.offset=1;c.length=3;c.fadeIn=.1;c.fadeOut=.2;
 auto pieces=editTimelineClip(c,TimelineEdit::Split,12,2,64,120);check(pieces.size()==2&&pieces[0].length==1&&pieces[1].offset==2&&pieces[1].step==12&&pieces[0].fadeOut==0&&pieces[1].fadeIn==0,"Grid split and original source offsets");
 auto moved=editTimelineClip(c,TimelineEdit::Move,8,2,64,120);check(moved[0].step==8&&moved[0].offset==c.offset,"Timeline move");
 auto trimmed=editTimelineClip(c,TimelineEdit::TrimStart,12,2,64,120);check(trimmed[0].length==2&&trimmed[0].offset==2,"Non-destructive trim");
 auto lanes=timelineLanes({c,pieces[1]},2,120,true);check(lanes.size()==3&&lanes[0].track==0&&lanes[1].track==0,"Overlapping clips get separate lanes");
 c.take=true;bool rejected=false;try{editTimelineClip(c,TimelineEdit::Move,8,2,64,120);}catch(...){rejected=true;}check(rejected,"Performance take protected");
 {ClipSpec a=c,b=c;a.take=b.take=true;a.batch=b.batch="batch-1";a.active=true;b.active=false;b.track=1;auto ordinary=c;ordinary.take=false;ordinary.batch.clear();auto filtered=timelineLanes({a,b,ordinary},2,120,true,{-1,"batch-1"});check(filtered.size()==2&&filtered[0].clips[0]==0&&filtered[1].clips[0]==1,"Batch filtering retains original indices");check(timelineLanes({a,b,ordinary},2,120,false,{-1,"batch-1"}).size()==1,"Archived filter applies to linked batch");check(timelineLanes({a,b,ordinary},2,120,true,{1,{}}).size()==1,"Channel filter");auto view=timelineFocus(c,120,16);check(view.span>=16&&view.first<=c.step&&view.first+view.span>=clipEndStep(c,120),"Selection zoom includes full clip");}
 std::cout<<"Timeline lane packing, grid edits and take protection passed\n";
 c.take=false;auto duplicate=editTimelineClip(c,TimelineEdit::Duplicate,24,2,64,120);check(duplicate.size()==2&&duplicate[1].step==24&&duplicate[1].path==c.path,"Duplicate shares source");auto faded=editTimelineClip(c,TimelineEdit::FadeIn,8,2,64,120);check(faded[0].fadeIn==.5,"Fade from cursor");check(editTimelineClip(c,TimelineEdit::Remove,4,2,64,120).empty(),"Remove reference only");check(snapTimelineStep(7,4,64)==8&&snapTimelineStep(-3,4,64)==0,"Adjustable grid");TimelineHistory<std::vector<ClipSpec>> history;history.record({c});auto restored=history.restore(duplicate,true);check(restored.size()==1&&history.restore(restored,false).size()==2,"Timeline history roundtrip");history.record(restored);check(history.future.empty(),"New edit clears redo");
 auto current=restored;auto staged=history;staged.record(current);bool failure=false;
 try{commitTimelineEdit(current,history,duplicate,staged,[](const auto&){},[]{throw std::runtime_error("Injected reset failure");});}catch(...){failure=true;}
 check(failure&&current.size()==1&&history.past.size()+1==staged.past.size()&&history.future.empty(),"Failed edit preserves both clips and history");
 commitTimelineEdit(current,history,duplicate,staged,[](const auto&){},[]{});check(current.size()==2&&history.past.size()==staged.past.size(),"Timeline state and history commit together");
 auto undoStage=history;auto undoCandidate=undoStage.restore(current,true);auto pastSize=history.past.size();failure=false;
 try{commitTimelineEdit(current,history,undoCandidate,undoStage,[](const auto&){throw std::runtime_error("Missing source");},[]{});}catch(...){failure=true;}
 check(failure&&current.size()==2&&history.past.size()==pastSize&&history.future.empty(),"Rejected undo preserves history and clip state");
 commitTimelineEdit(current,history,undoCandidate,undoStage,[](const auto&){},[]{});check(current.size()==1&&history.future.size()==1,"Successful undo commits staged history");
 check(timelineNudge(10,1,2147483647,64)==64&&snapTimelineStep(2147483646.,2147483646,2147483647)==2147483646,"Bounded large grid arithmetic");

 {ClipSpec a;a.path="trim.wav";a.step=8;a.offset=1;a.length=2;a.fadeIn=.25;a.fadeOut=.5;
 auto left=editTimelineClip(a,TimelineEdit::TrimStart,4,2,64,120,4).front();check(left.step==4&&left.offset==.5&&left.length==2.5&&left.fadeIn==.25&&left.fadeOut==.5,"Extend left from original audio");
 auto right=editTimelineClip(a,TimelineEdit::TrimEnd,32,2,64,120,4).front();check(right.length==3&&right.offset==1,"Extend right to exact source end");
 auto shortClip=editTimelineClip(a,TimelineEdit::TrimEnd,10,2,64,120,4).front();check(shortClip.length==.25&&shortClip.fadeIn==.25&&shortClip.fadeOut==0,"Short trim retains stationary fade first");
 auto clear=editTimelineClip(a,TimelineEdit::ClearFades,8,2,64,120).front();check(clear.fadeIn==0&&clear.fadeOut==0&&clear.length==a.length,"Clear fades");
 auto rejects=[&](TimelineEdit mode,int step,double duration){try{editTimelineClip(a,mode,step,2,64,120,duration);return false;}catch(...){return true;}};
 check(rejects(TimelineEdit::TrimEnd,33,4)&&rejects(TimelineEdit::TrimStart,4,-1)&&rejects(TimelineEdit::TrimEnd,8,4),"Reject source overflow, unknown duration and empty trim");
 auto later=a;later.path="later.wav";later.step=20;later.fadeIn=0;later.fadeOut=.25;std::vector<ClipSpec> pair{a,later};
 auto cross=timelineCrossfade(pair,1,21,2,64,120);check(cross.left==0&&cross.right==1&&cross.first.fadeOut==.5&&cross.second.fadeIn==.5&&cross.first.fadeIn==.25&&cross.second.fadeOut==.25,"Complementary linear overlap fades");
 auto badCross=[&](std::vector<ClipSpec> c,int cursor){try{timelineCrossfade(c,0,cursor,2,64,120);return false;}catch(...){return true;}};
 auto third=later;third.step=22;check(badCross({a,later,third},21)&&badCross(pair,24),"Reject third overlapping clip and cursor outside overlap");auto nested=later;nested.length=.25;nested.fadeOut=0;check(badCross({a,nested},20),"Reject contained clip");later.take=true;check(badCross({a,later},21),"Protect performance takes");
 auto data=std::make_shared<AudioData>();data->rate=8000;data->left.assign(32000,1.f);data->right=data->left;AudioClip x{cross.first,data},y{cross.second,data};float l[3]{},r[3]{};x.mix(l,r,3,22000,8000,120);y.mix(l,r,3,22000,8000,120);check(std::abs(l[0]-1.f)<1e-6&&std::abs(r[2]-1.f)<1e-6,"Linear crossfade sums to unity for matching constant signals");
 }
 {ClipSpec c;c.path="precision.wav";c.length=1;auto v=setTimelineFades(c,{.0125,.025,FadeCurve::Smooth,FadeCurve::EqualPower},2,64,120);
 check(v.fadeIn==.0125&&v.fadeOut==.025&&std::abs(fadeWeight(.5,FadeCurve::EqualPower)-std::sqrt(.5))<1e-12&&std::abs(fadeWeight(.25,FadeCurve::Smooth)-.15625)<1e-12,"Numerical fades and curve shape");
 check(std::abs(clipEnvelope(v,.003125)-.15625f)<1e-6&&std::abs(clipEnvelope(v,.9875)-std::sqrt(.5))<1e-6,"Common fade envelope");
 auto project=rack;project.clips={v};auto encoded=writeRack(project);check(encoded.find("ORION_RACK 31")==0,"Curve-aware rack format");auto decoded=readRack(encoded);check(decoded.clips[0].inCurve==FadeCurve::Smooth&&decoded.clips[0].outCurve==FadeCurve::EqualPower&&decoded.clips[0].fadeIn==.0125,"Fade curve round trip");
 project.clips={c};auto old=writeRack(project);check(old.find("ORION_RACK 30")==0&&readRack(old).clips[0].inCurve==FadeCurve::Linear,"Linear-only projects retain v30 compatibility");
 bool invalid=false;try{setTimelineFades(c,{.75,.5},2,64,120);}catch(...){invalid=true;}check(invalid,"Reject excessive precision fades");
 invalid=false;try{setTimelineFades(c,{.1,.1,FadeCurve(99),FadeCurve::Linear},2,64,120);}catch(...){invalid=true;}check(invalid,"Reject unknown curve");
 c.take=true;invalid=false;try{setTimelineFades(c,{.1,.1},2,64,120);}catch(...){invalid=true;}check(invalid,"Protected take cannot receive precision fades");
 }
 std::cout<<"Timeline duplication, source-aware trims, crossfades, precision fades, snapping and undo/redo passed\n";
 {PassageGate g;g.prepare({1,2,true},16,120,48000,128);check(g.first==6128&&g.last==12128&&g.range.repeat,"Passage latency-aligned frame bounds");float l[8],r[8];std::fill_n(l,8,1.f);std::fill_n(r,8,1.f);g.gate(l,r,8,6124);check(l[3]==0&&l[4]==1&&r[7]==1&&!g.completed,"Sample accurate pre-roll gate");std::fill_n(l,8,1.f);std::fill_n(r,8,1.f);g.gate(l,r,8,12124);check(l[3]==1&&l[4]==0&&r[7]==0&&g.completed,"Sample accurate end gate");g.clear();check(!g.active&&!g.completed,"Passage reset");bool invalid=false;try{g.prepare({2,2,false},16,120,48000,0);}catch(...){invalid=true;}check(invalid,"Invalid passage rejected");}
 std::cout<<"Passage gate, latency alignment, boundaries and reset passed\n";}
 {auto saved=rack;saved.session.bars=4;updateMarker(saved.markers,16,"Verse",false,saved.session.bars*16);updateMarker(saved.markers,0,"Intro",false,saved.session.bars*16);auto round=readRack(writeRack(saved));check(round.markers.size()==2&&round.markers[0].name=="Intro"&&round.markers[1].step==16&&oldRack.markers.empty(),"Marker persistence, ordering and migration");check(studioTemplate(saved).markers.empty(),"Templates exclude markers");updateMarker(round.markers,16,"Chorus",false,64);check(round.markers[1].name=="Chorus","Marker rename");updateMarker(round.markers,16,"",true,64);check(round.markers.size()==1,"Marker removal");
 bool rejected=false;try{updateMarker(round.markers,64,"Outside",false,64);}catch(...){rejected=true;}check(rejected&&round.markers.size()==1,"Out of range marker transaction");
 ClickSettings click{true,.1f};float l[256]{},r[256]{};addMonitorClick(l,r,256,0,48000,120,128,64,click);check(l[100]==0&&std::abs(l[160])>1e-5&&l[160]==r[160],"Click aligns with output latency");float a[256]{},b[256]{};addMonitorClick(a,b,256,0,48000,120,128,64,click,256,512);check(std::all_of(a,a+256,[](float x){return x==0;}),"Click respects audition gate");click.enabled=false;addMonitorClick(a,b,256,0,48000,120,0,64,click);check(std::all_of(a,a+256,[](float x){return x==0;}),"Click disabled is silent");
 std::cout<<"Rehearsal marker recall and monitor click alignment passed\n";}
 {CountIn count;count.prepare(1,48000,120);check(count.active&&count.total==96000&&!count.complete(),"One-bar count-in length");ClickSettings click{false,.1f,1,1};float l[256]{},r[256]{};count.render(l,r,256,48000,120,click);check(count.frame==256&&l[32]!=0&&l[32]==r[32],"Count-in click independent of regular click enable");
 count.frame=count.total-4;count.render(l,r,256,48000,120,click);check(count.complete()&&l[4]==0&&l[255]==0,"Count-in stops exactly at end");count.clear();check(!count.active&&count.frame==0,"Cancel count-in");count.prepare(0,48000,120);check(!count.active,"Zero-bar count-in");check(clickSample(32,48000,120,.1f,0)!=clickSample(32,48000,120,.1f,2),"Distinct click voices");
 std::cout<<"Count-in timing, monitor click voices and cancellation passed\n";}
 {PrintSelection selected;selected.tracks[0]=true;std::array<bool,16> committed{};std::array<std::array<bool,16>,16> routes{};routes[0][1]=true;routes[1][2]=true;auto armed=armLinkedDestinations(selected,committed,routes,3,{});check(armed.count()==3,"Recording arm closure");
 AudioClip old;old.spec.take=true;old.spec.active=true;old.spec.track=0;old.spec.path="old.wav";old.spec.length=1;old.diskRate=48000;old.diskFrames=48000;std::vector<AudioClip> clips{old};prepareTakeSelection(clips,selected,true);check(clips[0].spec.active,"Review does not deactivate original");prepareTakeSelection(clips,selected,false);check(!clips[0].spec.active,"Commit archives original");
 ClipSpec a=old.spec,b=a;a.batch=b.batch="group";b.track=2;bool rejected=false;try{validatePrintBatch(selected,{a,b});}catch(...){rejected=true;}check(rejected,"Partial batch rejected");auto linked=armLinkedDestinations(selected,committed,{},3,{a,b});check(linked.tracks[2],"Arm existing synchronized batch");
 std::cout<<"Recording desk arm closure, batch validation and review preservation passed\n";}
 {auto p=punchFrames({4,8,.001},16,120,8000,16000);check(p.first==4000&&p.last==8000&&p.cross==8,"Punch musical sample bounds");float l[20],r[20],dl[20],dr[20];std::fill_n(l,20,.2f);std::fill_n(r,20,.2f);std::fill_n(dl,20,.8f);std::fill_n(dr,20,.8f);blendPunchBlock(l,r,dl,dr,20,3996,p);check(l[0]==.2f&&l[4]==.2f&&std::abs(l[8]-.5f)<1e-6&&l[12]==.8f,"Punch block crossing start");check(punchWeight(p,7999)==0&&punchWeight(p,8000)==0&&punchWeight(p,7991)==1,"Punch end fade");bool rejected=false;try{punchFrames({4,4,.02},16,120,8000,16000);}catch(...){rejected=true;}check(rejected,"Invalid punch rejected");std::cout<<"Punch frame boundaries and streaming crossfade passed\n";}
 {ClipSpec a;a.take=true;a.track=0;a.batch="base";ClipSpec b=a;b.track=1;ClipSpec c=a;c.batch="donor";ClipSpec d=c;d.track=1;ClipSpec e=a;e.batch="other";e.track=2;std::vector<ClipSpec> clips{a,b,c,d,e};std::vector<CompPassage> recipe;insertCompPassage(recipe,{2,{8,12,.01}},16);insertCompPassage(recipe,{2,{0,4,.01}},16);validateCompRecipe(recipe,clips,0,16,120,48000,96000);check(recipe.front().range.firstStep==0&&sameTakeTracks(takeMembers(clips,0),takeMembers(clips,2)),"Sorted comp recipe and matching batch tracks");bool overlap=false;try{insertCompPassage(recipe,{2,{3,9,.01}},16);}catch(...){overlap=true;}check(overlap&&recipe.size()==2,"Overlap rejected without altering recipe");bool mismatch=false;try{validateCompRecipe({{4,{0,4,.01}}},clips,0,16,120,48000,96000);}catch(...){mismatch=true;}check(mismatch,"Mismatched group rejected");check(takeMembers(clips,2).at(1)==3,"Donor channel mapping");a.path="base.wav";b.path="base2.wav";c.path="donor.wav";d.path="donor2.wav";e.path="other.wav";clips={a,b,c,d,e};auto bytes=writeCompDocument({0,recipe},clips,16,120);check(!compatibleCompDonor(clips,0,1)&&compatibleCompDonor(clips,0,2),"Different member of same batch is not a donor");bool invalidDoc=false;try{writeCompDocument({0,{{1,{0,4,.01}}}},clips,16,120);}catch(...){invalidDoc=true;}check(invalidDoc,"Same-batch recipe rejected");invalidDoc=false;try{writeCompDocument({0,{{2,{0,1,.5}}}},clips,16,120);}catch(...){invalidDoc=true;}check(invalidDoc,"Excessive fade rejected before recipe save");std::swap(clips[0],clips[2]);auto restored=readCompDocument(bytes,clips,16,120);check(restored.base==2&&restored.passages[0].donor==0,"Comp recipe resolves reordered sources");bool missing=false;clips[0].path="changed.wav";try{readCompDocument(bytes,clips,16,120);}catch(...){missing=true;}check(missing,"Missing recipe source rejected");std::cout<<"Multi-passage comp validation and recipe persistence passed\n";}
 {ClipSpec a;a.take=true;a.track=0;a.path="a.wav";a.dryPath="a-dry.wav";ClipSpec b=a;b.path="b.wav";b.dryPath="b-dry.wav";std::vector<ClipSpec> clips{a,b};CompDocument doc{0,{{1,{0,4,.01}}},true};auto bytes=writeCompDocument(doc,clips,16,120);auto saved=readCompDocument(bytes,clips,16,120);check(saved.dry&&compSourcePath(clips[1],true)=="b-dry.wav","Dry comp option and archive mapping");auto legacy=readCompDocument("ORION_COMP 1 16 120 1\n0 \"a.wav\"\n0 \"b.wav\" 0 4 0.01\n",clips,16,120);check(!legacy.dry,"Legacy recipe defaults to wet");clips[1].dryPath.clear();bool missing=false;try{validateDryComp(clips,0,doc.passages);}catch(...){missing=true;}check(missing,"Incomplete dry archive rejected");clips[1].dryPath=clips[1].path;bool alias=false;try{validateDryComp(clips,0,doc.passages);}catch(...){alias=true;}check(alias,"Wet file cannot masquerade as dry source");std::cout<<"Parallel dry comp and legacy recipe migration passed\n";}
 {std::vector<CompPassage> recipe{{1,{0,4,.01}},{2,{8,12,.01}}};check(compCoverage(recipe,16)==8,"Comp coverage");replaceCompPassage(recipe,0,{3,{4,8,.02}},16,120);check(recipe[0].donor==3&&recipe[0].range.firstStep==4&&compCoverage(recipe,16)==8,"Replace selected passage");bool invalid=false;try{replaceCompPassage(recipe,0,{3,{7,10,.01}},16,120);}catch(...){invalid=true;}check(invalid&&recipe[0].range.firstStep==4,"Rejected replacement preserves recipe");invalid=false;try{validateCompRange({0,1,.5},16,120);}catch(...){invalid=true;}check(invalid,"Reject fade longer than half passage");std::cout<<"Comp coverage, replacement and early fade validation passed\n";}
 {PatchSnapshot p;p.channels.resize(2);p.totalLatency=128;p.channels[0].instruments[0].state=PatchState::Ready;p.channels[0].instruments[0].buses[0]=2;p.channels[0].outputs[0][0].target=1;p.channels[1].committed=true;p.channels[1].hasTake=true;p.channels[0].keys[0].source=1;auto issues=patchWarnings(p);check(issues.size()==2,"Patchbay detects committed destination and missing sidechain");p.channels[1].committed=false;p.channels[0].mix[0].state=PatchState::Ready;p.channels[0].mix[0].keyChannels=2;check(patchWarnings(p).empty(),"Valid patch routing");p.channels[0].outputs[0][1].target=1;check(patchWarnings(p).size()==1,"Unavailable instrument bus flagged");std::cout<<"Patchbay routing diagnostics passed\n";}
 {auto state=rack;state.plugins.push_back({0,3,"effect",""});state.plugins.back().wet=.35f;auto restored=readRack(writeRack(state));check(std::abs(restored.plugins.back().wet-.35f)<1e-6,"Insert wet setting persisted");bool invalid=false;state.plugins.back().wet=1.2f;try{writeRack(state);}catch(...){invalid=true;}check(invalid,"Invalid wet rejected");
 float l[]={.8f,.6f},r[]={.6f,.4f},a[]={.2f,.4f},b[]={.4f,.6f};blendInsert(l,r,a,b,2,.5f);check(std::abs(l[0]-.5f)<1e-6&&std::abs(r[1]-.5f)<1e-6,"Parallel blend");blendInsert(l,r,a,b,2,0);check(l[0]==a[0]&&r[1]==b[1],"Full dry reference");check(adjacentInsert(6,1)==7&&adjacentInsert(21,-1)==20,"Adjacent chain moves");bool boundary=false;try{adjacentInsert(21,1);}catch(...){boundary=true;}check(boundary,"Cross-group move rejected");std::cout<<"Modular insert persistence, blend and chain bounds passed\n";}
 {auto source=canonicalInsert(0,6,2),dest=canonicalInsert(1,2,2);validateInsertTransfer(source,dest,false,false,false,true);check(sameInsert(canonicalInsert(0,4,2),canonicalInsert(1,4,2)),"Global insert identity independent of track");bool occupied=false;try{validateInsertTransfer(source,dest,true,false,false,false);}catch(...){occupied=true;}check(occupied,"Occupied insert rejected");bool key=false;try{validateInsertTransfer(source,dest,false,false,true,true);}catch(...){key=true;}check(key,"Move with assigned sidechain rejected");bool destKey=false;try{validateInsertTransfer(source,dest,false,true,false,false);}catch(...){destKey=true;}check(destKey,"Destination sidechain rejected");std::cout<<"Insert transfer addressing and routing safeguards passed\n";}
 {PrintSelection selection;selection.tracks[0]=selection.tracks[1]=true;selection.dry=true;std::array<std::string,16> paths;paths[0]="dry1.wav";paths[1]="dry2.wav";std::array<bool,16> committed{};std::array<std::array<bool,16>,16> routes{};routes[0][1]=true;validateBatchReamp(selection,paths,committed,routes,3,48000,0);routes[2][1]=true;bool rejected=false;try{validateBatchReamp(selection,paths,committed,routes,3,48000,0);}catch(...){rejected=true;}check(rejected,"Incoming external reamp dependency rejected");routes[2][1]=false;paths[1].clear();rejected=false;try{validateBatchReamp(selection,paths,committed,routes,3,48000,0);}catch(...){rejected=true;}check(rejected,"Missing dry source rejected");float l[4]{},r[4]{};check(copyStreamReampBlock(l,r,4,2,4,[](uint64_t f,float& a,float& b){a=float(f)/10;b=-a;return true;})&&l[0]==.2f&&r[1]==-.3f&&l[2]==0&&r[3]==0,"Streamed dry frame alignment and zero tail");check(!copyStreamReampBlock(l,r,4,0,4,[](uint64_t,float&,float&){return false;}),"Reamp read failure stops batch");std::cout<<"Batch reamp source validation and streaming alignment passed\n";}
 {float l=0,r=0;check(reviewAverage(2,[](size_t i,float& x,float& y){x=i?.6f:.2f;y=-x;return true;},l,r)&&std::abs(l-.4f)<1e-6&&std::abs(r+.4f)<1e-6,"Synchronized review average");check(!reviewAverage(2,[](size_t i,float& x,float& y){x=y=.1f;return i==0;},l,r),"Review read error rejected");RecordLevel a,b;float x[8],y[8];std::fill_n(x,8,.25f);std::fill_n(y,8,.5f);a.add(x,x,8,.999);b.add(y,y,8,.999);auto g=matchReview(a,b);check(std::abs(g.a-1)<1e-6&&std::abs(g.b-.5f)<1e-6,"RMS match attenuation");bool silent=false;try{matchReview(a,RecordLevel{});}catch(...){silent=true;}check(silent,"Silent match rejected");std::cout<<"Synchronized take review and attenuation-only RMS matching passed\n";}
 {auto source=rack;source.room.enabled=true;source.tape.enabled=true;source.channels[0].calibration.trimDb=3;source.plugins.push_back({0,3,"rec","state"});source.plugins.back().wet=.4f;
 auto snap=readRecordingSnapshot(writeRecordingSnapshot(recordingSnapshot(source)));check(snap.plugins.size()==1&&snap.plugins[0].slot==3&&snap.plugins[0].wet==.4f&&snap.room.enabled&&snap.tape.enabled&&snap.channels[0].calibration.trimDb==3&&snap.session.notes.empty(),"Scoped recording snapshot round trip");matchRecordingSnapshot(snap,source);auto changed=source;std::swap(changed.channels[0].id,changed.channels[1].id);bool mismatch=false;try{matchRecordingSnapshot(snap,changed);}catch(...){mismatch=true;}check(mismatch,"Reordered channel IDs rejected");snap.plugins.push_back(source.plugins[0]);bool invalid=false;try{writeRecordingSnapshot(snap);}catch(...){invalid=true;}check(invalid,"Non-recording plugin rejected");std::cout<<"Scoped recording setup round trip and identity checks passed\n";}
 {auto state=rack;state.profile={StudioEra::Digital1990s,ProductionTechnique::WallOfSound};auto restored=readRack(writeRack(state));check(restored.profile.era==StudioEra::Digital1990s&&restored.profile.technique==ProductionTechnique::WallOfSound,"Independent era and technique persistence");check(restored.session.notes.size()==state.session.notes.size()&&restored.plugins.size()==state.plugins.size(),"Profile does not replace audio or plugins");for(auto& era:studioEras){std::array<bool,7> seen{};for(auto w:era.order){check(!seen[size_t(w)],"Workspace order has no duplicates");seen[size_t(w)]=true;}}bool invalid=false;try{validateStudioProfile({StudioEra(99),ProductionTechnique::Neutral});}catch(...){invalid=true;}check(invalid,"Invalid profile rejected");check(oldRack.profile.era==StudioEra::Analogue1970s&&oldRack.profile.technique==ProductionTechnique::Neutral,"Legacy default profile");for(int e=0;e<int(studioEras.size());e++){StudioProfile p{StudioEra(e),ProductionTechnique::Neutral};auto& order=studioEra(p).order;for(size_t i=0;i<order.size();i++){check(workspacePosition(p,order[i])==i,"Era navigation position");check(adjacentWorkspace(p,order[i],-1)==order[i?i-1:0]&&adjacentWorkspace(p,order[i],1)==order[std::min(i+1,order.size()-1)],"Bounded era navigation");check(*workspaceGuides[size_t(order[i])].nextTask,"Workflow guidance available");}}std::cout<<"Independent studio workflow profiles and legacy migration passed\n";}
 {for(int i=0;i<int(studioEras.size());i++){auto& desk=eraDesk({StudioEra(i),ProductionTechnique::Neutral});check(validCapacityGuide(desk,0),"Unrestricted guide always available");for(auto tool:desk.tools)check(std::string(deskToolName(tool)).size()>0,"Era desk tool mapping");}check(validCapacityGuide(eraDesk({StudioEra::EarlyMultitrack,ProductionTechnique::Neutral}),4)&&!validCapacityGuide(eraDesk({StudioEra::EarlyMultitrack,ProductionTechnique::Neutral}),16),"Early tape advisory track count");check(eraDesk({StudioEra::Mono,ProductionTechnique::Neutral}).tools[0]==DeskTool::Room&&eraDesk({StudioEra::Modern,ProductionTechnique::WallOfSound}).tools[0]==DeskTool::Timeline,"Era workflow independent of technique");std::cout<<"Era desk layouts and capacity guides passed\n";}
 {for(int i=0;i<int(productionTechniques.size());i++){auto method=ProductionTechnique(i);auto& a=methodAssistant({StudioEra::Mono,method});for(int e=0;e<int(studioEras.size());e++)check(&a==&methodAssistant({StudioEra(e),method}),"Method must not depend on era");for(auto& stage:a.stages){check(*stage.title&&*stage.task,"Empty method stage");for(auto tool:stage.tools){check(size_t(tool)<deskToolNames.size(),"Invalid method shortcut");check(tool!=DeskTool::Rehearse,"Method must not start transport");}}}check(methodAssistant({StudioEra::Modern,ProductionTechnique::WallOfSound}).stages[1].tools[0]==DeskTool::Room,"Wall of Sound room preparation");check(methodAssistant({StudioEra::Mono,ProductionTechnique::Electronic}).stages[0].tools[0]==DeskTool::Hardware,"Electronic hardware preparation");bool rejected=false;try{methodAssistant({StudioEra::Modern,ProductionTechnique(99)});}catch(const std::runtime_error&){rejected=true;}check(rejected,"Invalid method accepted");std::cout<<"Production method assistants passed\n";}
 {Rack source;source.session.tracks.resize(2);source.channels.resize(2);source.channels[0].id="a";source.channels[1].id="b";source.tape.seed=42;source.channels[0].calibration.trimDb=3;source.channels[1].microphones=micPreset(MicMS);source.channels[0].placement.sx=.4f;source.plugins.push_back({0,3,"fixture","state"});auto baseline=writeRecordingSnapshot(source);
 for(int e=0;e<int(studioEras.size());e++){for(unsigned mask=0;mask<8;mask++){auto next=equipmentProposal(source,StudioEra(e),mask,0);check(next.plugins.size()==1&&next.plugins[0].state=="state","Equipment must retain inserts");check(next.channels[0].calibration.trimDb==3&&next.channels[0].placement.sx==.4f&&next.channels[1].microphones.technique==MicMS,"Equipment must retain calibration, placement and unselected track");check(next.tape.seed==42,"Equipment must preserve tape seed");if(!mask)check(writeRecordingSnapshot(next)==baseline,"No equipment selected must be no-op");validateRecordingSnapshot(next);}}
 auto mono=equipmentProposal(source,StudioEra::Mono,EquipmentMic,0);check(mono.channels[0].microphones.enabled&&mono.channels[0].microphones.technique==MicMono,"Mono source microphone");auto digital=equipmentProposal(equipmentProposal(source,StudioEra::Analogue1970s,7,0),StudioEra::Digital1990s,7,0);check(!digital.room.enabled&&!digital.tape.enabled&&!digital.channels[0].microphones.enabled,"Digital bypass");check(writeRecordingSnapshot(source)==baseline,"Equipment proposal mutated source");bool bad=false;try{equipmentProposal(source,StudioEra::Mono,EquipmentMic,2);}catch(const std::runtime_error&){bad=true;}check(bad,"Invalid microphone track accepted");std::cout<<"Historical equipment configurations passed\n";} 
 {PatchSnapshot p;p.channels.resize(2);p.totalLatency=64;p.channels[0].name="Drums";p.channels[0].committed=true;p.channels[0].hasTake=true;p.channels[1].recording[0].state=PatchState::Deferred;p.channels[1].recording[0].name="Tape plugin";std::vector<PreflightTrack> tracks(2);tracks[0].activeDryReference=true;
 auto report=recordingPreflight(p,{StudioEra::Analogue1970s,ProductionTechnique::WallOfSound},tracks,48000,256);
 check(report.find("1 issue(s)")!=std::string::npos&&report.find("deferred plugin Tape plugin")!=std::string::npos&&report.find("dry archive reference present")!=std::string::npos&&report.find("Wall of Sound")!=std::string::npos,"Preflight reports routing, archive and method");
 p.channels[1].recording[0].state=PatchState::Empty;auto clean=recordingPreflight(p,{},tracks,48000,256);check(clean.find("0 issue(s)")!=std::string::npos&&clean.find("does not verify")!=std::string::npos,"Preflight limits and clear routing");
 bool mismatch=false;try{recordingPreflight(p,{}, {},48000,256);}catch(const std::runtime_error&){mismatch=true;}check(mismatch,"Preflight rejects mismatched track state");std::cout<<"Recording preflight checks passed\n";}
 {auto state=rack;state.tapeSheet.capacity=4;state.tapeSheet.allocation[0]=1;state.tapeSheet.allocation[1]=2;auto saved=readRack(writeRack(state));check(sameTapeSheet(state.tapeSheet,saved.tapeSheet)&&oldRack.tapeSheet.capacity==0,"Tape sheet roundtrip and legacy default");
 auto sources=tapeBounceSources(saved.tapeSheet,2,{1,2},3);check(sources==std::vector<size_t>({0,1}),"Bounce source expansion");bool rejected=false;try{tapeBounceSources(saved.tapeSheet,2,{1,2},2);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Occupied bounce destination rejected");
 saved.tapeSheet.allocation[1]=1;auto report=tapeSheetReport(saved.tapeSheet,{"Drums","Bass"});check(report.find("planned reduction; not rendered")!=std::string::npos,"Shared position is planning only");saved.tapeSheet.allocation[2]=4;rejectRack(saved);check(studioTemplate(state).tapeSheet.capacity==0,"Template excludes track allocation");std::cout<<"Tape track sheet persistence and bounce plan validation passed\n";}
 {TapeSheet s;s.capacity=4;s.allocation[0]=1;s.allocation[1]=2;AudioClip a,b;a.spec.take=b.spec.take=true;a.spec.path="a.wav";b.spec.path="b.wav";b.spec.track=1;a.diskRate=b.diskRate=48000;a.diskFrames=b.diskFrames=48000;
 std::vector<AudioClip> clips{a,b};auto indices=bounceTakeIndices(s,2,{1,2},3,clips,48000,48000);check(indices==std::vector<size_t>({0,1}),"Bounce selects active aligned sources");
 float l[2]{},r[2]{},x[]={.8f,.2f},y[]={-.2f,.6f};addBounceBlock(l,r,x,y,2,2,false);addBounceBlock(l,r,x,y,2,2,false);check(std::abs(l[0]-.8f)<1e-6&&std::abs(r[0]+.2f)<1e-6,"Equal weight stereo reduction");
 l[0]=r[0]=0;addBounceBlock(l,r,x,y,1,2,true);check(std::abs(l[0]-.15f)<1e-6&&l[0]==r[0],"Dual mono reduction");
 check(bounceManifest(clips,indices,s,3,48000,48000,false).find("a.wav")!=std::string::npos,"Bounce provenance contains original WAV");
 clips[1].spec.active=false;bool rejected=false;try{bounceTakeIndices(s,2,{1,2},3,clips,48000,48000);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Missing active take rejected");std::cout<<"Tape bounce source selection, reduction and provenance passed\n";}
 {BounceMix m;validateBounceMix(m);float l[2]{},r[2]{},a[]={.8f,-.4f},b[]={.2f,.6f};BounceStrip strip;strip.pan=1;mixBounceBlock(l,r,a,b,2,2,false,strip,0);check(l[0]==0&&std::abs(r[0]-.1f)<1e-6,"Stereo balance attenuation");strip.mute=true;mixBounceBlock(l,r,a,b,2,2,false,strip,0);check(std::abs(r[0]-.1f)<1e-6,"Muted reduction source");strip.mute=false;strip.invert=true;l[0]=r[0]=0;mixBounceBlock(l,r,a,b,1,2,true,strip,0);check(std::abs(l[0]+.25f)<1e-6&&l[0]==r[0],"Mono ignores balance, honors polarity");
 strip={12,0,false,false};l[0]=r[0]=0;mixBounceBlock(l,r,a,b,1,2,false,strip,0);check(bouncePeak(l,r,1)>1,"Detect clipping before integer output");l[0]=r[0]=0;mixBounceBlock(l,r,a,b,1,2,false,strip,-12);check(std::abs(l[0]-.4f)<1e-6,"Master trim compensates source gain");m.strips[0].pan=2;bool invalid=false;try{validateBounceMix(m);}catch(...){invalid=true;}check(invalid,"Reject invalid reduction strip");std::cout<<"Reduction console mixing and peak safety passed\n";}
 {validateBounceInsert(2,2,16,.5f,false);for(int i=0;i<4;i++){bool rejected=false;try{validateBounceInsert(i==0?4:2,2,i==1?maxCompensation+1:0,i==2?1.5f:1.f,i==3);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Unsupported reduction effect rejected");}BounceMix m;check(m.recordingChain==-1,"Clean reduction default");m.recordingChain=16;bool invalid=false;try{validateBounceMix(m);}catch(...){invalid=true;}check(invalid,"Invalid reduction chain rejected");
 check(appendBounceLatency(5,7)==12,"Serial latency sum");bool overflow=false;try{appendBounceLatency(maxCompensation,1);}catch(...){overflow=true;}check(overflow,"Serial latency bound");auto w=bounceOutputWindow(0,8,10,3);check(w.offset==3&&w.count==5,"Initial latency crop");w=bounceOutputWindow(8,8,10,3);check(w.offset==0&&w.count==5,"End crop preserves recording length");
 StereoDelay dry,wet;dry.prepare(3);wet.prepare(3);float dl[8]={1},dr[8]={.5f},wl[8]={.5f},wr[8]={.25f};dry.process(dl,dr,8);wet.process(wl,wr,8);blendBounceInsert(wl,wr,dl,dr,8,.5f);check(wl[0]==0&&std::abs(wl[3]-.75f)<1e-6&&std::abs(wr[3]-.375f)<1e-6,"Latency aligned parallel impulse");blendBounceInsert(wl,wr,dl,dr,8,0);check(wl[3]==1,"Dry bypass retains aligned timing");std::cout<<"Reduction latency, wet blend and output window passed\n";}
 {ReductionRms a,b;float l[]={.5f,-.5f},r[]={.5f,-.5f},x[]={.25f,-.25f};a.add(l,r,2);b.add(x,x,2);check(std::abs(a.rms()-.5)<1e-8&&std::abs(b.rms()-.25)<1e-8,"Stereo RMS measurement");auto gains=reductionMatch(a.rms(),b.rms());check(gains[0]==.5f&&gains[1]==1.f,"Attenuation-only audition matching");gains=reductionMatch(0,.5);check(gains[0]==1&&gains[1]==1,"Silent audition does not mute audible reference");std::cout<<"Reduction audition level matching passed\n";}
 {for(int version=1;version<=3;version++){auto h=readBounceArchiveHeader("ORION_BOUNCE "+std::to_string(version)+"\nDestination tape position 3 / 8\n48000 Hz / 96000 frames\n");check(h.version==version&&h.destination==3&&h.rate==48000&&h.frames==96000&&bounceArchiveWaveName(h)=="Tape 3 - reduction.wav","Archive header migration");}
 for(auto bytes:{"ORION_BOUNCE 4\nDestination tape position 3 / 8\n48000 Hz / 96000 frames\n","ORION_BOUNCE 3\nDestination tape position 9 / 8\n48000 Hz / 96000 frames\n","ORION_BOUNCE 3\nDestination tape position 3 / 8\n48000 Hz / 9999999999 frames\n","ORION_BOUNCE 3\n"}){bool rejected=false;try{readBounceArchiveHeader(bytes);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Malformed archive rejected");}std::cout<<"Reduction generation archive header validation passed\n";}
 {std::string manifest="ORION_BOUNCE 3\nDestination tape position 3 / 4\n48000 Hz / 96000 frames\nSource channel 1 / tape 1 / \"a.wav\" / provenance \"\"\nSource channel 2 / tape 2 / \"b.wav\" / provenance \"\"\n";auto sources=readBounceArchiveSources(manifest);check(sources.size()==2&&sources[0].channel==0&&sources[1].path=="b.wav","Archive lineage parsing");
 TapeSheet sheet;sheet.capacity=4;sheet.allocation[0]=1;sheet.allocation[1]=2;ClipSpec a,b;a.take=b.take=true;a.path="a.wav";b.path="b.wav";b.track=1;std::vector<ClipSpec> clips{a,b};auto next=planGenerationImport(sheet,3,2,3,sources,clips,true);check(next.allocation[0]==0&&next.allocation[1]==0&&next.allocation[2]==3&&sheet.allocation[0]==1&&clips[0].active,"Reclamation only changes proposed allocation");next=planGenerationImport(sheet,3,2,3,sources,clips,false);check(next.allocation[0]==1&&next.allocation[2]==3,"Assignment without reclamation");clips[0].path="different.wav";bool rejected=false;try{planGenerationImport(sheet,3,2,3,sources,clips,true);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Reclamation requires matching source identity");std::cout<<"Generation import allocation and safe reclamation passed\n";}
 {GenerationPlayback a;a.sheet.capacity=4;a.sheet.allocation[0]=1;a.sheet.allocation[1]=2;a.committed[0]=a.committed[1]=true;a.mute[1]=true;a.active={true,true,false};ClipSpec x,y,z;x.take=y.take=z.take=true;x.path="a.wav";y.path="b.wav";y.track=1;z.track=2;z.path="bounce.wav";z.active=false;std::vector<ClipSpec> clips{x,y,z};std::vector<BounceArchiveSource> src{{0,1,"a.wav"},{1,2,"b.wav"}};auto b=planReducedPlayback(a,3,2,3,2,src,clips,true);check(b.mute[0]&&b.mute[1]&&!b.mute[2]&&b.committed[2]&&b.active[2]&&b.sheet.allocation[0]==0&&b.sheet.allocation[2]==3,"Reversible reduction state");check(!a.mute[0]&&a.mute[1]&&!a.committed[2]&&!a.active[2]&&a.sheet.allocation[0]==1,"Original state preserved");check(!sameGenerationPlayback(a,b)&&sameGenerationPlayback(a,a),"Stale recall comparison");a.solo[0]=true;bool rejected=false;try{planReducedPlayback(a,3,2,3,2,src,clips,true);}catch(...){rejected=true;}check(rejected,"Solo conflicts rejected");std::cout<<"Reversible generation playback planning passed\n";}
 {auto state=rack;state.clips.clear();state.plugins.clear();state.channels.resize(3);state.session.tracks.resize(3);for(auto& c:state.channels){c.id.clear();c.solo=false;c.mute=false;c.committed=false;}state.tapeSheet={};state.tapeSheet.capacity=4;state.tapeSheet.allocation[0]=1;state.tapeSheet.allocation[1]=2;
 ClipSpec x,y,z;x.take=y.take=z.take=true;x.path="a.wav";y.path="b.wav";y.track=1;z.track=2;z.path="bounce.wav";z.active=false;state.clips={x,y,z};state.channels[0].committed=state.channels[1].committed=true;
 auto original=rackGenerationPlayback(state);auto reduced=planReducedPlayback(original,3,2,3,2,{{0,1,"a.wav"},{1,2,"b.wav"}},state.clips,true);state.generation=GenerationPair{original,reduced,false,"Rhythm reduction","2026-12-13"};auto restored=readRack(writeRack(state));check(restored.generation&&sameGenerationPlayback(restored.generation->original,original)&&sameGenerationPlayback(restored.generation->reduced,reduced)&&!restored.generation->reducedOn,"Persistent generation pair");
 for(size_t i=0;i<3;i++){state.channels[i].committed=reduced.committed[i];state.channels[i].mute=reduced.mute[i];state.clips[i].active=reduced.active[i];}state.tapeSheet=reduced.sheet;state.generation->reducedOn=true;restored=readRack(writeRack(state));check(restored.generation&&restored.generation->reducedOn,"Reduced selection survives project reopening");check(!studioTemplate(state).generation&&!oldRack.generation,"No generations in templates or legacy projects");
 state.generation->original.active.pop_back();rejectRack(state);std::cout<<"Persistent recording generation pair passed\n";}
 {GenerationPlayback original;original.sheet.capacity=4;original.sheet.allocation[0]=1;original.sheet.allocation[1]=2;original.committed[0]=original.committed[1]=true;original.active={true,true,false};ClipSpec a,b,c;a.take=b.take=c.take=true;a.path="a.wav";b.path="b.wav";b.track=1;c.track=2;c.path="c.wav";c.active=false;std::vector<ClipSpec> clips{a,b,c};auto reduced=planReducedPlayback(original,4,2,3,2,{{0,1,"a.wav"},{1,2,"b.wav"}},clips,true);auto history=appendGenerationNode({},original,reduced,"First","date",4,clips);check(history.nodes.size()==2&&history.selected==1,"Root and first generation");
 history.selected=0;original.active.push_back(false);ClipSpec e=c;e.track=3;e.path="d.wav";clips.push_back(e);auto alternate=planReducedPlayback(original,4,3,4,3,{{0,1,"a.wav"},{1,2,"b.wav"}},clips,true);history=appendGenerationNode(history,original,alternate,"Alternative","date",4,clips);check(history.nodes.size()==3&&history.nodes[2].parent==0&&!history.nodes[1].state.active[3],"Branch preserves sibling state");auto state=rack;state.plugins.clear();state.channels.resize(4);state.session.tracks.resize(4);state.clips=clips;state.generation.reset();state.tapeSheet=alternate.sheet;for(size_t i=0;i<4;i++){state.channels[i].id.clear();state.channels[i].mute=alternate.mute[i];state.channels[i].solo=alternate.solo[i];state.channels[i].committed=alternate.committed[i];state.clips[i].active=alternate.active[i];}state.generationHistory=history;auto restored=readRack(writeRack(state));check(restored.generationHistory.nodes.size()==3&&restored.generationHistory.selected==2,"Branch history persistence");orion::editGenerationMetadata(state.generationHistory,2,"Alternate mix","Engineer notes");restored=readRack(writeRack(state));check(restored.generationHistory.nodes[2].name=="Alternate mix"&&restored.generationHistory.nodes[2].notes=="Engineer notes","Generation metadata roundtrip");
 MixState gm;gm.channels.resize(4);gm.channels[2].gain=.42f;gm.channels[3].pan=.6f;gm.master=.55f;state.generationHistory.nodes[2].mix=generationMixForPlayback(gm,alternate,4);restored=readRack(writeRack(state));check(restored.generationHistory.nodes[2].mix&&sameMix(*restored.generationHistory.nodes[2].mix,*state.generationHistory.nodes[2].mix),"Generation mixer roundtrip");check(!restored.generationHistory.nodes[1].mix,"Independent optional generation mix");auto bad=state;bad.generationHistory.nodes[2].mix->channels[0].mute=!alternate.mute[0];rejectRack(bad);
 state.generationHistory.nodes[2].equipmentPath="generation.orion-equipment";restored=readRack(writeRack(state));check(restored.generationHistory.nodes[2].equipmentPath=="generation.orion-equipment","Equipment link persistence");
 auto equipmentSource=state;equipmentSource.plugins.push_back({0,3,"<PLUGIN/>","effect-state"});equipmentSource.channels[0].calibration.trimDb=3;auto eq=generationEquipmentSnapshot(equipmentSource);auto eqSaved=readGenerationEquipment(writeGenerationEquipment(eq));check(eqSaved.clips.empty()&&eqSaved.generationHistory.nodes.empty()&&eqSaved.plugins.size()==1,"Equipment only sidecar");auto eqBytes=writeGenerationEquipment(eqSaved);auto eqName=equipmentAssetName(fingerprintEquipment(eqBytes));check(validEquipmentAssetName(eqName)&&!validEquipmentAssetName("../"+eqName),"Safe equipment asset names");bool corrupt=false;try{fingerprintEquipment(eqBytes+"invalid");}catch(...){corrupt=true;}check(corrupt,"Corrupted equipment rejected");auto portable=state;for(size_t i=0;i<portable.clips.size();i++){AssetFingerprint f;f.bytes=100;f.hash+=i;portable.clips[i].path=f.name();}portable.generationHistory.nodes[2].equipmentPath=eqName;FolderManifest folder{"{}",portable};std::ostringstream out;writeFolderManifest(out,folder);std::istringstream in(out.str());auto folderRestored=readFolderManifest(in);check(!folderRestored.legacyEquipmentRefs&&folderRestored.rack.generationHistory.nodes[2].equipmentPath==eqName,"Portable equipment manifest roundtrip");folder.rack.generationHistory.nodes[2].equipmentPath="../evil.orion-equipment";bool invalidPath=false;try{std::ostringstream bad;writeFolderManifest(bad,folder);}catch(...){invalidPath=true;}check(invalidPath,"Equipment traversal rejected");ProjectPackage packed;packed.composition="{}";packed.rack=state;for(size_t i=0;i<packed.rack.clips.size();i++){packed.rack.clips[i].path=assetName(i);packed.waves.push_back(std::string("RIFF\0\0\0\0WAVE",12)+"test"+std::to_string(i));}packed.rack.generationHistory.nodes[2].equipmentPath=packageEquipmentName(0);packed.equipment={eqBytes};
 std::ostringstream packageStream;writePackage(packageStream,packed);std::istringstream packageRead(packageStream.str());auto imported=readPackage(packageRead);check(imported.equipment==packed.equipment&&imported.waves==packed.waves&&imported.rack.generationHistory.nodes[2].equipmentPath==packageEquipmentName(0),"Self-contained generation equipment package");auto tampered=packageStream.str();tampered.back()^=1;bool hashRejected=false;try{std::istringstream bad(tampered);readPackage(bad);}catch(...){hashRejected=true;}check(hashRejected,"Package corruption detected");auto missing=packed;missing.equipment.clear();bool missingRejected=false;try{validatePackage(missing);}catch(...){missingRejected=true;}check(missingRejected,"Missing linked equipment rejected");
 auto legacy=packed;legacy.equipment.clear();legacy.rack.generationHistory.nodes[2].equipmentPath="legacy-local.orion-equipment";std::ostringstream legacyStream;legacyStream.write("ORIONPK1",8);putBlob(legacyStream,legacy.composition);putBlob(legacyStream,writeRack(legacy.rack));putU32(legacyStream,uint32_t(legacy.waves.size()));for(auto& w:legacy.waves)putBlob(legacyStream,w);std::istringstream legacyRead(legacyStream.str());check(readPackage(legacyRead).rack.generationHistory.nodes[2].equipmentPath=="legacy-local.orion-equipment","Legacy package references preserved");
 auto applied=applyGenerationEquipment(eqSaved,state);check(applied.plugins.size()==1&&applied.channels[0].calibration.trimDb==3&&applied.clips.size()==state.clips.size()&&applied.generationHistory.nodes.size()==3&&applied.channels[0].mute==state.channels[0].mute,"Equipment recall preserves playback and history");auto wrong=eqSaved;wrong.session.bpm+=1;bool refused=false;try{applyGenerationEquipment(wrong,state);}catch(...){refused=true;}check(refused,"Equipment mismatch rejected");
 auto report=productionComparison(state.generationHistory.nodes[0],state.generationHistory.nodes[2],state.clips,{"Drums","Bass","Reduction A","Reduction B"});check(report.find("RECORDING DIFFERENCES")!=std::string::npos&&report.find("d.wav")!=std::string::npos&&report.find("Both snapshots required")!=std::string::npos,"Production comparison shows take and missing mixer");
 auto eqDiff=equipmentComparison(generationEquipmentSnapshot(state),eqSaved);check(eqDiff.find("added")!=std::string::npos,"Equipment comparison detects added plugin");
 auto added=state.clips;auto extra=added.back();extra.path="extra.wav";extra.active=false;added.push_back(extra);auto now=rackGenerationPlayback(state);now.active.push_back(false);auto remapped=remapGenerationHistory(state.generationHistory,state.clips,added,4,now);check(remapped.nodes[0].state.active.size()==5&&!remapped.nodes[2].state.active[4],"Inactive take addition preserves history");std::swap(added[0],added[1]);remapped=remapGenerationHistory(state.generationHistory,state.clips,added,4,now);check(remapped.nodes.size()==3,"Unique references allow reordering");
 added[0].path="missing-original.wav";bool rejected=false;try{remapGenerationHistory(state.generationHistory,state.clips,added,4,now);}catch(...){rejected=true;}check(rejected,"Changed historical take rejected");state.generationHistory.nodes[2].parent=2;rejectRack(state);std::cout<<"Branching recording history and persistence passed\n";}







 }
 }
 {
 EffectAudition a;a.enabled=true;float il[8],ir[8],ol[8],orr[8];std::fill_n(il,8,.1f);std::fill_n(ir,8,.1f);std::fill_n(ol,8,.2f);std::fill_n(orr,8,.2f);a.measure(il,ir,ol,orr,8);
 check(a.measurable()&&std::abs(a.matchDb()+6.0206f)<.001f,"Effect RMS matching");a.setTrim(a.safeMatchDb());a.apply(ol,orr,8);check(std::abs(ol[0]-.1f)<.0001f&&a.altersSignal(),"Effect audition trim");
 a.bypass=true;a.prepare(3);float l[5]{1,0,0,0,0},r[5]{1,0,0,0,0};a.reference.process(l,r,5);check(l[0]==0&&l[3]==1&&r[3]==1,"Latency matched dry bypass");a.clearMeters();check(!a.measurable(),"Silence cannot produce match");
 std::cout<<"Effect audition RMS matching, gain trim and latency matched dry path passed\n";
 }
 }
 }
 }
 {
 RecoveryManifest recovery{pkg.composition,pkg.rack,"2026-12-11 20:00:00","draft:track-a",""};
 recovery.rack.clips[0].path=(std::filesystem::current_path()/"recording.wav").u8string();std::ostringstream o;writeRecovery(o,recovery);std::istringstream in(o.str());auto restored=readRecovery(in);check(restored.date==recovery.date&&restored.projectKey==recovery.projectKey&&restored.composition==recovery.composition&&restored.rack.clips[0].path==recovery.rack.clips[0].path,"Recovery snapshot roundtrip");
 std::istringstream readback(o.str());verifyRecoveryReadback(readback,recovery);
 auto changedRack=recovery;changedRack.rack.master=recovery.rack.master==.5f?.75f:.5f;
 auto rejectsReadback=[&](const RecoveryManifest& expected){try{std::istringstream actual(o.str());verifyRecoveryReadback(actual,expected);return false;}catch(...){return true;}};
 check(rejectsReadback(changedRack),"Recovery readback rejects altered rack");
 auto changedIdentity=recovery;changedIdentity.sourceFile=(std::filesystem::current_path()/"other.orion-session").u8string();check(rejectsReadback(changedIdentity),"Recovery readback rejects altered source identity");
 std::array<uint64_t,recoverySlots> stamps{};stamps[0]=100;check(chooseRecoverySlot(stamps)==1,"Recovery uses empty slot");stamps.fill(100);stamps[7]=30;check(chooseRecoverySlot(stamps)==7,"Recovery rotates oldest");std::array<bool,recoverySlots> eligible{};eligible[3]=true;eligible[4]=true;stamps[3]=90;stamps[4]=80;check(chooseProtectedRecoverySlot(stamps,eligible)==4,"Protected recovery skips damaged oldest slot");eligible.fill(false);check(!chooseProtectedRecoverySlot(stamps,eligible),"No overwrite when all recovery slots protected");
 check(recoverySignature("abc","def")==recoverySignature("abc","def")&&recoverySignature("abc","def")!=recoverySignature("abc","deg"),"Recovery unchanged-state detection");
 bool rejected=false;recovery.rack.clips[0].path="../recording.wav";try{std::ostringstream bad;writeRecovery(bad,recovery);}catch(...){rejected=true;}check(rejected,"Relative recovery reference rejected");
 std::cout<<"Local recovery snapshot format, bounded rotation and unchanged-state detection passed\n";
 {
 RecordingJournal j;j.id="1234567890abcdef1234567890abcdef";j.date="2026-12-11";j.rate=48000;j.frames=4;auto dir=std::filesystem::current_path();j.streams.push_back({0,false,(dir/partialName(j.id,0,false)).u8string(),(dir/"take.wav").u8string()});std::ostringstream o;writeRecordingJournal(o,j);std::istringstream in(o.str());check(readRecordingJournal(in).streams[0].partial==j.streams[0].partial,"Recording journal roundtrip");
 std::ostringstream original;std::string raw(24,'x');std::istringstream data(std::string(44,'\0')+raw);salvageWave(data,original,{44,4,48000});auto bytes=original.str();bytes.resize(44+19);for(int i=4;i<8;i++)bytes[i]=0;for(int i=40;i<44;i++)bytes[i]=0;
 std::istringstream broken(bytes);auto info=inspectInterruptedWave(broken,bytes.size(),48000,4);check(info.frames==3&&info.offset==44,"Recover complete frames with stale header");std::ostringstream recovered;salvageWave(broken,recovered,info);check(recovered.str().size()==62&&recovered.str().substr(44)==std::string(18,'x'),"Recovered WAV payload exact");
 std::ostringstream ext;ext.write("RIFF",4);putU32(ext,0);ext.write("WAVEfmt ",8);putU32(ext,40);putU16(ext,0xfffe);putU16(ext,2);putU32(ext,48000);putU32(ext,288000);putU16(ext,6);putU16(ext,24);putU16(ext,22);putU16(ext,24);putU32(ext,3);const unsigned char guid[]={1,0,0,0,0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};ext.write(reinterpret_cast<const char*>(guid),16);ext.write("data",4);putU32(ext,0);ext.write(raw.data(),raw.size());std::istringstream extended(ext.str());auto extInfo=inspectInterruptedWave(extended,ext.str().size(),48000,4);check(extInfo.offset==68&&extInfo.frames==4,"Extensible stereo PCM salvage");
 bool reject=false;try{std::istringstream wrong(bytes);inspectInterruptedWave(wrong,bytes.size(),44100,4);}catch(...){reject=true;}check(reject,"Recovery rate mismatch");auto finalized=original.str();std::istringstream finalStream(finalized);auto finalInfo=inspectInterruptedWave(finalStream,finalized.size(),48000,4,true);check(finalInfo.frames==4&&finalInfo.offset==44,"Strict finalized destination accepted");
 auto strictReject=[&](const std::string& value,uint64_t expected){try{std::istringstream in(value);inspectInterruptedWave(in,value.size(),48000,expected,true);return false;}catch(...){return true;}};
 check(strictReject(bytes,4),"Stale header rejected for finalized candidate");
 RecordingJournal direct=j;direct.direct=true;direct.channels=1;direct.frames=directRecordingFrameLimit(1);direct.streams[0].partial=direct.streams[0].finalPath;std::ostringstream directBytes;writeRecordingJournal(directBytes,direct);std::istringstream directIn(directBytes.str());auto directRestored=readRecordingJournal(directIn);check(directRestored.direct&&directRestored.channels==1&&directRestored.frames==direct.frames,"Version two direct mono journal roundtrip");
 check(directRecordingFrameLimit(2)>uint64_t(192000)*600&&directRecordingFrameLimit(0)==0,"Direct capture limit supports long recordings and rejects unsupported channels");
 std::istringstream monoData(std::string(44,'\0')+std::string(9,'m'));std::ostringstream mono;salvageWave(monoData,mono,{44,3,48000,1});auto monoBytes=mono.str();check(monoBytes.size()==54&&monoBytes.substr(44,9)==std::string(9,'m')&&monoBytes.back()==0,"Mono PCM recovery writes required RIFF pad");
 std::istringstream monoIn(monoBytes);auto monoInfo=inspectInterruptedWave(monoIn,monoBytes.size(),48000,direct.frames,false,1,true);check(monoInfo.frames==3&&monoInfo.channels==1,"Final mono capture excludes pad byte");
 monoBytes.resize(51);for(int i=4;i<8;i++)monoBytes[i]=0;for(int i=40;i<44;i++)monoBytes[i]=0;std::istringstream shortMono(monoBytes);auto shortInfo=inspectInterruptedWave(shortMono,monoBytes.size(),48000,direct.frames,false,1,true);check(shortInfo.frames==2,"Interrupted mono capture salvages complete frames only");
 bool invalidDirect=false;try{auto wrongDirect=direct;wrongDirect.channels=3;validateRecordingJournal(wrongDirect);}catch(...){invalidDirect=true;}check(invalidDirect,"Unsupported direct capture channel count rejected");
check(strictReject(finalized,3),"Unrelated length rejected for finalized candidate");check(strictReject(finalized+std::string(6,'x'),4),"Trailing bytes outside declared RIFF rejected");
 auto invalid=j;invalid.streams[0].partial=(dir/"other.wav").u8string();reject=false;try{validateRecordingJournal(invalid);}catch(...){reject=true;}check(reject,"Journal staging path validation");
 std::cout<<"Interrupted recording journal, stale WAV header salvage and complete frame recovery passed\n";
 }
 }
 }
 AudioData printData;printData.left.resize(6);printData.right.resize(6);PrintProgress printing;printing.skip=3;float pL[]={0,.1f,.2f,.3f},pR[]={0,-.1f,-.2f,-.3f};
 printing.capture(printData,pL,pR,4,0);check(printing.written==1&&!printing.ready,"Print latency skip");
 float qL[]={.4f,.5f,.6f,.7f},qR[]={-.4f,-.5f,-.6f,-.7f};printing.capture(printData,qL,qR,4,4);printing.capture(printData,pL,pR,4,8);
 check(printing.ready&&!printing.failed&&printing.written==6&&printData.left[0]==.3f&&printData.left[4]==.7f&&printData.right[4]==-.7f&&printData.left[5]==0,"Print boundary and block continuity");
 PrintProgress overs;float hot[]={1.1f};overs.capture(printData,hot,hot,1,0);check(overs.failed&&!overs.ready,"Print overload rejection");
 PrintProgress gap;gap.capture(printData,pL,pR,4,1);check(gap.failed,"Print missing frame rejection");
 auto studio=rack;studio.channels[0].committed=true;studio.clips[0].take=true;studio.plugins.push_back({0,3,"mic-model","state"});studio.plugins.push_back({0,4,"compressor","state"});studio.plugins.push_back({0,5,"tape","state"});studio.plugins.push_back({0,6,"extra recording FX","state"});
 auto recalledStudio=readRack(writeRack(studio));check(recalledStudio.channels[0].committed&&recalledStudio.clips[0].take&&recalledStudio.plugins.back().slot==6&&recalledStudio.session.notes.size()==rack.session.notes.size(),"Recording chain and committed source persistence");
 auto badStudio=studio;badStudio.clips.clear();rejectRack(badStudio);badStudio=studio;badStudio.clips.push_back(badStudio.clips[0]);rejectRack(badStudio);badStudio=studio;badStudio.plugins.back().slot=10;rejectRack(badStudio);badStudio=studio;badStudio.plugins.back().track=-1;rejectRack(badStudio);
 auto archived=studio;archived.channels[0].committed=false;auto archivedRoundtrip=readRack(writeRack(archived));check(!archivedRoundtrip.channels[0].committed&&archivedRoundtrip.clips[0].take,"Archived take persistence");
 auto studioPackage=pkg;studioPackage.rack=studio;studioPackage.rack.clips[0].path=assetName(0);std::ostringstream studioOut;writePackage(studioOut,studioPackage);std::istringstream studioIn(studioOut.str());check(readPackage(studioIn).rack.channels[0].committed,"Committed package recall");
 std::cout<<"Recording print latency, overload rejection, recording insert slots and source/take persistence passed\n";
 LayerSettings kitA,kitB;kitA.low=60;kitA.high=60;kitB.low=60;kitB.high=60;kitB.transpose=-24;kitB.gain=.5f;kitB.invert=true;kitB.velocityLow=80;
 MidiTimeline drumA,drumB;drumA.load(stemTest,0,48000,kitA);drumB.load(stemTest,0,48000,kitB);std::vector<std::pair<MidiEvent,int>> ea,eb;drumA.block(48000,[&](const MidiEvent& e,int n){ea.emplace_back(e,n);});drumB.block(48000,[&](const MidiEvent& e,int n){eb.emplace_back(e,n);});
 check(ea.size()==2&&eb.size()==2&&ea[0].second==eb[0].second&&ea[1].second==eb[1].second&&ea[0].first.data1==60&&eb[0].first.data1==36,"Layer MIDI timing and mapping");
 kitB.velocityLow=100;drumB.load(stemTest,0,48000,kitB);check(drumB.size()==0,"Velocity split");kitB.velocityLow=80;
 std::array<float,4> sourceL{.4f,0,.2f,0},sourceR{.2f,0,.1f,0},sumL{},sumR{};sumLayer(kitA,sourceL.data(),sourceR.data(),sumL.data(),sumR.data(),4);sumLayer(kitB,sourceL.data(),sourceR.data(),sumL.data(),sumR.data(),4);check(std::abs(sumL[0]-.2f)<.00001f&&std::abs(sumR[0]-.1f)<.00001f,"Layer gain and polarity");
 kitB.mute=true;sumLayer(kitB,sourceL.data(),sourceR.data(),sumL.data(),sumR.data(),4);check(std::abs(sumL[0]-.2f)<.00001f,"Layer mute");
 auto delays=layerDelays({0,9,3,200},{true,true,true,false},maxCompensation);check(delays[0]==9&&delays[1]==0&&delays[2]==6&&delays[3]==0,"Parallel layer delay");
 StereoDelay layer0,layer2;layer0.prepare(delays[0]);layer2.prepare(delays[2]);std::array<float,16> x0{},y0{},x2{},y2{};x0[0]=y0[0]=1;x2[3]=y2[3]=1;layer0.process(x0.data(),y0.data(),16);layer2.process(x2.data(),y2.data(),16);check(x0[9]==1&&x2[9]==1&&x0[0]==0&&x2[3]==0,"Parallel layer alignment");
 auto layeredStudio=studio;layeredStudio.channels[0].layers[1]=kitB;layeredStudio.plugins.push_back({0,7,"Layer two","state"});auto recallLayered=readRack(writeRack(layeredStudio));check(recallLayered.channels[0].layers[1].transpose==-24&&recallLayered.channels[0].layers[1].mute&&recallLayered.channels[0].layers[1].invert&&recallLayered.plugins.back().slot==7,"Layer rack recall");
 auto invalidLayer=layeredStudio;invalidLayer.channels[0].layers[1].low=100;rejectRack(invalidLayer);check(oldRack.channels[0].layers[0].gain==1&&oldRack.channels[0].layers[0].high==127,"Legacy layer defaults");
 std::cout<<"Parallel instrument layer MIDI mapping, velocity split, polarity, latency and rack recall passed\n";
 auto outputs=defaultOutputs();check(outputTarget(outputs[0],1)==1&&outputTarget(outputs[1],1)==-1,"Default output routing");
 outputs[1]={1,.5f,-1,true};validateOutput(outputs[1],2);
 LayerSettings neutral;std::array<float,4> micL{.4f,0,.2f,0},micR{.3f,0,.1f,0},destL{},destR{};
 sumOutput(outputs[1],neutral,micL.data(),micR.data(),destL.data(),destR.data(),4);
 check(std::abs(destL[0]+.2f*std::sqrt(2.f))<.00001f&&destR[0]==0,"Independent microphone trim, pan and polarity");
 auto outputRack=layeredStudio;outputRack.channels[0].outputs[1]=outputs;auto outputRecall=readRack(writeRack(outputRack));
 check(outputRecall.channels[0].outputs[1][1].target==1&&outputRecall.channels[0].outputs[1][1].invert&&outputRecall.channels[0].outputs[1][1].gain==.5f,"Microphone route persistence");
 auto badOutput=outputRack;badOutput.channels[0].outputs[1][1].target=2;rejectRack(badOutput);
 check(oldRack.channels[0].outputs[0][0].target==-2&&oldRack.channels[0].outputs[0][1].target==-1,"Legacy output defaults");
 // Simulate two separate microphones from one source, routed to different recording strips.
 StereoDelay early,late;early.prepare(12);late.prepare(5);std::array<float,24> earlyL{},earlyR{},lateL{},lateR{},kickL{},kickR{},roomL{},roomR{};
 earlyL[0]=earlyR[0]=1;lateL[7]=lateR[7]=.5f;early.process(earlyL.data(),earlyR.data(),24);late.process(lateL.data(),lateR.data(),24);
 sumOutput({0,1,0,false},neutral,earlyL.data(),earlyR.data(),kickL.data(),kickR.data(),24);
 sumOutput({1,1,0,false},neutral,lateL.data(),lateR.data(),roomL.data(),roomR.data(),24);
 check(kickL[12]==1&&roomL[12]==.5f&&kickL[7]==0&&roomL[7]==0,"Independent output destinations and alignment");
 std::cout<<"Instrument microphone output routing, gain, polarity, alignment and rack recall passed\n";
 Performer human;human.enabled=true;human.seed=1234;human.groove=10;human.timing=4;human.offset=3;human.swing=12;
 auto exact=performNote(Performer{},1977,0,5,2,60,90,48000,120,32);check(exact.start==30000&&exact.end==42000&&exact.velocity==90,"Disabled performer legacy timing");
 auto played=performNote(human,1977,0,5,2,60,90,48000,120,32),again=performNote(human,1977,0,5,2,60,90,48000,120,32);
 check(played.start==again.start&&played.end==again.end&&played.velocity==again.velocity&&played.start!=exact.start,"Reproducible performance");
 auto different=human;different.seed=9876;bool varies=false;for(int step=1;step<16;step++){auto a=performNote(human,1977,0,step,1,60,90,48000,120,32),b=performNote(different,1977,0,step,1,60,90,48000,120,32);varies|=a.start!=b.start||a.velocity!=b.velocity;}check(varies,"New interpretation seed");
 Performer ensembleOnly=human;ensembleOnly.timing=0;ensembleOnly.offset=0;ensembleOnly.swing=0;auto m1=performNote(ensembleOnly,1977,0,7,1,60,90,48000,120,32),m2=performNote(ensembleOnly,1977,1,7,1,36,90,48000,120,32);check(m1.start==m2.start,"Shared ensemble beat displacement");
 auto chord=performNote(human,1977,0,5,2,72,90,48000,120,32);check(chord.start==played.start,"Coherent chord timing");
 auto lastNote=performNote(human,1977,0,31,128,60,127,48000,120,32);check(lastNote.end<=192000&&lastNote.end>lastNote.start&&lastNote.velocity<=127,"Performance bounds");
 MidiTimeline humanA,humanB;humanA.load(stemTest,0,48000,kitA,human,1977);auto lower=kitB;lower.velocityLow=1;lower.mute=false;humanB.load(stemTest,0,48000,lower,human,1977);std::vector<std::pair<MidiEvent,int>> ha,hb;humanA.block(48000,[&](const MidiEvent& e,int n){ha.emplace_back(e,n);});humanB.block(48000,[&](const MidiEvent& e,int n){hb.emplace_back(e,n);});check(ha.size()==hb.size()&&ha.size()==2&&ha[0].second==hb[0].second&&ha[1].second==hb[1].second&&ha[0].first.data2==hb[0].first.data2,"Layered performance synchronization");
 auto performerRack=outputRack;performerRack.channels[0].performer=human;performerRack.ensemble=54321;auto performerRecall=readRack(writeRack(performerRack));check(performerRecall.ensemble==54321&&performerRecall.channels[0].performer.enabled&&performerRecall.channels[0].performer.seed==1234&&performerRecall.channels[0].performer.swing==12,"Performer recall");auto invalidPerformer=performerRack;invalidPerformer.channels[0].performer.timing=100;rejectRack(invalidPerformer);check(!oldRack.channels[0].performer.enabled,"Legacy performance disabled");
 std::cout<<"Reproducible performer, shared ensemble timing, layer coherence and rack recall passed\n";
 Sidechain detector{1,.5f};validateSidechain(detector,2,0);
 std::array<int,16> recordingLatency{},mixLatency{};recordingLatency[0]=3;recordingLatency[1]=11;mixLatency[0]=7;mixLatency[1]=2;
 auto mt=planMixTiming(2,recordingLatency,mixLatency,4);check(mt.boundary==11&&mt.pre[0]==8&&mt.pre[1]==0&&mt.final.maximum==18&&mt.final.total()==22&&mt.final.channelDelay[1]==5&&mt.final.instrument[0]==3,"Aligned recording and mix timing");
 StereoDelay targetPre,keyPre,keyUpstream;targetPre.prepare(mt.pre[0]);keyPre.prepare(mt.pre[1]);keyUpstream.prepare(7);
 std::array<float,32> mainL{},mainR{},keyL{},keyR{},detL{},detR{};
 mainL[3]=mainR[3]=.25f;keyL[11]=.8f;keyR[11]=.4f;
 targetPre.process(mainL.data(),mainR.data(),32);keyPre.process(keyL.data(),keyR.data(),32);
 copySidechain(detector,2,keyL.data(),keyR.data(),detL.data(),detR.data(),32);
 check(mainL[11]==.25f&&std::abs(detL[11]-.4f)<1e-6&&std::abs(detR[11]-.2f)<1e-6,"Isolated aligned stereo detector");
 keyUpstream.process(detL.data(),detR.data(),32);check(std::abs(detL[18]-.4f)<1e-6&&detL[11]==0&&mainL[11]==.25f,"Detector upstream insert alignment");
 copySidechain(detector,1,keyL.data(),keyR.data(),detL.data(),detR.data(),32);check(std::abs(detL[11]-.3f)<1e-6&&detR[11]==0,"Mono detector downmix");
 copySidechain(detector,2,nullptr,nullptr,detL.data(),detR.data(),32);check(detL[11]==0&&detR[11]==0,"Unassigned detector silent");
 auto keyRack=performerRack;keyRack.channels[0].sidechains[1]=detector;auto keyRecall=readRack(writeRack(keyRack));check(keyRecall.channels[0].sidechains[1].source==1&&keyRecall.channels[0].sidechains[1].gain==.5f&&oldRack.channels[0].sidechains[0].source==-1,"Sidechain recall and legacy defaults");auto badKey=keyRack;badKey.channels[0].sidechains[1].source=0;rejectRack(badKey);
 // Reciprocal detectors are safe: both read immutable pre-mix signals, never each other's effect output.
 keyRack.channels[1].sidechains[0]={0,1};check(readRack(writeRack(keyRack)).channels[1].sidechains[0].source==0,"Reciprocal immutable detector routes");
 std::cout<<"External sidechain timing, isolated stereo/mono keys, reciprocal routing and rack recall passed\n";
 MasterSettings transparent;StereoMeter pre,post;
 std::array<float,4> masterL{.5f,-.5f,1.25f,0},masterR{-.25f,.25f,-1.25f,0};
 trimMaster(masterL.data(),masterR.data(),4,1,pre);finishMaster(masterL.data(),masterR.data(),4,transparent,post);
 check(masterL[0]==.5f&&masterL[2]==1.25f&&post.clip&&post.peak==1.25f,"Transparent master preserves floating headroom and flags overload");
 auto recordedL=masterL,recordedR=masterR;monitorMaster(masterL.data(),masterR.data(),4,.5f,true,false,false);check(std::abs(masterL[0]-.0625f)<1e-6&&masterL[0]==masterR[0]&&recordedL[0]==.5f,"Independent mono monitor");
 monitorMaster(masterL.data(),masterR.data(),4,1,false,false,true);check(masterL[0]==0&&recordedL[0]==.5f,"Monitor mute independent of recorded signal");
 auto legacyMaster=transparent;legacyMaster.legacySaturation=true;finishMaster(recordedL.data(),recordedR.data(),4,legacyMaster,post);check(std::abs(recordedL[0]-std::tanh(.5f))<1e-6&&!post.clip,"Optional legacyMaster saturation");
 auto gt=planGroups({0,5,12,2});check(gt.maximum==12&&gt.delay[0]==12&&gt.delay[1]==7&&gt.delay[2]==0&&gt.delay[3]==10,"Group latency plan");
 StereoDelay directD,busD;directD.prepare(gt.maximum);busD.prepare(gt.delay[1]);std::array<float,24> directL{},directR{},groupL{},groupR{};directL[0]=directR[0]=.4f;groupL[5]=groupR[5]=.5f;directD.process(directL.data(),directR.data(),24);busD.process(groupL.data(),groupR.data(),24);sumGroup({"Drums",.5f,false},groupL.data(),groupR.data(),directL.data(),directR.data(),24);check(std::abs(directL[12]-.65f)<1e-6&&directL[5]==0,"Group and direct path alignment");sumGroup({"Muted",1,true},groupL.data(),groupR.data(),directL.data(),directR.data(),24);check(std::abs(directL[12]-.65f)<1e-6,"Group mute");
 auto grouped=keyRack;grouped.channels[0].group=1;grouped.groups[1]={"Guitars",.8f,false};grouped.mastering={.5f,1.2f,false};grouped.plugins.push_back({-3,1,"group fx","state"});auto groupedRecall=readRack(writeRack(grouped));check(groupedRecall.channels[0].group==1&&groupedRecall.groups[1].name=="Guitars"&&groupedRecall.mastering.input==.5f&&groupedRecall.mastering.output==1.2f&&!groupedRecall.mastering.legacySaturation&&groupedRecall.plugins.back().track==-3,"Group and mastering state recall");
 auto invalidGroup=grouped;invalidGroup.channels[0].group=4;rejectRack(invalidGroup);check(oldRack.mastering.legacySaturation&&oldRack.channels[0].group==-1,"Legacy master behaviour and direct routing");
 std::cout<<"Transparent mastering, independent monitoring, group timing and rack recall passed\n";
 PrintSelection armed;armed.tracks[0]=armed.tracks[1]=true;std::array<bool,16> takeStates{};std::array<std::array<bool,16>,16> micRoutes{};micRoutes[0][1]=true;
 check(validatePrintSelection(armed,takeStates,micRoutes,2,48000,0,0,0)==768000,"Multitrack memory preflight");
 auto rejectSelection=[&](PrintSelection sel,std::array<bool,16> states,uint64_t frames,size_t retained,size_t clips,size_t replaced){bool rejected=false;try{validatePrintSelection(sel,states,micRoutes,2,frames,retained,clips,replaced);}catch(...){rejected=true;}check(rejected,"Invalid multitrack selection accepted");};
 auto sourceOnly=armed;sourceOnly.tracks[1]=false;rejectSelection(sourceOnly,takeStates,48000,0,0,0);
 takeStates[1]=true;check(validatePrintSelection(sourceOnly,takeStates,micRoutes,2,48000,0,0,0)==384000,"Already committed destination allowed");rejectSelection(armed,takeStates,48000,0,0,0);takeStates[1]=false;
 rejectSelection(armed,takeStates,48000,clipMemoryLimit,0,0);rejectSelection(armed,takeStates,48000,0,clipLimit,1);
 check(validatePrintSelection(armed,takeStates,micRoutes,2,48000,0,clipLimit,2)==768000,"Replacing takes preserves clip count");
 AudioData takeA,takeB;takeA.left.resize(6);takeA.right.resize(6);takeB.left.resize(6);takeB.right.resize(6);PrintProgress takeProgressA,takeProgressB;takeProgressA.skip=2;takeProgressB.skip=5;
 for(int pos=0;pos<16;pos+=4){float a[4]{},b[4]{};for(int k=0;k<4;k++){if(pos+k==2)a[k]=.75f;if(pos+k==5)b[k]=.5f;}takeProgressA.capture(takeA,a,a,4,pos);takeProgressB.capture(takeB,b,b,4,pos);}
 check(takeProgressA.ready&&takeProgressB.ready&&!takeProgressA.failed&&!takeProgressB.failed&&takeA.left[0]==.75f&&takeB.left[0]==.5f&&takeA.left.size()==takeB.left.size(),"Multitrack shared time origin with unequal plugin latency");
 check(validateParallelPrint(768000,0,true)==1536000,"Dry/wet memory doubles");
 bool dryBudgetRejected=false;try{validateParallelPrint(clipMemoryLimit/2+1,0,true);}catch(...){dryBudgetRejected=true;}check(dryBudgetRejected,"Dry memory bound");
 bool linkedReampRejected=false;try{validateReampRoute(1,2,micRoutes);}catch(...){linkedReampRejected=true;}check(linkedReampRejected,"Linked reamp rejection");
 validateReampRoute(0,1,{});
 float replayL[4]{},replayR[4]{};copyReampBlock(takeA,replayL,replayR,4,0);check(replayL[0]==.75f&&replayR[0]==.75f,"Reamp source exact stereo copy");
 copyReampBlock(takeA,replayL,replayR,4,5);check(replayL[1]==0&&replayR[3]==0,"Reamp zero padding");
 auto batchRack=grouped;batchRack.channels[0].committed=true;batchRack.channels[1].committed=true;auto micTake=batchRack.clips[0];micTake.track=1;micTake.take=true;micTake.path="second-take.wav";batchRack.clips.push_back(micTake);auto batchRecall=readRack(writeRack(batchRack));check(batchRecall.channels[0].committed&&batchRecall.channels[1].committed&&batchRecall.clips.size()==2,"Multitrack committed rack recall");
 std::cout<<"Multitrack recording selection, source dependencies, shared timing and take recall passed\n";
 {
 auto archive=batchRack;auto alt=archive.clips[0];alt.path="alternate.wav";alt.active=false;alt.rating=4;alt.comment="Second interpretation";alt.date="2026-12-11";archive.clips.push_back(alt);auto recall=readRack(writeRack(archive));check(recall.clips.size()==3&&!recall.clips.back().active&&recall.clips.back().rating==4&&recall.clips.back().comment==alt.comment,"Archived take recall");
 auto invalid=archive;invalid.clips.back().active=true;rejectRack(invalid);
 AudioData a,b;a.rate=b.rate=8000;a.left.assign(80,.2f);a.right=a.left;b.left.assign(80,.8f);b.right=b.left;auto comp=compPassage(a,b,.002,.008,.001);check(comp.left[0]==.2f&&comp.left[16]==.2f&&comp.left[40]==.8f&&comp.left[63]==.2f&&comp.left[79]==.2f&&a.left[40]==.2f&&b.left[40]==.8f,"Non-destructive passage comp and boundary fades");
 bool rejected=false;try{compPassage(a,b,0,.01,.006);}catch(...){rejected=true;}check(rejected,"Invalid comp crossfade rejection");
 std::cout<<"Take archive metadata, active selection validation and passage comp crossfades passed\n";
 {
 auto documented=archive;documented.log.title="Studio test";documented.log.artist="Ensemble";documented.log.stage=3;documented.log.checks=15;documented.log.notes="Room notes\nSecond line";documented.log.entries.push_back({"2026-12-11","First take"});auto recall=readRack(writeRack(documented));check(recall.log.title=="Studio test"&&recall.log.notes==documented.log.notes&&recall.log.entries[0].text=="First take"&&recall.log.checks==15&&oldRack.log.entries.empty(),"Session log persistence");
 auto setup=studioTemplate(documented);check(setup.clips.empty()&&setup.session.notes.empty()&&!setup.channels[0].committed&&setup.log.title.empty()&&setup.plugins.size()==documented.plugins.size(),"Template strips project recordings and notes");
 auto current=studioTemplate(grouped);current.session=grouped.session;current.log.title="New work";auto applied=applyStudioTemplate(setup,current);check(sessionText(applied.session)==sessionText(current.session)&&applied.log.title=="New work"&&applied.clips.empty(),"Template apply retains composition and log");
 bool blocked=false;try{applyStudioTemplate(setup,documented);}catch(...){blocked=true;}check(blocked,"Template cannot overwrite takes");
 check(recordingSheet(documented).find("First take")!=std::string::npos,"Recording sheet includes log");documented.log.stage=7;rejectRack(documented);
 std::cout<<"Session log, recording sheet and protected studio template recall passed\n";
 {
 auto hw=grouped;hw.hardware={true,false,0,7,1};hw.channels[0].midiChannel=2;auto restored=readRack(writeRack(hw));check(restored.hardware.clock&&restored.hardware.cc==7&&restored.channels[0].midiChannel==2&&!oldRack.hardware.clock,"Hardware routing persistence");
 {uint64_t period=0;for(int i=0;i<12;i++)period=clockPeriodEstimate(period,20833);check(std::abs(observedClockBpm(1000000,990000,period,12)-120)<.01,"Incoming clock estimate");check(observedClockBpm(2000000,990000,period,12)==0&&observedClockBpm(1000000,990000,period,2)==0,"Stale or insufficient clock pulses");check(clockPeriodEstimate(period,1000000)==0,"Clock gap resets estimate");using HC=HardwareCaptureStatus;check(hardwareCaptureStatus(true,true,true,false,true)==HC::Ready&&hardwareCaptureStatus(false,true,true,false,true)==HC::NoPhysicalReturn&&hardwareCaptureStatus(true,true,true,true,true)==HC::ExternalTransport&&hardwareCaptureStatus(true,false,true,false,true)==HC::NoOutput&&hardwareCaptureStatus(true,true,false,false,true)==HC::NoSequence&&hardwareCaptureStatus(true,true,true,false,false)==HC::Busy,"Hardware capture preflight gates");}
 std::array<int,16> routes{};std::array<Performer,16> perf{};routes[0]=2;auto events=hardwareEvents(hw.session,48000,routes,perf,1977,true);int clocks=0,notes=0;for(auto& e:events){if(e.status==0xf8)++clocks;if(e.status==0x91)++notes;}
 check(events.front().status==0xfa&&events.back().status==0xfc&&clocks==hw.session.bars*96&&notes>0,"MIDI clock and external channel events");
 routes[1]=2;bool duplicate=false;try{hardwareEvents(hw.session,48000,routes,perf,1977,true);}catch(...){duplicate=true;}check(duplicate,"Duplicate output channel rejection");auto loop=hw;loop.hardware.transport=true;rejectRack(loop);hw.hardware.cc=128;rejectRack(hw);
 std::cout<<"External MIDI scheduling, clock, routing and persistence passed\n";
 {
 AudioHealth health;health.timing(500,480,48000);health.timing(11000,480,48000);health.miss(480);check(health.callbacks==2&&health.overBudget==1&&health.worstMicros==11000&&health.missedFrames==480,"Audio health counters");health.reset();check(health.callbacks==0&&health.worstMicros==0,"Audio health reset");
 auto synced=batchRack;synced.clips[0].batch=synced.clips[1].batch="batch-01";validateRack(synced);auto split=synced;split.channels[1].committed=false;rejectRack(split);split=synced;split.channels[1].committed=false;split.clips[1].active=false;rejectRack(split);
 validateTakeTiming(synced.clips,120,4,120,4);bool blocked=false;try{validateTakeTiming(synced.clips,120,4,125,4);}catch(...){blocked=true;}check(blocked,"Take timing protection");validateTakeTiming({},120,4,125,8);
 std::cout<<"Audio diagnostics, synchronized take integrity and fixed take timing passed\n";
 {
 auto data=std::make_shared<AudioData>();data->rate=8000;data->left.assign(800,.2f);data->right=data->left;
 AudioClip cached;cached.spec.take=true;cached.spec.active=false;cached.spec.length=.1;cached.audio=data;cached.validateSource();check(cached.residentBytes()==6400,"Resident audio accounting");cached.archive();check(!cached.resident()&&cached.residentBytes()==0&&cached.diskFrames==800,"Archive unload retains metadata");
 float l[4]{},r[4]{};cached.mix(l,r,4,0,8000,120);check(l[0]==0&&r[0]==0,"Disk-only take not read in audio callback");
 auto wrong=std::make_shared<AudioData>(*data);wrong->rate=16000;bool bad=false;try{cached.hydrate(wrong);}catch(...){bad=true;}check(bad&&!cached.resident(),"Changed archive rejected before activation");
 cached.hydrate(data);cached.spec.active=true;cached.validateSource();cached.mix(l,r,4,0,8000,120);check(l[0]==.2f&&cached.residentBytes()==6400,"Archived take reload");
 auto many=studioTemplate(grouped);for(int i=0;i<100;i++){ClipSpec x;x.track=0;x.path="archive-"+std::to_string(i)+".wav";x.take=true;x.active=false;many.clips.push_back(x);}check(readRack(writeRack(many)).clips.size()==100,"Expanded archive metadata capacity");
 std::cout<<"Disk-only take metadata, bounded reload, changed source rejection and expanded archives passed\n";
 {
 StereoReadAhead ring(8,10);float a[]={0,1,2,3,4,5,6,7},b[8]{};check(ring.write(a,a,8)==8&&ring.free()==0,"Read-ahead bounded capacity");float x,y;check(ring.read(17,x,y)&&x==7&&!ring.read(18,x,y),"Read-ahead absolute range");ring.consumeBefore(15);check(ring.free()==5&&ring.write(a,a,5)==5&&ring.read(19,x,y)&&x==1&&!ring.read(14,x,y),"Read-ahead ring wrap");float bulkL[8]{},bulkR[8]{};check(ring.readBlock(15,bulkL,bulkR,8),"Bulk wrapped ring read");for(int k=0;k<8;++k){float x,y;check(ring.read(15+k,x,y)&&x==bulkL[k]&&y==bulkR[k],"Bulk and individual ring reads match");}check(!ring.readBlock(14,bulkL,bulkR,8)&&!ring.readBlock(16,bulkL,bulkR,8)&&ring.free()==0,"Incomplete bulk read rejected without consuming data");
 StereoReadAhead src(32,0);float v[16];for(int i=0;i<16;i++)v[i]=float(i)/16;src.write(v,v,16);ClipSpec sp;sp.length=.001;sp.offset=.00025;float l[16]{},r[16]{};check(mixReadAhead(sp,src,16,8000,l,r,8,0,8000,120)&&l[0]==.125f&&l[7]==.5625f,"Streamed offset and sample alignment");
 StereoReadAhead shortCache(8,0);shortCache.write(v,v,2);sp.offset=0;std::fill_n(l,16,.25f);std::fill_n(r,16,-.25f);check(!mixReadAhead(sp,shortCache,16,8000,l,r,8,0,8000,120),"Stream underrun signaled");check(std::all_of(l,l+16,[](float x){return x==.25f;})&&std::all_of(r,r+16,[](float x){return x==-.25f;})&&shortCache.contains(0,2),"Underrun does not modify destination or consume cache");
 StereoReadAhead resample(32,0);resample.write(v,v,16);std::fill_n(l,16,0.f);std::fill_n(r,16,0.f);check(mixReadAhead(sp,resample,16,8000,l,r,16,0,16000,120)&&std::abs(l[1]-.03125f)<1e-6f,"Stream interpolation");
 std::cout<<"Bounded disk read-ahead, wrap, offset, resampling and underrun tests passed\n";
 {
 StreamPrintProgress p;p.skip=2;p.total=6;StereoReadAhead q(8,0);float a[4]{.1f,.2f,.3f,.4f};auto sink=[&](const float* l,const float* r,size_t n){return q.free()>=n&&q.write(l,r,n)==n;};p.capture(a,a,4,0,sink);p.capture(a,a,4,4,sink);float x,y;check(p.ready&&!p.failed&&p.written==6&&q.read(0,x,y)&&x==.3f,"Streamed print latency and exact frame count");
 StreamPrintProgress gap;gap.total=4;gap.capture(a,a,2,1,sink);check(gap.failed,"Streamed print discontinuity rejection");StreamPrintProgress full;full.total=4;full.capture(a,a,4,0,sink);check(full.failed&&full.written==0,"Streamed print full queue rejection");StreamPrintProgress bad;bad.total=2;float loud[2]{.1f,1.1f};bad.capture(loud,loud,2,0,sink);check(bad.failed,"Streamed print overload rejection");
 PrintSelection big;big.tracks.fill(true);big.dry=true;std::array<bool,16> committed{};std::array<std::array<bool,16>,16> routes{};check(validateStreamPrint(big,committed,routes,16,48000*240,0)==32ull*(48000ull*240*6+4096),"Large dry/wet recording disk estimate");bool rejected=false;try{validateStreamPrint(big,committed,routes,16,48000*240,clipLimit-1);}catch(...){rejected=true;}check(rejected,"Streamed print archive capacity");
 std::cout<<"Streamed print alignment, queue backpressure, overload and disk capacity passed\n";
 }
 }
 }
 }
 }
 }
 }
 {
 BleedRoute spill{.2f,1,6000,0,0,false};validateBleed(spill,0,1,2);
 BleedPath path;path.prepare(spill,48000,true);
 std::array<float,128> srcL{},srcR{},dstL{},dstR{},scratchL{},scratchR{};srcL[0]=1;srcR[0]=.5f;
 path.add(srcL.data(),srcR.data(),dstL.data(),dstR.data(),scratchL.data(),scratchR.data(),128);
 check(dstL[47]==0&&dstL[48]>0&&std::abs(dstL[48]-2*dstR[48])<1e-6&&srcL[0]==1,"Bleed propagation delay and source isolation");
 float expected=dstL[48];path.clear();dstL.fill(0);dstR.fill(0);path.add(srcL.data(),srcR.data(),dstL.data(),dstR.data(),scratchL.data(),scratchR.data(),128);check(dstL[48]==expected,"Repeatable acoustic spill");
 auto inverted=spill;inverted.invert=true;path.prepare(inverted,48000,true);dstL.fill(0);dstR.fill(0);path.add(srcL.data(),srcR.data(),dstL.data(),dstR.data(),scratchL.data(),scratchR.data(),128);check(std::abs(dstL[48]+expected)<1e-6,"Spill polarity");
 path.prepare(spill,48000,false);dstL.fill(0);dstR.fill(0);path.add(srcL.data(),srcR.data(),dstL.data(),dstR.data(),scratchL.data(),scratchR.data(),128);check(dstL[48]==0,"Committed or disabled microphone path silent");
 // Reciprocal paths read only the direct signals, never each other's spill.
 BleedPath reverse;reverse.prepare(spill,48000,true);std::array<float,128> zero{},reverseL{},reverseR{};path.prepare(spill,48000,true);path.add(srcL.data(),srcR.data(),dstL.data(),dstR.data(),scratchL.data(),scratchR.data(),128);reverse.add(zero.data(),zero.data(),reverseL.data(),reverseR.data(),scratchL.data(),scratchR.data(),128);check(reverseL[96]==0&&dstL[48]>0,"No recursive spill");
 auto bleedRack=grouped;bleedRack.channels[1].bleed[0]=spill;bleedRack.channels[0].bleed[1]=inverted;auto restored=readRack(writeRack(bleedRack));check(restored.channels[1].bleed[0].gain==.2f&&restored.channels[1].bleed[0].delayMs==1&&restored.channels[0].bleed[1].invert&&oldRack.channels[0].bleed[1].gain==0,"Spill matrix persistence and legacy defaults");
 auto bad=bleedRack;bad.channels[0].bleed[0]=spill;rejectRack(bad);bad=bleedRack;bad.channels[1].bleed[0].highpass=7000;rejectRack(bad);
 std::cout<<"Acoustic bleed delay, polarity, isolation, reciprocal routing and rack recall passed\n";
 }
 {
 RoomSettings room;room.enabled=true;room.width=10;room.depth=6;room.spill=.2f;room.reflection=.4f;
 RoomPlacement source,target;source.sx=.2f;source.sy=.5f;target.mx=.5f;target.my=.5f;target.angle=180;target.directional=1;
 auto paths=roomRoutes(room,source,target,false);
 check(std::abs(paths[0].delayMs-3000./343.)<1e-4&&std::abs(paths[0].gain-.2f/3)<1e-6,"Room distance attenuation and propagation");
 check(paths[1].delayMs>paths[0].delayMs&&paths[1].gain>0&&paths[1].gain<paths[0].gain,"Wall reflection distance and attenuation");
 auto away=target;away.angle=0;check(roomRoutes(room,source,away,false)[0].gain<1e-6,"Directional rejection");
 auto isolated=source;isolated.isolation=20;check(std::abs(roomRoutes(room,isolated,target,false)[0].gain-paths[0].gain*.1f)<1e-6,"Room isolation attenuation");
 auto self=roomRoutes(room,source,target,true);check(self[0].gain==0&&self[1].gain>0,"Self reflections without duplicated direct signal");
 auto dry=room;dry.reflection=0;check(!hasRoomPath(roomRoutes(dry,source,target,true)),"No self path with reflections disabled");
 room.enabled=false;check(!hasRoomPath(roomRoutes(room,source,target,false)),"Room disabled");
 room.enabled=true;target.mic=false;check(!hasRoomPath(roomRoutes(room,source,target,false)),"Microphone isolation switch");target.mic=true;
 auto rr=grouped;rr.room=room;rr.channels[0].placement=source;rr.channels[1].placement=target;auto recalled=readRack(writeRack(rr));check(recalled.room.enabled&&recalled.room.width==10&&recalled.channels[0].placement.sx==.2f&&recalled.channels[1].placement.angle==180&&!oldRack.room.enabled,"Room persistence and backward migration");
 auto invalid=rr;invalid.room.width=30;rejectRack(invalid);invalid=rr;invalid.channels[0].placement.isolation=80;rejectRack(invalid);
 std::cout<<"Shared room geometry, propagation, directionality, isolation, reflections and recall passed\n";
 }
 {
 TapeSettings t;t.enabled=true;t.wow=0;t.flutter=0;validateTape(t);
 constexpr double sr=48000;constexpr int n=1024;
 TapeTrack a,b;a.prepare(sr,true);b.prepare(sr,true);std::array<float,n> al{},ar{},bl{},br{};std::array<double,n> delays{};
 for(int i=0;i<n;i++)delays[i]=tapeDelay(t,sr,i);
 al[0]=ar[0]=.5f;bl[0]=br[0]=.5f;
 a.process(al.data(),ar.data(),delays.data(),n,t,0,0);b.process(bl.data(),br.data(),delays.data(),n,t,1,0);
 check(al[tapeLatency(sr)]==.5f&&al[tapeLatency(sr)-1]==0&&al==bl,"Clean tape delay and track coherence");
 t.wow=.35f;t.flutter=.1f;a.clear();b.clear();for(int i=0;i<n;i++){delays[i]=tapeDelay(t,sr,i+40000);check(delays[i]>1&&delays[i]<tapeBufferSize(sr)-2,"Tape modulation bounded");al[i]=ar[i]=bl[i]=br[i]=float(std::sin(i*.1));}
 a.process(al.data(),ar.data(),delays.data(),n,t,0,40000);b.process(bl.data(),br.data(),delays.data(),n,t,1,40000);check(al==bl&&ar==br,"Shared tape modulation coherence");
 t.noise=true;a.clear();b.clear();al.fill(0);ar.fill(0);bl.fill(0);br.fill(0);a.process(al.data(),ar.data(),delays.data(),n,t,0,40000);b.process(bl.data(),br.data(),delays.data(),n,t,1,40000);check(al!=bl&&al!=ar&&std::abs(al[1])<.001f,"Independent tape noise");
 auto repeat=al;a.clear();al.fill(0);ar.fill(0);a.process(al.data(),ar.data(),delays.data(),n,t,0,40000);check(al==repeat,"Repeatable tape noise");
 al.fill(0);ar.fill(0);bl.fill(0);br.fill(0);bl[3]=br[3]=.8f;addTapeCrosstalk(al.data(),ar.data(),bl.data(),br.data(),n,.01f);check(std::abs(al[3]-.008f)<1e-6&&bl[3]==.8f,"Tape crosstalk does not change source");
 auto tr=grouped;t.crosstalk=true;t.seed=98765;tr.tape=t;auto recalled=readRack(writeRack(tr));check(recalled.tape.enabled&&recalled.tape.noise&&recalled.tape.crosstalk&&recalled.tape.seed==98765&&recalled.tape.wow==.35f&&!oldRack.tape.enabled,"Tape state persistence and legacy bypass");auto invalid=tr;invalid.tape.wow=5;rejectRack(invalid);
 std::cout<<"Shared tape transport, nominal delay, coherent modulation, independent noise, crosstalk and recall passed\n";
 {
 MicStrip mic;MicSettings off;mic.prepare(off,48000);float l[8]={.4f,.2f},r[8]={-.4f,.1f};mic.process(l,r,8);check(l[0]==.4f&&r[0]==-.4f&&l[1]==.2f,"Microphone bypass exact");
 check(std::abs(polarGain(1,180))<1e-6&&polarGain(2,180)<-.999f&&polarGain(0,180)==1,"Polar response and rear polarity");
 auto ms=micPreset(MicMS);mic.prepare(ms,48000);float a[8]={.5f},b[8]={.5f};mic.process(a,b,8);check(std::abs(a[0]-b[0])<1e-6&&a[0]>0,"Mid side center cancellation");
 auto mono=micPreset(MicMono);mic.prepare(mono,48000);float ml[8]={.4f},mr[8]={.1f};mic.process(ml,mr,8);check(ml[0]==mr[0]&&mic.correlation()>.99f,"Mono pickup and correlation");
 auto ab=micPreset(MicAB);ab.mic[1].delayMs=1;mic.prepare(ab,48000);std::array<float,64> al{},ar{};al[0]=ar[0]=.5f;mic.process(al.data(),ar.data(),64);check(al[0]>.4f&&ar[0]==0&&ar[48]>.4f,"Independent microphone delay");
 check(micCorrelation(1,1,-1)==-1&&micCorrelation(0,0,0)==0,"Phase meter bounds");
 auto mrack=grouped;mrack.channels[0].microphones=ab;mrack.channels[0].microphones.mic[1].invert=true;auto restored=readRack(writeRack(mrack));check(restored.channels[0].microphones.enabled&&restored.channels[0].microphones.technique==MicAB&&restored.channels[0].microphones.mic[1].invert&&!oldRack.channels[0].microphones.enabled,"Mic rack recall and migration");mrack.channels[0].microphones.mic[1].distance=0;rejectRack(mrack);
 std::cout<<"Microphone response, stereo decoding, delay, phase correlation and recall passed\n";
 {
 SoundcheckStrip strip;SoundcheckSettings cfg;strip.prepare(cfg,48000);float l[]={.5f,-.5f,.1f},r[]={.25f,-.25f,.2f};strip.preamp(l,r,3);check(l[0]==.5f&&r[0]==.25f&&strip.stages[0].peak==.5f,"Unity preamp bypass");
 check(std::abs(suggestedTrim(cfg,strip.stages[0]))<.1f,"Cut only recommendation");
 cfg.trimDb=12;strip.prepare(cfg,48000);strip.preamp(l,r,3);check(strip.overloaded()&&strip.stages[1].peak>1&&strip.stages[0].peak==.5f,"Preamp overload detection");
 check(suggestedTrim(cfg,strip.stages[0])<.1f,"Recommended trim from original input");
 strip.clear();check(!strip.overloaded()&&strip.stages[1].count==0,"Soundcheck reset");
 cfg.trimDb=0;strip.prepare(cfg,48000);std::array<float,480> a{},b{};for(int k=0;k<480;k++)a[k]=b[k]=float(std::sqrt(2.)*std::pow(10.,-18./20)*std::sin(k*6.28318530718*1000/48000));for(int k=0;k<100;k++)strip.inspect(0,a.data(),b.data(),480);check(std::abs(strip.stages[0].rmsDb()+18)<.05f&&std::abs(strip.stages[0].vuDb(-18))<.2f,"RMS and approximate VU reference");
 auto cal=grouped;cal.channels[0].calibration={-4,-20,-8,true};auto recall=readRack(writeRack(cal));check(recall.channels[0].calibration.trimDb==-4&&recall.channels[0].calibration.guard&&oldRack.channels[0].calibration.trimDb==0,"Soundcheck recall and legacy unity");cal.channels[0].calibration.trimDb=100;rejectRack(cal);
 std::cout<<"Recording trim, stage metering, reference calibration, overload and recall passed\n";
 }
 }
 }
 Session stress;stress.bars=1;stress.bpm=120;for(int j=0;j<16;j++){Sound t;t.mode=Helio;stress.tracks.push_back(t);for(int k=0;k<3;k++)stress.notes.push_back({j,0,16,48+k*7,90,0});}e->load(stress,48000);e->start();auto begin=std::chrono::steady_clock::now();for(int k=0;k<375;k++)e->process(l.data(),r.data(),256);double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();std::cout<<"48-voice 2-second render wall time "<<sec<<" s\nALL TESTS PASSED\n";
}

// Bounded deterministic stress fixtures. No JUCE, physical devices or real-time scheduling.
static void stressTest(){
 auto started=std::chrono::steady_clock::now();
 constexpr size_t streams=64,capacity=131072,frames=capacity*3+137;
 std::vector<std::unique_ptr<StereoReadAhead>> rings;
 for(size_t i=0;i<streams;i++)rings.push_back(std::make_unique<StereoReadAhead>(capacity,1000000000ull+i*17));
 std::array<float,4096> inL{},inR{},outL{},outR{};
 auto sample=[](size_t stream,uint64_t f){return float(int((f+stream*31)%65521)-32760)/32768.f;};
 // Alternate producer and consumer blocks. Every cache wraps at least three times.
 for(size_t i=0;i<streams;i++){
  auto& ring=*rings[i];const uint64_t origin=1000000000ull+i*17;size_t written=0,read=0,step=0;
  while(read<frames){
   const size_t wanted=std::min({size_t(4096),frames-written,ring.free()});
   if(wanted){for(size_t k=0;k<wanted;k++){inL[k]=sample(i,written+k);inR[k]=-inL[k];}check(ring.write(inL.data(),inR.data(),wanted)==wanted,"Stress ring write count");written+=wanted;}
   constexpr size_t blocks[]={1,7,511,2048,4096,127,997};
   size_t n=std::min({blocks[step++%7],frames-read,written-read});
   if(n){check(ring.readBlock(origin+read,outL.data(),outR.data(),n),"Stress ring published span");for(size_t k=0;k<n;k++)check(outL[k]==sample(i,read+k)&&outR[k]==-outL[k],"Stress ring stereo sample integrity");read+=n;ring.consumeBefore(origin+read);}
  }
  check(written==frames&&ring.free()==capacity&&ring.end()==origin+frames,"Stress ring exact completion");
 }
 const auto pcmBytes=streams*capacity*2*sizeof(float);
 check(pcmBytes==64ull*1024*1024,"64 stream cache budget");
 rings.clear();
 std::cout<<"Streaming stress passed: "<<streams*frames<<" stereo frames, "<<pcmBytes/(1024*1024)<<" MiB PCM cache\\n";
 // Maximum supported note count and arrangement length; distinct starts/pitches.
 Session dense;dense.bars=128;dense.bpm=137;dense.tracks.resize(16);
 for(auto& t:dense.tracks){t.mode=Sine;t.volume=.1f;}
 dense.notes.reserve(250000);
 for(int i=0;i<250000;i++)dense.notes.push_back({(i/8)%16,i/128,1,48+i%8,60+i%40,0});
 validate(dense);auto text=sessionText(dense);std::istringstream input(text);auto recalled=readSession(input);
 check(recalled.notes.size()==250000&&sessionText(recalled)==text,"Maximum arrangement roundtrip");
 Rack rack;rack.session=recalled;
 for(int i=0;i<16;i++){RackChannel channel;channel.id="stress-"+std::to_string(i);channel.name="Stress "+std::to_string(i);channel.placement=defaultPlacement(i);rack.channels.push_back(std::move(channel));}
 for(size_t i=0;i<clipLimit;i++){ClipSpec c;c.path="fixture-"+std::to_string(i)+".wav";c.track=int(i%16);c.step=int((i/16)*16);c.length=.1;rack.clips.push_back(std::move(c));}
 auto saved=writeRack(rack);
 auto engine=std::make_unique<Engine>();std::array<float,512> left{},right{},referenceL{},referenceR{};
 for(int cycle=0;cycle<3;cycle++){
  auto restored=readRack(saved);check(restored.clips.size()==clipLimit&&writeRack(restored)==saved,"Repeated dense rack roundtrip");
  ClipTrackIndex index;check(index.build(restored.clips.size(),[&](size_t k){return restored.clips[k].track;}),"Maximum clip index");
  for(int t=0;t<16;t++)check(index.counts[t]==8&&index.indices[t][7]==size_t(t+112),"Stable maximum clip track order");
  engine->load(std::move(restored.session),48000);engine->start();engine->process(left.data(),right.data(),512);
  if(!cycle){referenceL=left;referenceR=right;check(std::any_of(left.begin(),left.end(),[](float v){return std::isfinite(v)&&v!=0;}),"Dense arrangement produces audio");}
  check(left==referenceL&&right==referenceR,"Repeated recall produces identical first block");
  for(int repeat=0;repeat<16;repeat++){
   engine->stop();engine->process(left.data(),right.data(),512);
   check(std::all_of(left.begin(),left.end(),[](float v){return v==0;})&&std::all_of(right.begin(),right.end(),[](float v){return v==0;}),"Repeated stop is silent");
   engine->start();engine->process(left.data(),right.data(),512);check(left==referenceL&&right==referenceR,"Repeated start clears voice and scheduler state");
  }
 }
 std::cout<<"Arrangement stress passed: 250000 notes, 16 tracks, 128 clips, 3 recalls, 48 stop/restart cycles\\n";
 std::cout<<"STRESS TEST PASSED in "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()<<" seconds (unpaced core simulation)\\n";
}

static void workflowTest(const std::filesystem::path& base){
 namespace fs=std::filesystem;
 fs::create_directories(base);
 auto dir=base/("session-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 check(fs::create_directory(dir),"Create unique workflow test directory");
 auto assets=dir/"ORION Assets",alternate=dir/"Backup Assets";fs::create_directory(assets);fs::create_directory(alternate);
 auto save=[](const fs::path& p,const std::string& b){check(!fs::exists(p),"Test output exists");std::ofstream out(p,std::ios::binary);out.write(b.data(),std::streamsize(b.size()));out.close();check(bool(out),"Write test fixture");};
 auto wave=[](const AudioData& data){std::ostringstream out(std::ios::binary|std::ios::out);wavHeader(out,uint32_t(data.left.size()),uint32_t(data.rate));for(size_t i=0;i<data.left.size();++i){for(float v:{data.left[i],data.right[i]}){check(std::isfinite(v)&&std::abs(v)<=1,"Workflow PCM overflow");write16(out,uint16_t(int16_t(std::lround(v*32767))));}}return out.str();};
 auto decode=[](const std::string& b){check(b.size()>=44&&(b.size()-44)%4==0&&b.substr(0,4)=="RIFF"&&b.substr(8,4)=="WAVE"&&b.substr(36,4)=="data","Fixture PCM layout");auto u16=[&](size_t i){return uint16_t(uint8_t(b[i])|(uint16_t(uint8_t(b[i+1]))<<8));};auto u32=[&](size_t i){return uint32_t(u16(i))|(uint32_t(u16(i+2))<<16);};check(u16(20)==1&&u16(22)==2&&u16(34)==16&&u32(40)==b.size()-44,"Fixture PCM format");auto out=std::make_shared<AudioData>();out->rate=u32(24);for(size_t i=44;i<b.size();i+=4){out->left.push_back(int16_t(u16(i))/32767.f);out->right.push_back(int16_t(u16(i+2))/32767.f);}return out;};
 auto manage=[&](const std::string& b){std::istringstream in(b);auto name=fingerprintWave(in).name();auto p=assets/fs::u8path(name);if(!fs::exists(p))save(p,b);check(resolveManagedAsset(assets,name)==p,"Managed WAV verification");return name;};
 Session s;s.bars=1;s.bpm=120;s.master=.5f;Sound sound;sound.mode=Helio;sound.volume=.25f;s.tracks.push_back(sound);s.notes.push_back({0,0,8,60,90,0});s.notes.push_back({0,8,8,67,85,0});
 auto engine=std::make_unique<Engine>();engine->load(s,48000);engine->start();auto frames=uint64_t(std::floor(s.bars*16*15.0/s.bpm*48000));check(frames>0&&frames<=engine->frames()&&frames<=480000,"Fixture arrangement length");
 AudioData dry,wet;dry.rate=wet.rate=48000;dry.left.resize(frames);dry.right.resize(frames);wet.left.resize(frames);wet.right.resize(frames);
 PrintProgress dp,wp;TapeSettings tape;tape.enabled=true;tape.wow=0;tape.flutter=0;TapeTrack transport;transport.prepare(48000,true);wp.skip=tapeLatency(48000);
 std::array<float,256> l{},rr{};std::array<double,256> delays{};MicStrip mic;mic.prepare(MicSettings{},48000);SoundcheckStrip preamp;SoundcheckSettings cal;cal.trimDb=-6;preamp.prepare(cal,48000);
 for(uint64_t pos=0;pos<frames+wp.skip;){int n=int(std::min<uint64_t>(256,frames+wp.skip-pos));l.fill(0);rr.fill(0);if(pos<frames){auto count=int(std::min<uint64_t>(n,frames-pos));engine->process(l.data(),rr.data(),count);for(int j=0;j<count;++j){l[j]*=.25f;rr[j]*=.25f;}}dp.capture(dry,l.data(),rr.data(),n,pos);mic.process(l.data(),rr.data(),n);preamp.preamp(l.data(),rr.data(),n);for(int j=0;j<n;++j)delays[j]=tapeDelay(tape,48000,int64_t(pos+j));transport.process(l.data(),rr.data(),delays.data(),n,tape,0,int64_t(pos));wp.capture(wet,l.data(),rr.data(),n,pos);pos+=n;}
 check(dp.ready&&wp.ready&&!dp.failed&&!wp.failed,"Dry and wet latency-aligned recording");double energy=0;for(float v:dry.left)energy+=v*v;check(energy>1e-7&&dry.left!=wet.left,"Non-silent distinct dry/wet recording");
 auto db=wave(dry),wb=wave(wet);auto dryKey=manage(db),wetKey=manage(wb);check(dryKey!=wetKey,"Independent dry and wet assets");
 Rack rack;rack.session=s;rack.channels={{"fixture-track","Fixture instrument",.8f,0,0,false,false}};rack.channels[0].committed=true;rack.channels[0].calibration=cal;rack.tape=tape;rack.log.title="Workflow fixture";ClipSpec take;take.path=wetKey;take.dryPath=dryKey;take.track=0;take.take=true;take.active=true;take.length=std::min(double(frames)/48000,s.bars*16*15.0/s.bpm);take.provenance="Automated dry/wet test";rack.clips.push_back(take);
 FolderManifest fm{"{\"fixture\":true}",rack};std::ostringstream folderOut;writeFolderManifest(folderOut,fm);save(dir/"Session.orion-session",folderOut.str());std::istringstream folderIn(folderOut.str());auto loaded=readFolderManifest(folderIn);auto verified=inspectFolderAssets(loaded,assets);check(verified.failures.empty()&&verified.resolved.size()==2,"Directory project dry/wet verification");
 ProjectPackage pkg;pkg.composition=fm.composition;pkg.rack=rack;pkg.rack.clips[0].path=assetName(0);pkg.rack.clips[0].dryPath=assetName(1);pkg.waves={wb,db};std::ostringstream packageOut;writePackage(packageOut,pkg);save(dir/"Portable.orion-project",packageOut.str());std::istringstream packageIn(packageOut.str());auto recalled=readPackage(packageIn);check(recalled.waves==pkg.waves&&writeRack(recalled.rack)==writeRack(pkg.rack),"Portable package exact assets and rack");
 auto restored=restoreFolderReferences(loaded,verified);RecoveryManifest rc{fm.composition,restored.rack,"2026-12-13 00:00:00"};std::ostringstream recoveryOut;writeRecovery(recoveryOut,rc);save(dir/"Checkpoint.orion-recovery",recoveryOut.str());std::istringstream recoveryIn(recoveryOut.str());auto checkpoint=readRecovery(recoveryIn);check(recoveryReferences(checkpoint).size()==2&&checkpoint.rack.channels[0].committed,"Recovery retains both recordings and committed state");
 auto source=decode(recalled.waves[0]);AudioClip clip;clip.spec=recalled.rack.clips[0];clip.audio=source;clip.validateSource();AudioData mix;mix.rate=48000;mix.left.resize(frames);mix.right.resize(frames);StereoMeter meter;MasterSettings master;master.input=.8f;master.output=.8f;
 for(uint64_t pos=0;pos<frames;){int n=int(std::min<uint64_t>(256,frames-pos));auto* l=mix.left.data()+pos;auto* r=mix.right.data()+pos;clip.mix(l,r,n,pos,48000,s.bpm);trimMaster(l,r,n,master.input,meter);finishMaster(l,r,n,master,meter);pos+=n;}
 auto mb=wave(mix);save(dir/"Listening mix.wav",mb);auto mixData=decode(mb);check(mixData->left.size()==frames&&mixData->left!=source->left,"Committed playback and master export");
 auto originalKey=manage(mb);ArchiveOriginal original{"Fixture mix","Automated test","2026-12-13",originalKey,48000,2,16,frames};verifyArchiveOriginal(assets,original);
 AlbumPlan plan{originalKey,"ORION","Workflow test","2026","TEST",1,frames,{{0,"Part one"},{frames/2,"Part two"}}};auto restoredPlan=readAlbum(writeAlbum(plan));check(trackEnd(restoredPlan,0)==frames/2&&trackEnd(restoredPlan,1)==frames,"Album partitions full recording");
 fs::copy_file(assets/fs::u8path(dryKey),alternate/fs::u8path(dryKey));{std::ofstream out(assets/fs::u8path(dryKey),std::ios::binary|std::ios::app);out.put('x');}auto damaged=inspectFolderAssets(loaded,assets);check(damaged.failures.size()==1,"Corrupted managed dry asset rejected");auto repaired=inspectFolderAssets(loaded,assets,alternate);check(repaired.failures.empty()&&repaired.recovered==1,"Verified alternate asset recovery");check(inspectFolderAssets(loaded,assets).failures.size()==1,"Recovery does not overwrite damaged source");
 auto corrupt=packageOut.str();auto at=corrupt.find(wb);check(at!=std::string::npos,"Locate embedded asset");corrupt[at+44]^=1;bool rejected=false;try{std::istringstream in(corrupt);readPackage(in);}catch(...){rejected=true;}check(rejected,"Corrupted portable asset rejected");
 save(dir/"WORKFLOW-RESULT.txt","PASS: native core composition, synthetic dry/wet PCM capture, tape alignment, folder and portable project roundtrip, recovery references, committed audio playback, master export, archive fingerprint, album boundaries, corrupted asset detection and alternate recovery.\nFixtures intentionally include one corrupted local asset. No GUI, third-party plugin, physical device or FLAC codec was exercised.\n");
 std::cout<<"WORKFLOW TEST PASSED: "<<dir.u8string()<<"\n";
}

int main(int argc,char** argv){try{if(argc==3&&std::string(argv[1])=="--workflow-test"){workflowTest(std::filesystem::u8path(argv[2]));return 0;}if(argc==2&&std::string(argv[1])=="--test"){selfTest();return 0;}if(argc==2&&std::string(argv[1])=="--stress-test"){stressTest();return 0;}if(argc!=3){std::cerr<<"Usage: orion-render input.orion-render output.wav\n";return 2;}std::ifstream in(argv[1]);check(bool(in),"Cannot open input");render(readSession(in),argv[2]);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
