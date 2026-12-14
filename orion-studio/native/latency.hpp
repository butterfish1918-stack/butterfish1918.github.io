#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>
namespace orion {
constexpr int maxCompensation=192000; // bounded, per signal path, in samples
struct InsertTiming {
 int latency=0,inputs=0,outputs=0;
 bool validEffect()const noexcept{return latency>=0&&latency<=maxCompensation&&inputs>=2&&inputs<=4&&outputs==2;}
 bool matches(const InsertTiming& current)const noexcept{return latency==current.latency&&inputs==current.inputs&&outputs==current.outputs&&current.validEffect();}
};
// Validate the packed bus convention used by the desktop renderer, not merely totals.
struct BusTopology {
 std::array<int,8> inputs{},outputs{};bool extraEnabled=false;
 bool valid(bool instrument)const noexcept{
  if(extraEnabled)return false;
  for(int n:inputs)if(n<0||n>2)return false;
  for(int n:outputs)if(n<0||n>2)return false;
  if(instrument){for(int n:inputs)if(n!=0)return false;return outputs[0]==1||outputs[0]==2;}
  if(inputs[0]!=2||outputs[0]!=2)return false;
  for(size_t i=2;i<inputs.size();++i)if(inputs[i]!=0)return false;
  for(size_t i=1;i<outputs.size();++i)if(outputs[i]!=0)return false;
  return true;
 }
 bool matches(const BusTopology& current,bool instrument)const noexcept{return valid(instrument)&&current.valid(instrument)&&inputs==current.inputs&&outputs==current.outputs;}
};
struct LatencyPlan {
 std::array<int,16> instrument{},channel{},clipDelay{},channelDelay{};
 int tracks=0,maximum=0,master=0;
 int total()const noexcept{return maximum+master;}
};
inline LatencyPlan planLatency(int tracks,const std::array<int,16>& instrument,const std::array<int,16>& effects,int master){
 if(tracks<1||tracks>16||master<0||master>maxCompensation)throw std::runtime_error("Invalid latency graph");
 LatencyPlan p;p.tracks=tracks;p.master=master;
 for(int i=0;i<tracks;i++){if(instrument[i]<0||effects[i]<0||instrument[i]>maxCompensation||effects[i]>maxCompensation-instrument[i])throw std::runtime_error("Channel plugin latency exceeds compensation limit");
 p.instrument[i]=instrument[i];p.channel[i]=instrument[i]+effects[i];p.maximum=std::max(p.maximum,p.channel[i]);p.clipDelay[i]=instrument[i];}
 for(int i=0;i<tracks;i++)p.channelDelay[i]=p.maximum-p.channel[i];
 return p;
}
class StereoDelay {
 std::vector<float> l,r;size_t cursor=0;int delay=0;
 public:
 void prepare(int samples){if(samples<0||samples>maxCompensation)throw std::runtime_error("Invalid delay length");delay=samples;l.assign(size_t(samples),0.f);r.assign(size_t(samples),0.f);cursor=0;}
 void clear()noexcept{std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);cursor=0;}
 void process(float* left,float* right,int n)noexcept{
  if(delay==0)return;
  for(int i=0;i<n;i++){float a=l[cursor],b=r[cursor];l[cursor]=left[i];r[cursor]=right[i];left[i]=a;right[i]=b;if(++cursor==size_t(delay))cursor=0;}
 }
};
}
