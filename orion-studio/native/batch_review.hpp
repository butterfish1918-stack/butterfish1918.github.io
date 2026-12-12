#pragma once
#include "soundcheck.hpp"
namespace orion {
struct ReviewGains {float a=1,b=1;};
inline ReviewGains matchReview(const RecordLevel& a,const RecordLevel& b){
 if(!a.count||!b.count||a.rmsDb()<=-90||b.rmsDb()<=-90||a.overload||b.overload)throw std::runtime_error("Cannot match silent or invalid review passages");
 double target=std::min(a.rmsDb(),b.rmsDb());
 // Identical RMS target, reduced further as necessary to keep both peaks below -1 dBFS.
 target=std::min({target,double(a.rmsDb()-a.peakDb()-1),double(b.rmsDb()-b.peakDb()-1)});
 return {float(std::pow(10.,(target-a.rmsDb())/20)),float(std::pow(10.,(target-b.rmsDb())/20))};
}
template<class Read> bool reviewAverage(size_t count,Read&& read,float& l,float& r)noexcept{
 l=r=0;if(!count||count>16)return false;double a=0,b=0;for(size_t i=0;i<count;i++){float x=0,y=0;if(!read(i,x,y)||!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1||std::abs(y)>1)return false;a+=x;b+=y;}l=float(a/count);r=float(b/count);return true;
}
}
