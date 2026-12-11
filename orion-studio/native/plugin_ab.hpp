#pragma once
#include <array>
#include <string>
#include <stdexcept>
namespace orion {
constexpr size_t pluginStateLimit=8*1024*1024, pluginRawStateLimit=6*1024*1024;
// Empty string means no stored comparison state. State contents are opaque to the core.
struct PluginAB {
 std::array<std::string,2> states;
 bool has(int i)const{return i>=0&&i<2&&!states[size_t(i)].empty();}
 void store(int i,std::string state){if(i<0||i>1||state.empty()||state.size()>pluginStateLimit)throw std::runtime_error("Invalid plugin comparison state");states[size_t(i)]=std::move(state);}
 void clear(int i){if(i<0||i>1)throw std::runtime_error("Invalid comparison slot");states[size_t(i)].clear();}
 const std::string& recall(int i)const{if(!has(i))throw std::runtime_error("No stored plugin state");return states[size_t(i)];}
};
inline void validatePluginAB(const PluginAB& ab){for(auto& state:ab.states)if(state.size()>pluginStateLimit)throw std::runtime_error("Plugin comparison state exceeds size limit");}
}
