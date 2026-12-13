#pragma once
#include "project_folder.hpp"
#include <optional>
#include <limits>
namespace orion {
// Recovery files are local references, not self-contained portable packages.
constexpr size_t recoverySlots=12;
constexpr uint64_t recoveryIntervalMs=300000;
struct RecoveryManifest {std::string composition;Rack rack;std::string date;};
inline void validateRecovery(const RecoveryManifest& p){
 validateRack(p.rack);if(p.composition.empty()||p.composition.size()>compositionLimit||p.date.empty()||p.date.size()>128)throw std::runtime_error("Invalid recovery snapshot");
 forEachAsset(p.rack,[](const std::string& path){if(!std::filesystem::u8path(path).is_absolute())throw std::runtime_error("Recovery needs an absolute audio source path");});
}
inline void writeRecovery(std::ostream& out,const RecoveryManifest& p){
 validateRecovery(p);out.write("ORIONRC1",8);putBlob(out,p.date);putBlob(out,p.composition);putBlob(out,writeRack(p.rack));if(!out)throw std::runtime_error("Recovery write failed");
}
inline RecoveryManifest readRecovery(std::istream& in){
 char magic[8];if(!in.read(magic,8)||std::string(magic,8)!="ORIONRC1")throw std::runtime_error("Unknown recovery format");
 RecoveryManifest p;p.date=getBlob(in,128);p.composition=getBlob(in,compositionLimit);p.rack=readRack(getBlob(in,rackMaxBytes));if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected recovery data");validateRecovery(p);return p;
}
// Unsafe or damaged slots must never be selected for rotation.
inline std::optional<size_t> chooseProtectedRecoverySlot(const std::array<uint64_t,recoverySlots>& stamps,const std::array<bool,recoverySlots>& eligible){
 std::optional<size_t> best;for(size_t i=0;i<stamps.size();++i)if(eligible[i]&&(!best||stamps[i]<stamps[*best]))best=i;return best;
}
inline std::vector<std::string> recoveryReferences(const RecoveryManifest& state){
 std::set<std::string> refs;forEachAsset(state.rack,[&](const std::string& ref){refs.insert(ref);});for(auto& n:state.rack.generationHistory.nodes)if(!n.equipmentPath.empty())refs.insert(n.equipmentPath);return {refs.begin(),refs.end()};
}
// 0 denotes an unused slot; otherwise use the oldest eligible recovery.
inline size_t chooseRecoverySlot(const std::array<uint64_t,recoverySlots>& stamps){return size_t(std::min_element(stamps.begin(),stamps.end())-stamps.begin());}
inline uint64_t recoverySignature(const std::string& composition,const std::string& rack){
 uint64_t h=14695981039346656037ull;auto mix=[&](const std::string& v){for(unsigned char c:v){h^=c;h*=1099511628211ull;}h^=255;h*=1099511628211ull;};mix(composition);mix(rack);return h;
}
}
