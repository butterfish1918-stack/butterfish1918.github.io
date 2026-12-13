#pragma once
#include "archive_original.hpp"
#include <array>
#include <cmath>
namespace orion {
constexpr size_t archiveWaveBins=512;
constexpr std::array<double,24> archiveFreqs{25,40,50,60,80,100,120,160,200,250,315,400,500,630,800,1000,1600,2500,4000,6300,8000,10000,16000,20000};
struct ArchiveEnvelope{std::array<float,2> low{1,1},high{-1,-1};};
struct ArchiveInspection {
 uint64_t frames=0,seen=0;uint32_t rate=0;std::array<double,2> sum{},squares{},peak{};std::array<uint64_t,2> clipped{},impulses{};std::array<float,2> prev{},prev2{};std::array<ArchiveEnvelope,archiveWaveBins> wave{};
 std::array<double,archiveFreqs.size()> power{};uint64_t spectralWindows=0;
 ArchiveInspection(uint64_t n,uint32_t sr):frames(n),rate(sr){if(!n||sr<8000||sr>384000||n>folderAssetLimit/2)throw std::runtime_error("Invalid analysis dimensions");}
 void add(const float* l,const float* r,int n){
  if(!l||!r||n<=0||uint64_t(n)>frames-seen)throw std::runtime_error("Invalid analysis block");
  for(int i=0;i<n;++i){auto& bin=wave[size_t((seen*archiveWaveBins)/frames)];float v[]={l[i],r[i]};for(int ch=0;ch<2;++ch){float a=v[ch];if(!std::isfinite(a)||std::abs(a)>1.00001f)throw std::runtime_error("Invalid PCM sample");sum[ch]+=a;squares[ch]+=double(a)*a;peak[ch]=std::max(peak[ch],double(std::abs(a)));if(std::abs(a)>=.999f)++clipped[ch];if(seen>=2&&std::abs(prev[ch]-(prev2[ch]+a)*.5f)>.18f&&std::abs(a-prev2[ch])<.05f)++impulses[ch];prev2[ch]=prev[ch];prev[ch]=a;bin.low[ch]=std::min(bin.low[ch],a);bin.high[ch]=std::max(bin.high[ch],a);}++seen;}
 }
 // Hann-windowed frequency probes on representative blocks, not a continuous FFT.
 void spectrum(const float* l,const float* r,int n){
  if(n<128)return;constexpr double pi=3.14159265358979323846;std::vector<double> a(n),b(n);double wsum=0;
  for(int i=0;i<n;++i){double w=.5-.5*std::cos(2*pi*i/(n-1));a[i]=l[i]*w;b[i]=r[i]*w;wsum+=w;}
  for(size_t k=0;k<archiveFreqs.size();++k){double f=archiveFreqs[k];if(f>=rate*.5)continue;double c=2*std::cos(2*pi*f/rate),u=0,v=0,x=0,y=0;for(int i=0;i<n;++i){double t=a[i]+c*u-v;v=u;u=t;t=b[i]+c*x-y;y=x;x=t;}power[k]+=std::max(0.,2*(u*u+v*v-c*u*v+x*x+y*y-c*x*y)/(wsum*wsum));}++spectralWindows;
 }
 double dc(int ch)const{return sum.at(ch)/std::max<uint64_t>(1,seen);}
 double rms(int ch)const{return std::sqrt(squares.at(ch)/std::max<uint64_t>(1,seen));}
 static double db(double v){return 20*std::log10(std::max(1e-9,v));}
 double spectrumDb(size_t i)const{return db(std::sqrt(power.at(i)/std::max<uint64_t>(1,spectralWindows)));}
};
}
