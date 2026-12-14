#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <filesystem>
#include <vector>
#include <set>
#include <stdexcept>
#include <atomic>
#include <memory>
namespace orion {
inline bool sameComponent(const juce::PluginDescription& a,const juce::PluginDescription& b){
 return a.fileOrIdentifier==b.fileOrIdentifier&&a.pluginFormatName==b.pluginFormatName&&a.uniqueId==b.uniqueId&&a.deprecatedUid==b.deprecatedUid&&a.name==b.name&&a.manufacturerName==b.manufacturerName&&a.isInstrument==b.isInstrument;
}
struct DiscoveryCache{
 std::vector<juce::PluginDescription> components;juce::StringArray custom;std::vector<std::pair<juce::PluginDescription,juce::String>> failures;
 juce::String failure(const juce::PluginDescription& d)const{for(auto& f:failures)if(sameComponent(f.first,d))return f.second;return {};}
 void clearFailure(const juce::PluginDescription& d){failures.erase(std::remove_if(failures.begin(),failures.end(),[&](auto& f){return sameComponent(f.first,d);}),failures.end());}
 void fail(const juce::PluginDescription& d,const juce::String& reason){put(d);clearFailure(d);failures.emplace_back(d,reason.isEmpty()?juce::String("Plugin load failed"):reason.substring(0,1024));}
 void pruneFailures(){failures.erase(std::remove_if(failures.begin(),failures.end(),[&](auto& f){return std::none_of(components.begin(),components.end(),[&](auto& d){return sameComponent(f.first,d);});}),failures.end());}
 void put(const juce::PluginDescription& d){if(!juce::File::isAbsolutePath(d.fileOrIdentifier)||d.pluginFormatName!="VST3")throw std::runtime_error("Invalid discovered component");for(auto& old:components)if(sameComponent(old,d)){old=d;return;}if(components.size()>=8192)throw std::runtime_error("Discovery cache capacity reached");components.push_back(d);}
 void eraseBundle(const juce::String& path){components.erase(std::remove_if(components.begin(),components.end(),[&](auto& d){return d.fileOrIdentifier==path;}),components.end());}
 void read(const juce::File& file){if(!file.exists())return;if(file.getSize()>16*1024*1024)throw std::runtime_error("Discovery cache oversized");auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("ORION_VST3_CACHE"))throw std::runtime_error("Invalid discovery cache");DiscoveryCache staged;for(auto* x:xml->getChildIterator()){if(x->hasTagName("FOLDER")){auto path=x->getStringAttribute("path");if(!juce::File::isAbsolutePath(path)||staged.custom.size()>=64)throw std::runtime_error("Invalid scan folder");staged.custom.addIfNotAlreadyThere(path);}else{juce::PluginDescription d;if(!d.loadFromXml(*x))throw std::runtime_error("Invalid cached component");staged.put(d);auto reason=x->getStringAttribute("orionFailure");if(reason.isNotEmpty())staged.fail(d,reason);}}*this=std::move(staged);}
 void write(const juce::File& file)const{auto xml=std::make_unique<juce::XmlElement>("ORION_VST3_CACHE");for(auto& p:custom)xml->createNewChildElement("FOLDER")->setAttribute("path",p);for(auto& d:components){auto child=d.createXml();auto reason=failure(d);if(reason.isNotEmpty())child->setAttribute("orionFailure",reason);xml->addChildElement(child.release());}juce::TemporaryFile tmp(file);if(!xml->writeTo(tmp.getFile())||!tmp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot save discovery cache");}
 juce::StringArray folders()const{auto result=custom;
#if JUCE_WINDOWS
  for(auto key:{"CommonProgramW6432","CommonProgramFiles"}){auto dir=juce::SystemStats::getEnvironmentVariable(key,{});if(juce::File::isAbsolutePath(dir))result.addIfNotAlreadyThere(juce::File(dir).getChildFile("VST3").getFullPathName());}
  auto local=juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA",{});if(juce::File::isAbsolutePath(local))result.addIfNotAlreadyThere(juce::File(local).getChildFile("Programs/Common/VST3").getFullPathName());
#endif
  return result;
 }
};
// Resolve the exact user-selected cached component without loading or probing a bundle.
inline juce::PluginDescription cachedInstallDescription(const DiscoveryCache& cache,const juce::File& bundle,const juce::PluginDescription& selected,bool instrument){
 if(!bundle.hasFileExtension("vst3")||selected.pluginFormatName!="VST3"||selected.fileOrIdentifier!=bundle.getFullPathName())throw std::runtime_error("Invalid selected VST3 component");
 const juce::PluginDescription* match=nullptr;
 for(const auto& d:cache.components)if(sameComponent(d,selected)&&d.version==selected.version){if(match)throw std::runtime_error("Ambiguous cached component; rescan bundle");match=&d;}
 if(!match)throw std::runtime_error("Selected component is no longer in the library; rescan bundle");
 if(match->isInstrument!=instrument)throw std::runtime_error("Component type does not match the selected insert");
 if(cache.failure(*match).isNotEmpty())throw std::runtime_error("Component failed earlier; explicitly allow retry");
 return *match;
}
inline bool installedComponentMatches(const juce::PluginDescription& expected,const juce::PluginDescription& actual){
 return actual.uniqueId==expected.uniqueId&&actual.name==expected.name&&actual.manufacturerName==expected.manufacturerName&&actual.isInstrument==expected.isInstrument&&actual.pluginFormatName==expected.pluginFormatName
 &&(actual.fileOrIdentifier.isEmpty()||actual.fileOrIdentifier==expected.fileOrIdentifier)
 &&(expected.version.isEmpty()||actual.version==expected.version);
}
// Enumerate bundle paths only; never descend into VST3 bundles or linked directories.
inline std::vector<juce::File> discoverBundlePaths(const juce::StringArray& roots,const std::shared_ptr<std::atomic<bool>>& cancelled={}){
 std::vector<juce::File> files;std::set<std::filesystem::path> seen;size_t visited=0;
 for(auto& root:roots){if(cancelled&&cancelled->load())throw std::runtime_error("Scan cancelled");auto path=std::filesystem::u8path(root.toStdString());std::error_code ec;if(!std::filesystem::is_directory(path,ec)||std::filesystem::is_symlink(path,ec))continue;
  for(std::filesystem::recursive_directory_iterator it(path,std::filesystem::directory_options::skip_permission_denied,ec),end;it!=end;it.increment(ec)){if(cancelled&&cancelled->load())throw std::runtime_error("Scan cancelled");if(ec)throw std::runtime_error("Plugin folder enumeration failed");if(++visited>100000)throw std::runtime_error("Plugin folder scan limit reached");auto entry=*it;auto name=juce::String(entry.path().filename().u8string());if(entry.is_symlink(ec)){it.disable_recursion_pending();continue;}if(name.endsWithIgnoreCase(".vst3")){it.disable_recursion_pending();auto canonical=std::filesystem::weakly_canonical(entry.path(),ec);if(ec)continue;if(seen.insert(canonical).second){if(files.size()>=2048)throw std::runtime_error("Too many plugin bundles");files.emplace_back(juce::String(canonical.u8string()));}}}
 }
 return files;
}
}
