#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace orion {
struct InputReading{
 float peak=0,rms=0,held=0;bool clipped=false,invalid=false,measured=false;
 bool signal()const noexcept{return measured&&rms>=0.001f;}
};
inline float inputDb(float v) noexcept{return 20.f*std::log10(std::max(0.000001f,v));}
// Audio callback accumulates under the existing audio lock. UI drains at its own rate.
struct InputMeter{
 double squares=0;uint64_t count=0;float peak=0,held=0;bool clipped=false,invalid=false;
 void add(const float* samples,int n) noexcept{
  if(!samples||n<=0)return;
  for(int i=0;i<n;++i){float v=samples[i];if(!std::isfinite(v)){invalid=true;continue;}float p=std::abs(v);peak=std::max(peak,p);held=std::max(held,p);if(p>=1.f)clipped=true;squares+=double(v)*v;++count;}
 }
 InputReading drain() noexcept{InputReading r{peak,count?float(std::sqrt(squares/double(count))):0.f,held,clipped,invalid,count>0};squares=0;count=0;peak=0;return r;}
 void reset() noexcept{*this=InputMeter{};}
};
}
