#pragma once
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace orion {
inline uint64_t deviceMillis() noexcept{return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
inline bool validDeviceFormat(double rate,int block,int inputs,int outputs) noexcept{return std::isfinite(rate)&&rate>=8000&&rate<=192000&&block>=1&&block<=65536&&inputs>=0&&inputs<=2&&outputs==2;}
inline uint64_t deviceTimeout(double rate,int block) noexcept{return std::isfinite(rate)&&rate>=8000&&rate<=192000&&block>0&&block<=65536?std::max<uint64_t>(1000,uint64_t(std::ceil(8000.*block/rate))):1000;}
struct DeviceWatch{
 std::atomic<bool> prepared{false},stalled{false},notice{false};
 std::atomic<uint64_t> last{0},starts{0},stops{0},stalls{0};
 std::atomic<uint64_t> timeout{1000};
 void begin(uint64_t now,double rate,int block,bool valid) noexcept{timeout=deviceTimeout(rate,block);last=now;stalled=false;prepared=valid;++starts;if(!valid)notice=true;}
 void end() noexcept{if(prepared.exchange(false)){++stops;notice=true;}stalled=false;}
 // A returning callback must latch an outage even if the UI timer never observed it.
 bool flagStall() noexcept{if(stalled.exchange(true))return false;++stalls;notice=true;return true;}
 void beat(uint64_t now) noexcept{if(overdue(now))flagStall();last.store(now,std::memory_order_relaxed);}
 bool overdue(uint64_t now)const noexcept{auto t=last.load();return prepared.load()&&now>=t&&now-t>timeout.load();}
 bool poll(uint64_t now) noexcept{if(!overdue(now)){stalled=false;return false;}return flagStall();}
 bool ready(uint64_t now)const noexcept{return prepared.load()&&!overdue(now)&&!stalled.load()&&!notice.load();}
};
}
