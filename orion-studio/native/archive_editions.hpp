#pragma once
#include "archive_restoration.hpp"
namespace orion {
struct EditionMetrics{
 double peak=0,rms=0;
};
struct EditionMeter{
 double peak=0,sum=0;uint64_t count=0;
 void add(float x){if(!std::isfinite(x)||std::abs(x)>1)throw std::runtime_error("Invalid edition sample");peak=std::max(peak,double(std::abs(x)));sum+=double(x)*x;++count;}
 EditionMetrics result()const{if(!count)throw std::runtime_error("Empty edition");return {peak,std::sqrt(sum/count)};}
};
struct ExternalEdition{
 std::string original,parent,asset,date,kind,software,notes;
 uint32_t bits=0;EditionMetrics before,after;
};
inline bool editionText(const std::string& s,size_t limit){return !s.empty()&&s.size()<=limit&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;});}
inline void validateEdition(const ExternalEdition& e){
 auto metric=[](EditionMetrics m){return std::isfinite(m.peak)&&std::isfinite(m.rms)&&m.peak>=0&&m.peak<=1&&m.rms>=0&&m.rms<=m.peak+1e-12;};
 if(!validAssetName(e.original)||!validAssetName(e.parent)||!validAssetName(e.asset)||!editionText(e.date,128)||(e.kind!="restoration"&&e.kind!="mastering")||!editionText(e.software,256)||!editionText(e.notes,2048)||(e.bits!=16&&e.bits!=24&&e.bits!=32)||!metric(e.before)||!metric(e.after))throw std::runtime_error("Invalid external edition");
}
inline std::string writeEdition(const ExternalEdition& e){validateEdition(e);std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"ORION_EDITION 1\n"<<std::quoted(e.original)<<" "<<std::quoted(e.parent)<<" "<<std::quoted(e.asset)<<" "<<std::quoted(e.date)<<" "<<std::quoted(e.kind)<<" "<<std::quoted(e.software)<<" "<<std::quoted(e.notes)<<" "<<e.bits<<" "<<e.before.peak<<" "<<e.before.rms<<" "<<e.after.peak<<" "<<e.after.rms<<"\n";return s.str();}
inline ExternalEdition readEdition(const std::string& bytes){if(bytes.size()>8192)throw std::runtime_error("Edition manifest too large");std::istringstream s(bytes);s.imbue(std::locale::classic());std::string tag,extra;int v;ExternalEdition e;if(!(s>>tag>>v)||tag!="ORION_EDITION"||v!=1||!(s>>std::quoted(e.original)>>std::quoted(e.parent)>>std::quoted(e.asset)>>std::quoted(e.date)>>std::quoted(e.kind)>>std::quoted(e.software)>>std::quoted(e.notes)>>e.bits>>e.before.peak>>e.before.rms>>e.after.peak>>e.after.rms)||(s>>extra))throw std::runtime_error("Invalid edition manifest");validateEdition(e);return e;}
}
