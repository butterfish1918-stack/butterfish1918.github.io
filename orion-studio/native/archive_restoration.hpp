#pragma once
#include "archive_original.hpp"
#include "archive_spectral.hpp"
namespace orion {
struct RestorationRecipe {bool dc=false;int rumble=0,hum=0;double click=0,trim=0;int harmonics=1;double crackle=0;double noiseDb=0;uint64_t profileFirst=0,profileFrames=0;};
inline void validateRestoration(RestorationRecipe r){
 if((r.rumble!=0&&r.rumble!=15&&r.rumble!=20&&r.rumble!=30)||(r.hum!=0&&r.hum!=50&&r.hum!=60)||!std::isfinite(r.click)||r.click<0||r.click>1||!std::isfinite(r.trim)||r.trim<-12||r.trim>0||r.harmonics<1||r.harmonics>6||!std::isfinite(r.crackle)||r.crackle<0||r.crackle>1||!std::isfinite(r.noiseDb)||r.noiseDb<0||r.noiseDb>18||(r.noiseDb>0&&(r.profileFrames<noiseFFT||r.profileFrames>3840000||r.dc||r.rumble||r.hum||r.click||r.crackle))||(!r.dc&&!r.rumble&&!r.hum&&!r.click&&!r.trim&&!r.crackle&&!r.noiseDb))throw std::runtime_error("Select valid restoration operations");
}
struct RestoreBiquad{
 double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
 void configure(double rate,double hz,double q,bool highpass){double w=2*3.14159265358979323846*hz/rate,c=std::cos(w),a=std::sin(w)/(2*q),den=1+a;
  b0=(highpass?(1+c)*.5:1)/den;b1=(highpass?-(1+c):-2*c)/den;b2=b0;a1=-2*c/den;a2=(1-a)/den;z1=z2=0;}
 double process(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
};
struct RestoreChannel{
 RestorationRecipe recipe;double mean,gain;RestoreBiquad hp;std::array<RestoreBiquad,6> notch{};uint64_t clicks=0,crackles=0;
 RestoreChannel(RestorationRecipe r,uint32_t rate,double dc):recipe(r),mean(r.dc?dc:0),gain(std::pow(10.,r.trim/20)){
  validateRestoration(r);if(rate<8000||rate>384000||!std::isfinite(dc)||std::abs(dc)>1)throw std::runtime_error("Invalid restoration format");if(r.rumble)hp.configure(rate,r.rumble,.70710678118,true);if(r.hum)for(int i=0;i<r.harmonics;++i)notch[size_t(i)].configure(rate,r.hum*(i+1),25*(i+1),false);
 }
 double process(double before,double current,double after,bool interior){
  double v=current;double threshold=.35-.25*recipe.click;
  if(recipe.click>0&&interior&&std::abs(current-(before+after)*.5)>threshold&&std::abs(after-before)<.04){v=(before+after)*.5;++clicks;}
  else if(recipe.crackle>0&&interior){double middle=(before+after)*.5,err=current-middle;double floor=.055-.035*recipe.crackle;if(std::abs(err)>floor&&std::abs(err)<.35&&std::abs(after-before)<.018){v=current-err*(.25+.5*recipe.crackle);++crackles;}}
  v=hp.process(v-mean);for(auto& f:notch)v=f.process(v);v*=gain;if(!std::isfinite(v)||v<-1||v>1)throw std::runtime_error("Restoration exceeds full scale; use negative trim and render again");return v;
 }
};
struct RestorationVersion {std::string original,restored,residual,date;RestorationRecipe recipe;uint64_t clicks=0,crackles=0;double originalRms=-1,restoredRms=-1;};
inline std::array<float,2> restorationMatch(double a,double b){if(!std::isfinite(a)||!std::isfinite(b)||a<1e-7||b<1e-7||a>1||b>1)throw std::runtime_error("RMS matching unavailable for silent or unmeasured version");double target=std::min(a,b);return {float(target/a),float(target/b)};}
inline std::string writeRestoration(const RestorationVersion& v){
 validateRestoration(v.recipe);if(!validAssetName(v.original)||!validAssetName(v.restored)||!validAssetName(v.residual)||v.date.empty()||v.date.size()>128||std::any_of(v.date.begin(),v.date.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Invalid restoration version");
 auto validRms=[](double x){return x==-1||(std::isfinite(x)&&x>=0&&x<=1);};if(!validRms(v.originalRms)||!validRms(v.restoredRms))throw std::runtime_error("Invalid version RMS");
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<"ORION_RESTORATION 3\n"<<std::quoted(v.original)<<" "<<std::quoted(v.restored)<<" "<<std::quoted(v.residual)<<" "<<std::quoted(v.date)<<"\n"<<int(v.recipe.dc)<<" "<<v.recipe.rumble<<" "<<v.recipe.hum<<" "<<v.recipe.click<<" "<<v.recipe.trim<<" "<<v.clicks<<" "<<v.recipe.harmonics<<" "<<v.recipe.crackle<<" "<<v.crackles<<" "<<v.originalRms<<" "<<v.restoredRms<<" "<<v.recipe.noiseDb<<" "<<v.recipe.profileFirst<<" "<<v.recipe.profileFrames<<"\n";return o.str();
}
inline RestorationVersion readRestoration(const std::string& bytes){
 if(bytes.size()>8192)throw std::runtime_error("Restoration manifest too large");std::istringstream in(bytes);in.imbue(std::locale::classic());RestorationVersion v;std::string magic,extra;int version,dc;
 if(!(in>>magic>>version)||magic!="ORION_RESTORATION"||(version!=1&&version!=2&&version!=3)||!(in>>std::quoted(v.original)>>std::quoted(v.restored)>>std::quoted(v.residual)>>std::quoted(v.date)>>dc>>v.recipe.rumble>>v.recipe.hum>>v.recipe.click>>v.recipe.trim>>v.clicks)||(dc!=0&&dc!=1))throw std::runtime_error("Invalid restoration manifest");if(version>=2&&!(in>>v.recipe.harmonics>>v.recipe.crackle>>v.crackles>>v.originalRms>>v.restoredRms))throw std::runtime_error("Incomplete restoration metrics");if(version==3&&!(in>>v.recipe.noiseDb>>v.recipe.profileFirst>>v.recipe.profileFrames))throw std::runtime_error("Incomplete spectral recipe");if(in>>extra)throw std::runtime_error("Trailing restoration data");v.recipe.dc=dc!=0;writeRestoration(v);return v;
}
}
