#pragma once
#include <string>
namespace orion {
enum class RecallItem {Empty,Ready,Deferred,Unavailable};
constexpr RecallItem recallItem(bool instance,bool deferred,bool ready)noexcept{
 return deferred?RecallItem::Deferred:!instance?RecallItem::Empty:ready?RecallItem::Ready:RecallItem::Unavailable;
}

inline bool recallVersionDiffers(const std::string& saved,const std::string& installed) noexcept{return !saved.empty()&&!installed.empty()&&saved!=installed;}
constexpr bool recallBaselineAllowed(bool saved,bool acknowledged,bool relinked) noexcept{return saved&&acknowledged&&!relinked;}
constexpr bool recallTimedOut(double now,double started) noexcept{return now-started>15000.;}
}
