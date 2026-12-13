#pragma once
#include <array>
#include <complex>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <cstdint>
namespace orion {
constexpr int noiseFFT=2048,noiseHop=noiseFFT/2;
using NoiseSpectrum=std::array<double,noiseFFT/2+1>;
using NoiseComplex=std::array<std::complex<double>,noiseFFT>;
inline void noiseTransform(NoiseComplex& a,bool inverse){
 for(int i=1,j=0;i<noiseFFT;++i){int bit=noiseFFT/2;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(a[i],a[j]);}
 for(int len=2;len<=noiseFFT;len*=2){auto step=std::polar(1.,(inverse?2:-2)*3.14159265358979323846/len);for(int i=0;i<noiseFFT;i+=len){std::complex<double> w=1.;for(int j=0;j<len/2;++j){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=step;}}}
 if(inverse)for(auto& v:a)v/=noiseFFT;
}
inline double noiseWindow(int i){return std::sin(3.14159265358979323846*(i+.5)/noiseFFT);}
struct NoiseProfile{
 NoiseSpectrum power{};int windows=0;
 void add(const float* samples){NoiseComplex a{};for(int i=0;i<noiseFFT;++i){if(!std::isfinite(samples[i])||std::abs(samples[i])>1)throw std::runtime_error("Invalid profile sample");a[i]=samples[i]*noiseWindow(i);}noiseTransform(a,false);for(int k=0;k<=noiseFFT/2;++k)power[k]+=std::norm(a[k]);++windows;}
 void apply(const float* samples,double db,std::array<double,noiseFFT>& out)const{
  if(windows<1||!std::isfinite(db)||db<0||db>18)throw std::runtime_error("Invalid spectral noise settings");
  NoiseComplex a{};if(!samples)throw std::runtime_error("Missing restoration samples");for(int i=0;i<noiseFFT;++i){if(!std::isfinite(samples[i])||std::abs(samples[i])>1)throw std::runtime_error("Invalid spectral input sample");a[i]=samples[i]*noiseWindow(i);}noiseTransform(a,false);double floor=std::pow(10.,-db/20);
  for(int k=0;k<=noiseFFT/2;++k){double p=std::norm(a[k]),noise=power[k]/windows;double g=db==0?1:std::max(floor,std::sqrt(std::max(0.,1-noise/std::max(1e-20,p))));a[k]*=g;if(k>0&&k<noiseFFT/2)a[noiseFFT-k]*=g;}
  noiseTransform(a,true);for(int i=0;i<noiseFFT;++i)out[i]=a[i].real()*noiseWindow(i);
 }
};
}
