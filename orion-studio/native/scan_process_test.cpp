#include "plugin_scan_process.hpp"
#include <cstdlib>
#include <iostream>
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<typename Fn> bool rejected(Fn fn){try{fn();return false;}catch(const std::exception&){return true;}}
void waitForExit(orion::BundleScanner& worker){
 while(worker.running()&&!worker.timedOut())juce::Thread::sleep(10);
 if(worker.running()){worker.cancel();throw std::runtime_error("Fixture worker unexpectedly timed out");}
}
int workerMain(const juce::StringArray& args){
 if(args.size()!=3)return 2;
 juce::File bundle(args[1]),out(args[2]);auto name=bundle.getFileNameWithoutExtension();
 if(name=="hang"){juce::Thread::sleep(30000);return 18;}
 if(name=="failure")std::_Exit(17);
 if(name=="missing")return 0;
 if(name=="malformed")return out.replaceWithText("<ORION_SCAN_RESULT>")?0:3;
 juce::OwnedArray<juce::PluginDescription> found;
 auto* d=new juce::PluginDescription;d->name="Scanner fixture";d->manufacturerName="ORION";d->pluginFormatName="VST3";d->fileOrIdentifier=bundle.getFullPathName();d->uniqueId=42;d->version="1";found.add(d);
 orion::writeScanResult(out,bundle,found);
 if(name=="partial")std::_Exit(19);
 return 0;
}
}
int main(int argc,char** argv){
 try{
  juce::StringArray args;for(int i=1;i<argc;++i)args.add(juce::String::fromUTF8(argv[i]));
  if(!args.isEmpty()&&args[0]=="--orion-vst3-scan-worker")return workerMain(args);
  const auto self=juce::File::getSpecialLocation(juce::File::currentExecutableFile);
  auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("orion scanner test "+juce::Uuid().toString());
  require(root.createDirectory().wasOk(),"Cannot create fixture root");
  struct Cleanup{juce::File root;~Cleanup(){root.deleteRecursively();}} cleanup{root};
  auto file=[&](const char* name){return root.getChildFile(juce::String(name)+".vst3");};
  {orion::BundleScanner good(file("good"),self,10000);waitForExit(good);auto result=good.result();require(result.size()==1&&result[0].fileOrIdentifier==file("good").getFullPathName(),"Valid worker result rejected");}
  for(auto name:{"failure","missing","malformed","partial"}){
   orion::BundleScanner bad(file(name),self,10000);waitForExit(bad);require(rejected([&]{bad.result();}),"Failed, missing or partial result accepted");
  }
  {orion::BundleScanner hung(file("hang"),self,1000);while(!hung.timedOut()&&hung.running())juce::Thread::sleep(10);require(hung.timedOut()&&hung.running(),"Hang fixture did not reach deadline");require(hung.cancel()&&!hung.running(),"Timed-out process not terminated");require(rejected([&]{hung.result();}),"Timed-out result accepted");}
  {orion::BundleScanner cancelled(file("hang"),self,10000);require(cancelled.cancel()&&!cancelled.running(),"Cancellation failed");require(rejected([&]{cancelled.result();}),"Cancelled result accepted");}
  require(rejected([&]{orion::BundleScanner missing(file("good"),root.getChildFile("missing-executable"),1000);}),"Missing worker executable accepted");
  if(args.size()==1){
   juce::ChildProcess studio;juce::StringArray command{args[0],"--orion-vst3-scan-worker"};
   require(studio.start(command,0),"Cannot start desktop worker");
   if(!studio.waitForProcessToFinish(10000)){studio.kill();studio.waitForProcessToFinish(500);throw std::runtime_error("Invalid desktop worker invocation did not exit");}
   require(studio.getExitCode()==2,"Invalid desktop worker did not return protocol exit code 2");
  }
  std::cout<<"Scanner process fixtures passed: result, abrupt failure, missing/malformed/partial output, timeout, cancellation, launch validation\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
