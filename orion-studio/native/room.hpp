#pragma once
#include "bleed.hpp"
namespace orion {
struct RoomSettings {bool enabled=false;float width=8,depth=6,spill=.12f,reflection=.35f,absorption=.4f;};
struct RoomPlacement {
 bool source=true,mic=true;
 float sx=.5f,sy=.5f,mx=.5f,my=.5f,angle=0,directional=.6f,isolation=0;
};
inline RoomPlacement defaultPlacement(int track){
 RoomPlacement p;p.sx=.15f+.22f*(track%4);p.sy=.15f+.22f*(track/4);p.mx=p.sx;p.my=std::min(.95f,p.sy+.06f);p.angle=-90;return p;
}
inline void validateRoom(const RoomSettings& r){
 auto valid=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
 if(!valid(r.width,3,15)||!valid(r.depth,3,15)||!valid(r.spill,0,.5f)||!valid(r.reflection,0,.8f)||!valid(r.absorption,0,1))throw std::runtime_error("Invalid room settings");
}
inline void validatePlacement(const RoomPlacement& p){
 auto valid=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
 if(!valid(p.sx,0,1)||!valid(p.sy,0,1)||!valid(p.mx,0,1)||!valid(p.my,0,1)||!valid(p.angle,-180,180)||!valid(p.directional,0,1)||!valid(p.isolation,0,60))throw std::runtime_error("Invalid room placement");
}
constexpr int roomPathCount=5;
using RoomRoutes=std::array<BleedRoute,roomPathCount>;
inline RoomRoutes roomRoutes(const RoomSettings& r,const RoomPlacement& source,const RoomPlacement& target,bool self)noexcept{
 RoomRoutes result{};if(!r.enabled||!source.source||!target.mic||r.spill<=0)return result;
 double sx=source.sx*r.width,sy=source.sy*r.depth,mx=target.mx*r.width,my=target.my*r.depth;
 double x[5]={sx,-sx,2*r.width-sx,sx,sx},y[5]={sy,sy,sy,-sy,2*r.depth-sy};
 double angle=target.angle*3.141592653589793/180.,isolation=std::pow(10.,-(source.isolation+(self?0:target.isolation))/20.);
 for(int k=0;k<5;k++){
  if(k==0&&self)continue; // existing direct microphone signal stays unchanged
  if(k>0&&r.reflection<=0)continue;
  double dx=x[k]-mx,dy=y[k]-my,dist=std::hypot(dx,dy);
  double cosine=dist>1e-6?(dx*std::cos(angle)+dy*std::sin(angle))/dist:1.;
  double pickup=(1-target.directional)+target.directional*.5*(1+std::clamp(cosine,-1.,1.));
  double level=r.spill*isolation*pickup/std::max(1.,dist)*(k?r.reflection:1.);
  auto& route=result[k];route.gain=float(std::clamp(level,0.,1.));route.delayMs=float(dist/343.*1000.);
  if(route.delayMs>100){route.gain=0;route.delayMs=100;}
  route.lowpass=float(std::clamp(18000./(1+.12*dist+(k?4*r.absorption:0)),200.,20000.));
  route.highpass=60;route.pan=float(dist>1e-6?std::clamp((dx*(-std::sin(angle))+dy*std::cos(angle))/dist*.6,-1.,1.):0.);
 }
 return result;
}
inline bool hasRoomPath(const RoomRoutes& routes)noexcept{for(auto& r:routes)if(r.gain>0)return true;return false;}
}
