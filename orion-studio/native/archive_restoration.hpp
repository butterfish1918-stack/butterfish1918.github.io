#pragma once
#include "archive_original.hpp"
namespace orion {
struct RestorationRecipe {bool dc=false;int rumble=0,hum=0;double click=0,trim=0;};
inline void validateRestoration(RestorationRecipe r){
 if((r.rumble!=0&&r.rumble!=15&&r.rumble!=20&&r.rumble!=30)||(r.hum!=0&&r.hum!=50&&r.hum!=60)||!std::isfinite(r.click)||r.click<0||r.click>1||!std::isfinite(r.trim)||r.trim<-12||r.trim>0||(!r.dc&&!r.rumble&&!r.hum&&!r.click&&!r.trim))throw std::runtime_error("Select valid restoration operations");
}
struct RestoreBiquad{
 double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
 void configure(double rate,double hz,double q,bool highpass){double w=2*3.14159265358979323846*hz/rate,c=std::cos(w),a=std::sin(w)/(2*q),den=1+a;
  b0=(highpass?(1+c)*.5:1)/den;b1=(highpass?-(1+c):-2*c)/den;b2=b0;a1=-2*c/den;a2=(1-a)/den;z1=z2=0;}
 double process(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
};
struct RestoreChannel{
 RestorationRecipe recipe;double mean,gain;RestoreBiquad hp,notch;uint64_t clicks=0;
 RestoreChannel(RestorationRecipe r,uint32_t rate,double dc):recipe(r),mean(r.dc?dc:0),gain(std::pow(10.,r.trim/20)){
  validateRestoration(r);if(rate<8000||rate>384000||!std::isfinite(dc)||std::abs(dc)>1)throw std::runtime_error("Invalid restoration format");if(r.rumble)hp.configure(rate,r.rumble,.70710678118,true);if(r.hum)notch.configure(rate,r.hum,25,false);
 }
 double process(double before,double current,double after,bool interior){
  double v=current;double threshold=.35-.25*recipe.click;
  if(recipe.click>0&&interior&&std::abs(current-(before+after)*.5)>threshold&&std::abs(after-before)<.04){v=(before+after)*.5;++clicks;}
  v=notch.process(hp.process(v-mean))*gain;if(!std::isfinite(v)||v<-1||v>1)throw std::runtime_error("Restoration exceeds full scale; use negative trim and render again");return v;
 }
};
struct RestorationVersion {std::string original,restored,residual,date;RestorationRecipe recipe;uint64_t clicks=0;};
inline std::string writeRestoration(const RestorationVersion& v){
 validateRestoration(v.recipe);if(!validAssetName(v.original)||!validAssetName(v.restored)||!validAssetName(v.residual)||v.date.empty()||v.date.size()>128||std::any_of(v.date.begin(),v.date.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Invalid restoration version");
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<"ORION_RESTORATION 1\n"<<std::quoted(v.original)<<" "<<std::quoted(v.restored)<<" "<<std::quoted(v.residual)<<" "<<std::quoted(v.date)<<"\n"<<int(v.recipe.dc)<<" "<<v.recipe.rumble<<" "<<v.recipe.hum<<" "<<v.recipe.click<<" "<<v.recipe.trim<<" "<<v.clicks<<"\n";return o.str();
}
inline RestorationVersion readRestoration(const std::string& bytes){
 if(bytes.size()>8192)throw std::runtime_error("Restoration manifest too large");std::istringstream in(bytes);in.imbue(std::locale::classic());RestorationVersion v;std::string magic,extra;int version,dc;
 if(!(in>>magic>>version)||magic!="ORION_RESTORATION"||version!=1||!(in>>std::quoted(v.original)>>std::quoted(v.restored)>>std::quoted(v.residual)>>std::quoted(v.date)>>dc>>v.recipe.rumble>>v.recipe.hum>>v.recipe.click>>v.recipe.trim>>v.clicks)||(dc!=0&&dc!=1)||(in>>extra))throw std::runtime_error("Invalid restoration manifest");v.recipe.dc=dc!=0;writeRestoration(v);return v;
}
}
