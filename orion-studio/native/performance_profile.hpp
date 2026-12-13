#pragma once
#include "audio_health.hpp"
#include "audio_clip.hpp"
#include <array>
namespace orion {
// Stable per-track clip order; fixed storage and no allocation in the audio callback.
struct ClipTrackIndex{
 std::array<std::array<size_t,clipLimit>,16> indices{};
 std::array<size_t,16> counts{};
 template<class Track> bool build(size_t count,Track track)noexcept{
  counts.fill(0);if(count>clipLimit)return false;
  for(size_t i=0;i<count;++i){int t=track(i);if(t<0||t>=16){counts.fill(0);return false;}indices[size_t(t)][counts[size_t(t)]++]=i;}return true;
 }
};
enum class AudioStage:size_t{Setup,Instruments,Acoustics,Recording,Takes,Mixing,Master,Count};
constexpr size_t audioStageCount=size_t(AudioStage::Count);
constexpr std::array<const char*,audioStageCount> audioStageNames{"Setup / latency checks","Instrument layers / routing","Room / spill","Recording strips / tape","Audio clips / alignment","Channel / group mix","Master / final checks"};
struct StageCounter{
 std::atomic<uint64_t> count{0},total{0},peak{0};
 void add(uint64_t micros)noexcept{total.fetch_add(micros,std::memory_order_relaxed);count.fetch_add(1,std::memory_order_relaxed);auto p=peak.load(std::memory_order_relaxed);while(p<micros&&!peak.compare_exchange_weak(p,micros,std::memory_order_relaxed)){}}
 void reset()noexcept{count=0;total=0;peak=0;}
};
struct StageProfiler{
 std::array<StageCounter,audioStageCount> stages;uint64_t sequence=0;
 void reset()noexcept{for(auto& s:stages)s.reset();}
};
struct ProfileBlock{
 using Clock=std::chrono::steady_clock;StageProfiler& profile;bool sampled;Clock::time_point begin{};
 explicit ProfileBlock(StageProfiler& p)noexcept:profile(p),sampled((p.sequence++&15u)==0){if(sampled)begin=Clock::now();}
 void mark(AudioStage stage)noexcept{if(!sampled)return;auto now=Clock::now();auto us=std::chrono::duration_cast<std::chrono::microseconds>(now-begin).count();profile.stages[size_t(stage)].add(uint64_t(std::max<int64_t>(0,us)));begin=now;}
};
}
