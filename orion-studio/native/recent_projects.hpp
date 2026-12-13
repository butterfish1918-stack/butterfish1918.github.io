#pragma once
#include <juce_core/juce_core.h>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <stdexcept>
namespace orion {
inline bool projectFileType(const juce::File& f){return f.hasFileExtension("orion-session")||f.hasFileExtension("orion-project");}
inline bool recentSameProject(const juce::File& a,const juce::File& b){return a.hasFileExtension("orion-session")&&b.hasFileExtension("orion-session")?a.getParentDirectory()==b.getParentDirectory():a==b;}
struct RecentProjects{
 std::vector<juce::File> entries;static constexpr size_t limit=24;
 void remember(const juce::File& f){if(!projectFileType(f)||!f.existsAsFile())return;entries.erase(std::remove_if(entries.begin(),entries.end(),[&](auto& old){return recentSameProject(old,f);}),entries.end());entries.insert(entries.begin(),f);if(entries.size()>limit)entries.resize(limit);}
 void read(const juce::File& file){entries.clear();if(!file.exists())return;if(!file.existsAsFile()||file.getSize()>262144)throw std::runtime_error("Invalid recent project list");auto x=juce::XmlDocument::parse(file);if(!x||!x->hasTagName("ORION_RECENT")||x->getIntAttribute("version")!=1)throw std::runtime_error("Invalid recent project list");for(auto* child:x->getChildWithTagNameIterator("PROJECT")){auto p=child->getStringAttribute("path");if(p.length()>4096||!juce::File::isAbsolutePath(p))continue;juce::File f(p);if(projectFileType(f)&&std::none_of(entries.begin(),entries.end(),[&](auto& old){return recentSameProject(old,f);}))entries.push_back(f);if(entries.size()>=limit)break;}}
 void write(const juce::File& file)const{if(!file.getParentDirectory().createDirectory().wasOk())throw std::runtime_error("Cannot create recent project directory");juce::XmlElement x("ORION_RECENT");x.setAttribute("version",1);for(auto& f:entries)x.createNewChildElement("PROJECT")->setAttribute("path",f.getFullPathName());juce::TemporaryFile tmp(file);if(!x.writeTo(tmp.getFile())||!tmp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot save recent projects");}
};
inline std::vector<juce::File> projectSnapshots(const juce::File& project){
 if(!project.hasFileExtension("orion-session"))return project.existsAsFile()?std::vector<juce::File>{project}:std::vector<juce::File>{};
 std::vector<juce::File> result;auto root=project.getParentDirectory();if(!root.isDirectory())return result;
 auto p=std::filesystem::u8path(root.getFullPathName().toStdString());if(std::filesystem::is_symlink(p))throw std::runtime_error("Project folder is a symbolic link");
 size_t inspected=0;for(auto& e:std::filesystem::directory_iterator(p)){if(++inspected>20000)throw std::runtime_error("Folder contains too many entries; use Browse files");if(e.is_symlink()||!e.is_regular_file())continue;juce::File f(juce::String(e.path().u8string()));if(f.hasFileExtension("orion-session"))result.push_back(f);}
 std::sort(result.begin(),result.end(),[](auto& a,auto& b){auto at=a.getLastModificationTime(),bt=b.getLastModificationTime();return at!=bt?at>bt:a.getFileName()>b.getFileName();});if(result.size()>200)result.resize(200);return result;
}
}
