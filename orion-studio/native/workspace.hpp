#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <stdexcept>
namespace orion {
enum class Workspace {Session,Sources,Recording,Takes,Mixing,Mastering,Equipment};
constexpr std::array<const char*,7> workspaceNames{"Session","Sources","Recording","Takes / audio","Mixing","Mastering","Equipment"};
struct WorkspaceLayout {int composerHeight=0,nativeHeight=0;};
inline WorkspaceLayout workspaceLayout(int height,bool embedded,bool expanded){
 if(height<0)throw std::runtime_error("Invalid workspace height");
 if(!embedded)return {0,height};
 // Preserve an always-visible embedded editor and enough native control rows.
 int native=expanded?std::min(220,height):std::min(430,height);
 return {height-native,native};
}
}
