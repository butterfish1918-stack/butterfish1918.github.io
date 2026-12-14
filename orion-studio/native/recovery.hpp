#pragma once
#include "project_folder.hpp"
#include <optional>
#include <limits>
namespace orion {
// Recovery files are local references, not self-contained portable packages.
constexpr size_t recoverySlots=12;
inline constexpr const char* activeSessionMarker="ORION_ACTIVE_V1";
enum class StartupRecovery {Fresh,Interrupted,Invalid,OtherInstance};
inline StartupRecovery startupRecovery(bool ownsLock,bool markerExists,bool validMarker)noexcept{
 if(!ownsLock)return StartupRecovery::OtherInstance;
 if(!markerExists)return StartupRecovery::Fresh;
 return validMarker?StartupRecovery::Interrupted:StartupRecovery::Invalid;
}
constexpr uint64_t recoveryIntervalMs=300000;
constexpr size_t recoveryIdentityLimit=8192;
constexpr size_t recoveryFileLimit=folderManifestLimit+2*recoveryIdentityLimit+256;
struct RecoveryManifest {std::string composition;Rack rack;std::string date;std::string projectKey,sourceFile;};
struct CompositionDraft{std::string composition,date,projectKey,sourceFile;};
inline void validateRecoveryIdentity(const std::string& key,const std::string& source){
 if(key.size()>recoveryIdentityLimit||source.size()>recoveryIdentityLimit||(!source.empty()&&!std::filesystem::u8path(source).is_absolute()))throw std::runtime_error("Invalid recovery identity");
}
inline void validateDraft(const CompositionDraft& p){
 validateRecoveryIdentity(p.projectKey,p.sourceFile);if(p.projectKey.empty()||p.composition.empty()||p.composition.size()>compositionLimit||p.date.empty()||p.date.size()>128)throw std::runtime_error("Invalid composition draft");
}
inline void writeDraft(std::ostream& out,const CompositionDraft& p){validateDraft(p);out.write("ORIONDR1",8);putBlob(out,p.date);putBlob(out,p.projectKey);putBlob(out,p.sourceFile);putBlob(out,p.composition);if(!out)throw std::runtime_error("Draft write failed");}
inline CompositionDraft readDraft(std::istream& in){char magic[8];if(!in.read(magic,8)||std::string(magic,8)!="ORIONDR1")throw std::runtime_error("Unknown composition draft format");CompositionDraft p;p.date=getBlob(in,128);p.projectKey=getBlob(in,recoveryIdentityLimit);p.sourceFile=getBlob(in,recoveryIdentityLimit);p.composition=getBlob(in,compositionLimit);if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected draft data");validateDraft(p);return p;}
inline bool recoverySlotOwned(const std::string& existing,const std::string& current)noexcept{return !current.empty()&&existing==current;}

inline void validateRecovery(const RecoveryManifest& p){
 validateRecoveryIdentity(p.projectKey,p.sourceFile);validateRack(p.rack);if(p.composition.empty()||p.composition.size()>compositionLimit||p.date.empty()||p.date.size()>128)throw std::runtime_error("Invalid recovery snapshot");
 forEachAsset(p.rack,[](const std::string& path){if(!std::filesystem::u8path(path).is_absolute())throw std::runtime_error("Recovery needs an absolute audio source path");});
}
inline void writeRecovery(std::ostream& out,const RecoveryManifest& p){
 validateRecovery(p);out.write("ORIONRC2",8);putBlob(out,p.date);putBlob(out,p.projectKey);putBlob(out,p.sourceFile);putBlob(out,p.composition);putBlob(out,writeRack(p.rack));if(!out)throw std::runtime_error("Recovery write failed");
}
inline RecoveryManifest readRecovery(std::istream& in){
 char magic[8];if(!in.read(magic,8)||(std::string(magic,8)!="ORIONRC1"&&std::string(magic,8)!="ORIONRC2"))throw std::runtime_error("Unknown recovery format");
 RecoveryManifest p;p.date=getBlob(in,128);if(std::string(magic,8)=="ORIONRC2"){p.projectKey=getBlob(in,recoveryIdentityLimit);p.sourceFile=getBlob(in,recoveryIdentityLimit);}p.composition=getBlob(in,compositionLimit);p.rack=readRack(getBlob(in,rackMaxBytes));if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Unexpected recovery data");validateRecovery(p);return p;
}
inline void verifyRecoveryReadback(std::istream& in,const RecoveryManifest& expected){
 auto actual=readRecovery(in);
 if(actual.date!=expected.date||actual.projectKey!=expected.projectKey||actual.sourceFile!=expected.sourceFile||actual.composition!=expected.composition||writeRack(actual.rack)!=writeRack(expected.rack))throw std::runtime_error("Recovery verification failed");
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
