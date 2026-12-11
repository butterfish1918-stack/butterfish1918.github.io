#pragma once
#include "performance.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace orion {
constexpr double pi=3.14159265358979323846;
constexpr int engineCount=22, maxVoices=48, delaySize=8192;
enum Mode { Sine,Saw,Square,Triangle,FM,Choir,Formant,Noise,Kick,Drum,Helio,Hyper,Drone,Breath,Clicks,Alchemist,Metallic,Beats,Pulse,Shepard,Clinical,Pluck };
struct Sound {
 int mode=FM; float volume=.55f,pan=0,cutoff=3200,attack=.015f,release=.12f,fm=.18f,resonance=1,ratio=1,decay=.2f,feedback=.35f,shadow=.2f,motion=.4f,depth=.3f,beat=4,drive=0,probability=1,dropout=0;
 int colour=1,vowel=0;
};
struct Event {int track=0,step=0,duration=1,pitch=60,velocity=90;float cents=0;};
struct Session {double bpm=100;int bars=4;float master=.7f;std::vector<Sound> tracks;std::vector<Event> notes;};
inline bool finite(float x,float lo,float hi){return std::isfinite(x)&&x>=lo&&x<=hi;}
inline void validate(const Session& s){
 if(!std::isfinite(s.bpm)||s.bpm<30||s.bpm>300||s.bars<1||s.bars>128||!finite(s.master,0,1)||s.tracks.empty()||s.tracks.size()>16||s.notes.size()>250000)throw std::runtime_error("Invalid session header");
 for(auto& t:s.tracks)if(t.mode<0||t.mode>=engineCount||!finite(t.volume,0,1)||!finite(t.pan,-1,1)||!finite(t.cutoff,80,16000)||!finite(t.attack,.003f,2)||!finite(t.release,.02f,4)||!finite(t.fm,0,1)||!finite(t.resonance,0,20)||!finite(t.ratio,.25f,8)||!finite(t.decay,.01f,2)||!finite(t.feedback,0,.82f)||!finite(t.shadow,0,1)||!finite(t.motion,.05f,12)||!finite(t.depth,0,1)||!finite(t.beat,.1f,30)||!finite(t.drive,0,1)||!finite(t.probability,0,1)||!finite(t.dropout,0,.5f)||t.colour<0||t.colour>2||t.vowel<0||t.vowel>2)throw std::runtime_error("Invalid sound parameters");
 for(auto& n:s.notes)if(n.track<0||n.track>=int(s.tracks.size())||n.step<0||n.step>=s.bars*16||n.duration<1||n.duration>128||n.pitch<0||n.pitch>127||n.velocity<1||n.velocity>127||!finite(n.cents,-100,100))throw std::runtime_error("Invalid note");
}
inline Session readSession(std::istream& in){
 std::string magic;int version=0,nt=0,nn=0;Session s;
 if(!(in>>magic>>version>>s.bpm>>s.bars>>s.master>>nt>>nn)||magic!="ORION_RENDER"||version!=1||nt<1||nt>16||nn<0||nn>250000)throw std::runtime_error("Invalid ORION render session");
 s.tracks.resize(nt);s.notes.resize(nn);
 for(auto& t:s.tracks)if(!(in>>t.mode>>t.volume>>t.pan>>t.cutoff>>t.attack>>t.release>>t.fm>>t.resonance>>t.ratio>>t.decay>>t.feedback>>t.shadow>>t.motion>>t.depth>>t.beat>>t.drive>>t.probability>>t.dropout>>t.colour>>t.vowel))throw std::runtime_error("Truncated sound");
 for(auto& n:s.notes)if(!(in>>n.track>>n.step>>n.duration>>n.pitch>>n.velocity>>n.cents))throw std::runtime_error("Truncated note");
 std::string extra;if(in>>extra)throw std::runtime_error("Unexpected session data");
 validate(s);std::stable_sort(s.notes.begin(),s.notes.end(),[](auto& a,auto& b){return a.step<b.step;});return s;
}
inline double wrap(double x){return x-std::floor(x);}
inline float sine(double p){return float(std::sin(2*pi*p));}
inline float wave(int mode,double p){switch(mode){case Saw:return float(2*p-1);case Square:return p<.5?1.f:-1.f;case Triangle:return float(1-4*std::abs(p-.5));default:return sine(p);}}
struct Resonator {
 float a1=0,a2=0,b0=0,b2=0,x1=0,x2=0,y1=0,y2=0;
 void setup(double hz,double q,double sr){double w=2*pi*std::clamp(hz,20.,sr*.45)/sr,alpha=std::sin(w)/(2*q),den=1+alpha;b0=float(alpha/den);b2=-b0;a1=float(-2*std::cos(w)/den);a2=float((1-alpha)/den);x1=x2=y1=y2=0;}
 float run(float x){float y=b0*x+b2*x2-a1*y1-a2*y2;x2=x1;x1=x;y2=y1;y1=y;return y;}
};
struct Voice {
 bool active=false;Sound s;int pitch=60,track=0;uint64_t age=0,held=0,release=0,serial=0;double sr=48000,f=440,p=0,m=0,sub=0,other=0;std::array<double,5> partial{};float velocity=0,lp=0,lp2=0,pink=0,brown=0;uint32_t random=1;std::array<Resonator,3> form{};std::array<float,delaySize> ring{};int delay=1,write=0;
 float noise(){random^=random<<13;random^=random>>17;random^=random<<5;return float(double(random)/2147483648.-1);}
 void start(const Sound& sound,const Event& n,double sampleRate,uint64_t hold,uint64_t seq){
  s=sound;track=n.track;pitch=n.pitch;sr=sampleRate;f=std::clamp(440*std::pow(2.,(n.pitch-69+n.cents/100.)/12.),1.,sr*.45);velocity=n.velocity/127.f;age=0;held=std::max<uint64_t>(1,hold);release=std::max<uint64_t>(1,uint64_t(sr*s.release));serial=seq;active=true;p=m=sub=other=0;partial.fill(0);lp=lp2=pink=brown=0;random=uint32_t(seq*747796405u+2891336453u)|1u;write=0;delay=std::clamp(int(std::round(sr/f)),1,delaySize-1);ring.fill(0);
  const double vowels[3][2]={{730,1090},{380,940},{300,2700}};for(int i=0;i<3;i++)form[i].setup(s.mode==Breath?double(500+i*1000):vowels[s.vowel][i%2],s.mode==Breath?8:10,sr);
 }
 void sample(float& left,float& right){
  if(!active)return;if(age>=held+release){active=false;return;}
  double seconds=double(age)/sr,attack=std::max(1.,std::min(double(held)*.8,s.attack*sr));float env=float(std::min(1.,double(age+1)/attack));if(age>=held)env*=float(std::exp(-7.*double(age-held)/release));
  double hz=f;if(s.mode==Kick||(s.mode==Drum&&(pitch==35||pitch==36||pitch==41||pitch==43||pitch==45||pitch==47||pitch==48||pitch==50)))hz=40+90*std::exp(-seconds*35);if(s.mode==Clicks)hz=std::min(sr*.45,f*(.4+4.6*std::exp(-seconds*120)));
  p=wrap(p+hz/sr);m=wrap(m+std::min(sr*.45,f*(s.mode==FM?2:s.ratio))/sr);sub=wrap(sub+f*.5/sr);other=wrap(other+std::max(1.,f+s.beat)/sr);
  float w=noise(),x=0,stereo=0;pink=.96f*pink+.04f*w;brown=.998f*brown+.02f*w;float motion=sine(seconds*s.motion);
  switch(s.mode){
  case Sine:case Saw:case Square:case Triangle:x=wave(s.mode,p);break;
  case FM:case Helio:case Metallic:x=sine(p+s.fm*2*std::exp(-seconds/std::max(.01f,s.decay))*sine(m));if(s.mode==Metallic)x=.8f*x+.2f*wave(Triangle,wrap(p*1.5));break;
  case Choir:x=(wave(Saw,p)+wave(Saw,wrap(seconds*f*.9971))+wave(Saw,wrap(seconds*f*1.0029)))/3;break;
  case Formant:case Alchemist:x=.6f*(form[0].run(wave(Saw,p))+form[1].run(wave(Saw,p)));if(s.mode==Alchemist)x+=w*.035f;break;
  case Noise:x=w;break;
  case Kick:x=sine(p);break;
  case Drum:x=(pitch==35||pitch==36||pitch==41||pitch==43||pitch==45||pitch==47||pitch==48||pitch==50)?sine(p):w*float(std::exp(-seconds*18));break;
  case Hyper:{float d=ring[write];x=.66f*wave(Triangle,p)+s.shadow*.4f*sine(sub)+d*s.feedback;ring[write]=std::clamp(x,-1.f,1.f);write=(write+1)%delay;break;}
  case Drone:x=.65f*(s.colour==0?w:s.colour==1?pink*3:brown)+.12f*sine(sub);break;
  case Breath:x=(form[0].run(pink*3)+form[1].run(pink*3)+form[2].run(pink*3))*.4f*(.65f+.35f*s.depth*motion);break;
  case Clicks:x=(.6f*sine(p)+.3f*w)*float(std::exp(-seconds*60));break;
  case Beats:x=sine(p)*.5f;stereo=sine(other)*.5f;break;
  case Pulse:x=sine(p)*(1-s.depth*.5f+s.depth*.5f*motion);break;
  case Shepard:{double phase=wrap(seconds*s.motion);for(int k=0;k<5;k++){double o=k-2+phase,hz2=std::min(sr*.45,f*std::pow(2.,o));partial[k]=wrap(partial[k]+hz2/sr);x+=sine(partial[k])*float(.35*std::exp(-o*o));}break;}
  case Clinical:x=wave(Saw,p)*.65f;break;
  case Pluck:{float d=ring[write];x=d;ring[write]=seconds<2/f?w*.65f:std::clamp(d*s.feedback,-1.f,1.f);write=(write+1)%delay;break;}
  default:break;}
  double cutoff=std::min(double(s.cutoff),sr*.45);if(s.mode==Clinical)cutoff=std::min(cutoff,f*2.5);if(s.mode==Drone)cutoff=std::max(40.,cutoff*(1+.4*s.depth*motion));
  float a=float(1-std::exp(-2*pi*cutoff/sr));lp+=a*(x-lp);lp2+=a*(lp-lp2);x=lp2;if(s.drive>0)x=std::tanh(x*(1+s.drive*8))/(1+s.drive*2);
  float v=env*velocity*s.volume*.16f;if(s.mode==Beats){left+=x*v;right+=stereo*v;}else{float pan=std::clamp(s.pan+((s.mode==Hyper||s.mode==Drone||s.mode==Breath)?motion*s.depth*.5f:0),-1.f,1.f);left+=x*v*std::sqrt((1-pan)*.5f);right+=x*v*std::sqrt((1+pan)*.5f);}++age;
 }
};
class Engine {
 struct Scheduled{Event note;uint64_t start,end;};std::vector<Scheduled> schedule;
 Session song;std::array<Voice,maxVoices> voices;double rate=48000;uint64_t frame=0,serial=0;size_t next=0;uint32_t rng=12345;bool running=false;float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(double(rng)/4294967296.);}
 uint64_t stepFrame(int step)const{return uint64_t(std::llround(step*rate*15/song.bpm));}
 public:
 void load(Session s,double sr,const std::array<Performer,16>& performers={},uint32_t ensemble=1977){validate(s);if(!std::isfinite(sr)||sr<8000||sr>192000)throw std::runtime_error("Invalid sample rate");for(auto& p:performers)validatePerformer(p);schedule.clear();schedule.reserve(s.notes.size());for(auto n:s.notes){auto played=performNote(performers[n.track],ensemble,n.track,n.step,n.duration,n.pitch,n.velocity,sr,s.bpm,s.bars*16);n.velocity=played.velocity;schedule.push_back({n,played.start,played.end});}std::stable_sort(schedule.begin(),schedule.end(),[](auto& a,auto& b){return a.start<b.start;});song=std::move(s);rate=sr;stop();}
 void start(){stop();running=true;}
 void stop(){running=false;frame=0;next=0;serial=0;rng=12345;for(auto& v:voices)v.active=false;}
 uint64_t frames()const{return stepFrame(song.bars*16)+uint64_t(rate*4);}
 bool playing()const{return running;}
 // Stems are independent pre-master buses. The caller owns all buffers.
 void processStems(float* const* left,float* const* right,int count) noexcept {
  const size_t nt=song.tracks.size();
  for(int i=0;i<count;i++){for(size_t t=0;t<nt;t++){left[t][i]=0;right[t][i]=0;}
   if(!running)continue;
   triggerDue();
   for(auto& v:voices)if(v.active&&v.track>=0&&size_t(v.track)<nt)v.sample(left[v.track][i],right[v.track][i]);
   advance();
  }
 }
 void process(float* l,float* r,int count) noexcept {
  for(int i=0;i<count;i++){float a=0,b=0;if(running){triggerDue();for(auto& v:voices)v.sample(a,b);advance();}
   l[i]=std::tanh(a*song.master);r[i]=std::tanh(b*song.master);}
 }
 private:
 void triggerDue() noexcept {
  while(next<schedule.size()&&schedule[next].start<=frame){const auto& event=schedule[next++];const auto& n=event.note;const auto& t=song.tracks[n.track];if(random()>t.probability||random()<t.dropout||t.volume==0)continue;auto v=std::find_if(voices.begin(),voices.end(),[](auto& x){return !x.active;});if(v==voices.end())v=std::min_element(voices.begin(),voices.end(),[](auto& x,auto& y){return x.serial<y.serial;});v->start(t,n,rate,std::max<uint64_t>(1,event.end-event.start),++serial);}
 }
 void advance() noexcept {if(++frame>=frames())running=false;}
};
} // namespace orion
