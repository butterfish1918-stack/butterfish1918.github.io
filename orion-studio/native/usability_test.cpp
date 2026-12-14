#include "plugin_discovery.hpp"
#include "plugin_scan_process.hpp"
#include "usability_flow.hpp"
#include "device_profile.hpp"
#include "recent_projects.hpp"
#include <iostream>
int main(){
 auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("orion-discovery-test-"+juce::Uuid().toString());if(!dir.createDirectory().wasOk())return 1;
 try{auto check=[](bool ok){if(!ok)throw std::runtime_error("Usability fixture failed");};juce::PluginDescription instrument;instrument.name="Test Instrument";instrument.manufacturerName="Fixture Vendor";instrument.pluginFormatName="VST3";instrument.fileOrIdentifier=dir.getChildFile("Multi.vst3").getFullPathName();instrument.uniqueId=1001;instrument.isInstrument=true;instrument.version="1";auto effect=instrument;effect.name="Test Effect";effect.uniqueId=1002;effect.isInstrument=false;
  orion::DiscoveryCache cache;cache.put(instrument);cache.put(effect);cache.put(instrument);check(cache.components.size()==2&&!orion::sameComponent(instrument,effect));auto unrelated=effect;unrelated.fileOrIdentifier=dir.getChildFile("Other/Multi.vst3").getFullPathName();check(!orion::sameComponent(effect,unrelated));cache.fail(effect,"Fixture effect failure");check(cache.failure(effect).isNotEmpty()&&cache.failure(instrument).isEmpty());cache.custom.add(dir.getFullPathName());auto path=dir.getChildFile("cache.xml");cache.write(path);orion::DiscoveryCache recalled;recalled.read(path);check(recalled.components.size()==2&&recalled.custom==cache.custom&&orion::sameComponent(recalled.components[0],instrument)&&orion::sameComponent(recalled.components[1],effect));
  check(recalled.failure(effect)=="Fixture effect failure"&&recalled.failure(instrument).isEmpty());recalled.clearFailure(effect);check(recalled.failure(effect).isEmpty());auto stage=recalled;stage.eraseBundle(instrument.fileOrIdentifier);check(stage.components.empty()&&recalled.components.size()==2);check(orion::chainSlotInstrument(0)&&!orion::chainSlotInstrument(9));check(!orion::mayContinueAfterSave(false,false,true));for(int bits=0;bits<8;++bits){bool writing=(bits&1)!=0,awaiting=(bits&2)!=0,pending=(bits&4)!=0;check(orion::sessionSaveHold(writing,awaiting,pending)==(bits!=0));check(orion::mayContinueAfterSave(writing,awaiting,pending)==(bits==5));}
  // Resolve exact cached component without executing a plugin, including multi-component bundles.
  auto bundle=juce::File(instrument.fileOrIdentifier);
  auto installRejected=[&](const orion::DiscoveryCache& c,const juce::File& f,const juce::PluginDescription& d,bool synth){try{orion::cachedInstallDescription(c,f,d,synth);return false;}catch(const std::exception&){return true;}};
  check(orion::sameComponent(orion::cachedInstallDescription(recalled,bundle,instrument,true),instrument));
  check(orion::sameComponent(orion::cachedInstallDescription(recalled,bundle,effect,false),effect));
  check(installRejected(recalled,bundle,instrument,false)&&installRejected(recalled,bundle,effect,true));
  check(installRejected(cache,bundle,effect,false)&&installRejected(recalled,juce::File(unrelated.fileOrIdentifier),effect,false));
  auto changed=instrument;changed.version="2";check(installRejected(recalled,bundle,changed,true));
  auto duplicates=recalled;duplicates.components.push_back(instrument);check(installRejected(duplicates,bundle,instrument,true));
  check(orion::installedComponentMatches(instrument,instrument)&&!orion::installedComponentMatches(instrument,effect)&&!orion::installedComponentMatches(instrument,changed));
  auto wrongFormat=instrument;wrongFormat.pluginFormatName="Other";check(!orion::installedComponentMatches(instrument,wrongFormat));
  auto wrongBundle=instrument;wrongBundle.fileOrIdentifier=unrelated.fileOrIdentifier;check(!orion::installedComponentMatches(instrument,wrongBundle));
  // Worker result protocol: only matching, unique VST3 components are accepted.
  auto scanOutput=dir.getChildFile("result.xml"),scanBundle=juce::File(instrument.fileOrIdentifier);
  juce::OwnedArray<juce::PluginDescription> scanFound;
  scanFound.add(new juce::PluginDescription(instrument));scanFound.add(new juce::PluginDescription(effect));
  orion::writeScanResult(scanOutput,scanBundle,scanFound);auto scanResult=orion::readScanResult(scanOutput,scanBundle);check(scanResult.size()==2&&orion::sameComponent(scanResult[0],instrument)&&orion::sameComponent(scanResult[1],effect));
  auto rejectsScan=[&](const juce::File& bundle){try{orion::readScanResult(scanOutput,bundle);return false;}catch(const std::exception&){return true;}};
  check(rejectsScan(juce::File(unrelated.fileOrIdentifier)));
  check(scanOutput.deleteFile());check(rejectsScan(scanBundle));
  juce::XmlElement duplicate("ORION_SCAN_RESULT");duplicate.setAttribute("bundle",scanBundle.getFullPathName());duplicate.addChildElement(instrument.createXml().release());duplicate.addChildElement(instrument.createXml().release());check(duplicate.writeTo(scanOutput));check(rejectsScan(scanBundle));
  check(scanOutput.deleteFile());check(scanOutput.replaceWithText("<ORION_SCAN_RESULT>"));check(rejectsScan(scanBundle));
  juce::XmlElement device("DEVICESETUP");device.setAttribute("orionProfileVersion",1);device.setAttribute("deviceType","ASIO");device.setAttribute("audioInputDeviceName","MiniFuse");device.setAttribute("audioOutputDeviceName","MiniFuse");device.setAttribute("audioDeviceRate",48000.0);device.setAttribute("audioDeviceBufferSize",256);device.setAttribute("audioDeviceInChans","10");device.setAttribute("audioDeviceOutChans","11");device.setAttribute("orionInputNames","1:Input 2");device.setAttribute("orionOutputNames","0:Left\n1:Right");check(orion::validDeviceProfile(device));auto deviceFile=dir.getChildFile("audio.xml");orion::writeDeviceProfile(deviceFile,device);auto recalledDevice=orion::readDeviceProfile(deviceFile);check(recalledDevice&&orion::sameDeviceProfile(device,*recalledDevice));recalledDevice->setAttribute("deviceType","Windows Audio");check(!orion::sameDeviceProfile(device,*recalledDevice));recalledDevice->setAttribute("deviceType","ASIO");recalledDevice->setAttribute("audioDeviceInChans","1");check(!orion::sameDeviceProfile(device,*recalledDevice));recalledDevice->setAttribute("audioDeviceInChans","111");check(!orion::validDeviceProfile(*recalledDevice));
  auto one=dir.getChildFile("Session A.orion-session"),two=dir.getChildFile("Session B.orion-session"),package=dir.getChildFile("Portable.orion-project");check(one.create().wasOk()&&two.create().wasOk()&&package.create().wasOk());orion::RecentProjects recent;recent.remember(one);recent.remember(two);recent.remember(package);check(recent.entries.size()==2&&recent.entries[0]==package&&recent.entries[1]==two);auto listFile=dir.getChildFile("recent.xml");recent.write(listFile);two.deleteFile();orion::RecentProjects recalledRecent;recalledRecent.read(listFile);check(recalledRecent.entries.size()==2&&recalledRecent.entries[1]==two&&!two.exists());auto history=orion::projectSnapshots(two);check(history.size()==1&&history[0]==one);
  dir.deleteRecursively();std::cout<<"Usability fixtures: multi-component identity, cache round-trip, staged cancellation, isolated scanner result protocol, slot mapping and failed-save gating passed\n";return 0;
 }catch(const std::exception& e){dir.deleteRecursively();std::cerr<<e.what()<<"\n";return 1;}
}
