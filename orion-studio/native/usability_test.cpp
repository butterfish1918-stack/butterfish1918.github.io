#include "plugin_discovery.hpp"
#include "usability_flow.hpp"
#include <iostream>
int main(){
 auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("orion-discovery-test-"+juce::Uuid().toString());if(!dir.createDirectory().wasOk())return 1;
 try{auto check=[](bool ok){if(!ok)throw std::runtime_error("Usability fixture failed");};juce::PluginDescription instrument;instrument.name="Test Instrument";instrument.manufacturerName="Fixture Vendor";instrument.pluginFormatName="VST3";instrument.fileOrIdentifier=dir.getChildFile("Multi.vst3").getFullPathName();instrument.uniqueId=1001;instrument.isInstrument=true;instrument.version="1";auto effect=instrument;effect.name="Test Effect";effect.uniqueId=1002;effect.isInstrument=false;
  orion::DiscoveryCache cache;cache.put(instrument);cache.put(effect);cache.put(instrument);check(cache.components.size()==2&&!orion::sameComponent(instrument,effect));auto unrelated=effect;unrelated.fileOrIdentifier=dir.getChildFile("Other/Multi.vst3").getFullPathName();check(!orion::sameComponent(effect,unrelated));cache.custom.add(dir.getFullPathName());auto path=dir.getChildFile("cache.xml");cache.write(path);orion::DiscoveryCache recalled;recalled.read(path);check(recalled.components.size()==2&&recalled.custom==cache.custom&&orion::sameComponent(recalled.components[0],instrument)&&orion::sameComponent(recalled.components[1],effect));
  auto stage=recalled;stage.eraseBundle(instrument.fileOrIdentifier);check(stage.components.empty()&&recalled.components.size()==2);check(orion::chainSlotInstrument(0)&&!orion::chainSlotInstrument(9));check(!orion::mayContinueAfterSave(false,false,true));
  dir.deleteRecursively();std::cout<<"Usability fixtures: multi-component identity, cache round-trip, staged cancellation, slot mapping and failed-save gating passed\n";return 0;
 }catch(const std::exception& e){dir.deleteRecursively();std::cerr<<e.what()<<"\n";return 1;}
}
