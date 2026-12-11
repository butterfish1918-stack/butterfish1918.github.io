#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cmath>
namespace orion {
struct AudioHealth {
 std::atomic<uint64_t> callbacks{0},lockMisses{0},missedFrames{0},overBudget{0},invalidBlocks{0},pluginFaults{0},lastMicros{0},worstMicros{0};
 void reset()noexcept{callbacks=0;lockMisses=0;missedFrames=0;overBudget=0;invalidBlocks=0;pluginFaults=0;lastMicros=0;worstMicros=0;}
 void timing(uint64_t micros,int frames,double rate)noexcept{
  callbacks.fetch_add(1,std::memory_order_relaxed);lastMicros.store(micros,std::memory_order_relaxed);
  auto old=worstMicros.load(std::memory_order_relaxed);while(old<micros&&!worstMicros.compare_exchange_weak(old,micros,std::memory_order_relaxed)){}
  if(frames>0&&std::isfinite(rate)&&rate>0&&double(micros)>frames*1000000.0/rate)overBudget.fetch_add(1,std::memory_order_relaxed);
 }
 void miss(int frames)noexcept{lockMisses.fetch_add(1,std::memory_order_relaxed);if(frames>0)missedFrames.fetch_add(uint64_t(frames),std::memory_order_relaxed);}
};
struct CallbackTimer {
 AudioHealth& health;int frames;double rate;
 std::chrono::steady_clock::time_point begin=std::chrono::steady_clock::now();
 ~CallbackTimer()noexcept{auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count();health.timing(uint64_t(us<0?0:us),frames,rate);}
};
}
