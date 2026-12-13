#include "release_update_io.hpp"
#include <iostream>
int main(){
 auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ORION-updater-"+juce::Uuid().toString());if(!root.createDirectory().wasOk())return 1;
 try{
  auto check=[](bool ok){if(!ok)throw std::runtime_error("Update fixture failed");};
  std::string bytes="abc";juce::MemoryInputStream in(bytes.data(),bytes.size(),false);orion::UpdateTransfer t;t.total=3;auto file=root.getChildFile("fixture.exe");orion::copyUpdateStream(in,file,t);
  orion::VerifiedInstaller ready{file,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",3};orion::verifyDownloadedInstaller(ready);check(t.received==3);
  check(file.replaceWithText("abd"));bool rejected=false;try{orion::verifyDownloadedInstaller(ready);}catch(...){rejected=true;}check(rejected);
  juce::MemoryInputStream shortInput(bytes.data(),bytes.size(),false);orion::UpdateTransfer shortTransfer;shortTransfer.total=4;rejected=false;try{orion::copyUpdateStream(shortInput,root.getChildFile("short.part"),shortTransfer);}catch(...){rejected=true;}check(rejected);
  juce::MemoryInputStream longInput(bytes.data(),bytes.size(),false);orion::UpdateTransfer longTransfer;longTransfer.total=2;rejected=false;try{orion::copyUpdateStream(longInput,root.getChildFile("long.part"),longTransfer);}catch(...){rejected=true;}check(rejected);
  juce::MemoryInputStream cancelled(bytes.data(),bytes.size(),false);orion::UpdateTransfer stop;stop.total=3;stop.cancel=true;rejected=false;try{orion::copyUpdateStream(cancelled,root.getChildFile("cancel.part"),stop);}catch(...){rejected=true;}check(rejected);
  root.deleteRecursively();std::cout<<"Update transfer: exact SHA-256, tampered file, short/long download and cancellation passed\n";return 0;
 }catch(const std::exception& e){root.deleteRecursively();std::cerr<<e.what()<<"\n";return 1;}
}
