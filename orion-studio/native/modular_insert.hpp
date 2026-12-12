#pragma once
#include <cmath>
#include <stdexcept>
namespace orion {
inline void validateInsertWet(float wet){if(!std::isfinite(wet)||wet<0||wet>1)throw std::runtime_error("Insert wet level must be 0 to 100 percent");}
inline bool instrumentRackSlot(int track,int slot){return track>=0&&(slot==0||slot>=7);}
inline int adjacentInsert(int id,int delta){
 if(delta!=1&&delta!=-1)throw std::runtime_error("Invalid insert move");
 int first=0,last=0;if(id>=6&&id<=9){first=6;last=9;}else if(id>=2&&id<=3){first=2;last=3;}else if(id>=4&&id<=5){first=4;last=5;}else if(id>=20&&id<28){first=20+((id-20)/2)*2;last=first+1;}else throw std::runtime_error("Select an effect insert");
 int next=id+delta;if(next<first||next>last)throw std::runtime_error("Already at end of this insert chain");return next;
}
inline void blendInsert(float* l,float* r,const float* dryL,const float* dryR,int n,float wet)noexcept{
 if(wet==1)return;
 for(int i=0;i<n;i++){l[i]=wet==0?dryL[i]:dryL[i]*(1-wet)+l[i]*wet;r[i]=wet==0?dryR[i]:dryR[i]*(1-wet)+r[i]*wet;}
}
}
