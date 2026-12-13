#pragma once
#include <juce_core/juce_core.h>
#include <cmath>
#include <stdexcept>
namespace orion {
inline bool validDeviceProfile(const juce::XmlElement& x){
 if(!x.hasTagName("DEVICESETUP")||x.getIntAttribute("orionProfileVersion")!=1)return false;
 auto type=x.getStringAttribute("deviceType"),in=x.getStringAttribute("audioInputDeviceName"),out=x.getStringAttribute("audioOutputDeviceName");
 auto rate=x.getDoubleAttribute("audioDeviceRate");auto block=x.getIntAttribute("audioDeviceBufferSize");
 if(type.isEmpty()||out.isEmpty()||type.length()>512||in.length()>1024||out.length()>1024||!std::isfinite(rate)||rate<8000||rate>192000||block<1||block>65536)return false;
 for(auto key:{"audioDeviceInChans","audioDeviceOutChans"}){
  auto bits=x.getStringAttribute(key);if(bits.isEmpty()||bits.length()>256||bits.containsOnly("01")==false)return false;
  int count=0;for(auto c:bits)if(c=='1')++count;
  if(juce::String(key)=="audioDeviceOutChans"?count!=2:count>2||(count>0&&in.isEmpty()))return false;
 }
 return x.hasAttribute("orionInputNames")&&x.hasAttribute("orionOutputNames")&&x.getStringAttribute("orionInputNames").length()<8192&&x.getStringAttribute("orionOutputNames").length()<8192;
}
inline bool sameDeviceProfile(const juce::XmlElement& a,const juce::XmlElement& b){
 if(!validDeviceProfile(a)||!validDeviceProfile(b))return false;
 for(auto key:{"deviceType","audioInputDeviceName","audioOutputDeviceName","audioDeviceInChans","audioDeviceOutChans","orionInputNames","orionOutputNames"})if(a.getStringAttribute(key)!=b.getStringAttribute(key))return false;
 return a.getDoubleAttribute("audioDeviceRate")==b.getDoubleAttribute("audioDeviceRate")&&a.getIntAttribute("audioDeviceBufferSize")==b.getIntAttribute("audioDeviceBufferSize");
}
inline std::unique_ptr<juce::XmlElement> readDeviceProfile(const juce::File& file){
 if(!file.exists())return {};if(!file.existsAsFile()||file.getSize()<1||file.getSize()>65536)throw std::runtime_error("Invalid audio device profile size");
 auto x=juce::XmlDocument::parse(file);if(!x||!validDeviceProfile(*x))throw std::runtime_error("Invalid audio device profile");return x;
}
inline void writeDeviceProfile(const juce::File& file,const juce::XmlElement& x){
 if(!validDeviceProfile(x)||!file.getParentDirectory().createDirectory().wasOk())throw std::runtime_error("Cannot save audio device profile");
 juce::TemporaryFile tmp(file);if(!x.writeTo(tmp.getFile())||!tmp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize audio device profile");
}
}
