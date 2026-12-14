#pragma once
#include "plugin_discovery.hpp"
#include <juce_core/juce_core.h>
namespace orion {
constexpr int scanTimeoutMs=60000;
constexpr int scanComponentLimit=512;
constexpr int scanResultLimit=4*1024*1024;
inline void writeScanResult(const juce::File& output,const juce::File& bundle,const juce::OwnedArray<juce::PluginDescription>& found){
 if(found.isEmpty()||found.size()>scanComponentLimit)throw std::runtime_error("No VST3 components or component limit exceeded");
 juce::XmlElement xml("ORION_SCAN_RESULT");xml.setAttribute("bundle",bundle.getFullPathName());
 for(auto* d:found){if(d->fileOrIdentifier!=bundle.getFullPathName()||d->pluginFormatName!="VST3")throw std::runtime_error("Unexpected scanner component identity");xml.addChildElement(d->createXml().release());}
 if(output.exists()||!xml.writeTo(output))throw std::runtime_error("Cannot write isolated scan result");
}
inline std::vector<juce::PluginDescription> readScanResult(const juce::File& output,const juce::File& bundle){
 if(!output.existsAsFile()||output.getSize()<1||output.getSize()>scanResultLimit||std::filesystem::is_symlink(std::filesystem::u8path(output.getFullPathName().toStdString())))throw std::runtime_error("Missing or invalid scanner output");
 auto xml=juce::XmlDocument::parse(output);if(!xml||!xml->hasTagName("ORION_SCAN_RESULT")||xml->getStringAttribute("bundle")!=bundle.getFullPathName())throw std::runtime_error("Scanner output bundle mismatch");
 std::vector<juce::PluginDescription> result;
 for(auto* element:xml->getChildIterator()){juce::PluginDescription d;if(result.size()>=scanComponentLimit||!d.loadFromXml(*element)||d.fileOrIdentifier!=bundle.getFullPathName()||d.pluginFormatName!="VST3"||d.name.isEmpty()||std::any_of(result.begin(),result.end(),[&](const auto& old){return sameComponent(old,d);}))throw std::runtime_error("Invalid or duplicate scanner component");result.push_back(std::move(d));}
 if(result.empty())throw std::runtime_error("Scanner returned no components");return result;
}
// Invoked before constructing Player: no device, project, or library is opened.
inline int runScannerWorker(const juce::StringArray& args) noexcept {
 try{
  if(args.size()!=3||!juce::File::isAbsolutePath(args[1])||!juce::File::isAbsolutePath(args[2]))return 2;
  juce::File bundle(args[1]),output(args[2]);if(!bundle.exists()||!bundle.hasFileExtension("vst3")||output.getFileName()!="result.xml"||!output.getParentDirectory().getFileName().startsWith("orion-vst3-scan-")||!output.getParentDirectory().isDirectory()||output.exists())return 2;
  juce::AudioPluginFormatManager formats;juce::addDefaultFormatsToManager(formats);juce::OwnedArray<juce::PluginDescription> found;
  for(int i=0;i<formats.getNumFormats();++i){auto* fmt=formats.getFormat(i);if(fmt->getName()=="VST3")fmt->findAllTypesForFile(found,bundle.getFullPathName());}
  writeScanResult(output,bundle,found);return 0;
 }catch(...){return 3;}
}
class BundleScanner {
 juce::ChildProcess process;juce::File directory,output;uint32_t started=0;int timeoutMs=scanTimeoutMs;bool launched=false;
public:
 const juce::File bundle;
 explicit BundleScanner(const juce::File& file):BundleScanner(file,juce::File::getSpecialLocation(juce::File::currentExecutableFile),scanTimeoutMs){}
 // Explicit executable and deadline allow deterministic process tests without exposing fixture modes in the studio.
 BundleScanner(const juce::File& file,const juce::File& executable,int deadlineMs):timeoutMs(deadlineMs),bundle(file){
  if(deadlineMs<1||deadlineMs>scanTimeoutMs||!executable.existsAsFile())throw std::runtime_error("Invalid isolated scanner configuration");
  directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("orion-vst3-scan-"+juce::Uuid().toString());
  if(directory.exists()||!directory.createDirectory().wasOk())throw std::runtime_error("Cannot create isolated scan directory");output=directory.getChildFile("result.xml");
  juce::StringArray args{executable.getFullPathName(),"--orion-vst3-scan-worker",bundle.getFullPathName(),output.getFullPathName()};
  if(!process.start(args,0)){directory.deleteRecursively();throw std::runtime_error("Cannot start isolated VST3 scanner");}launched=true;started=juce::Time::getMillisecondCounter();
 }
 ~BundleScanner(){if(cancel())directory.deleteRecursively();}
 BundleScanner(const BundleScanner&)=delete;BundleScanner& operator=(const BundleScanner&)=delete;
 bool running(){return launched&&process.isRunning();}
 bool timedOut()const{return uint32_t(juce::Time::getMillisecondCounter()-started)>=uint32_t(timeoutMs);}
 bool cancel(){if(!running())return true;if(!process.kill())return !running();return process.waitForProcessToFinish(500)&&!running();}
 std::vector<juce::PluginDescription> result(){if(running())throw std::runtime_error("Scanner still running");if(process.getExitCode()!=0)throw std::runtime_error("Isolated VST3 scanner failed or crashed (exit "+std::to_string(process.getExitCode())+")");return readScanResult(output,bundle);}
};
}
