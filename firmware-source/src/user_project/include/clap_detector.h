#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

// Short impulses only. PCM stays in the audio worker and is never retained.
class ClapDetector {
 public:
  bool process(const int16_t* pcm, size_t count, uint64_t nowMs, bool suppressed) {
    if (!pcm || !count) return false;
    int peak = 0;
    uint64_t magnitude = 0;
    for (size_t i=0;i<count;++i) {
      dc_ += (int32_t(pcm[i])*256-dc_)/256;
      const int value = std::abs(int(pcm[i])-int(dc_/256));
      peak = std::max(peak,value); magnitude += unsigned(value);
    }
    const unsigned mean = magnitude/count;
    if (!started_) { started_=true; warmUntil_=nowMs+500; quietSince_=nowMs; }
    if (suppressed || nowMs < warmUntil_ || nowMs < blockedUntil_) {
      active_=false; quietSince_=nowMs; noise_ += (int(mean)-int(noise_))/16;
      return false;
    }
    const bool loud = unsigned(peak) > std::max(2500u,noise_*8) && mean > std::max(120u,noise_*3);
    if (loud) {
      if (!active_) {
        active_=true; pulseSince_=nowMs;
        candidate_=nowMs-quietSince_>=100;
      }
      lastLoud_=nowMs;
      if (nowMs-pulseSince_>80) candidate_=false;
      return false;
    }
    if (active_) {
      if (nowMs-lastLoud_<20) return false;
      active_=false; quietSince_=nowMs;
      if (candidate_ && lastLoud_-pulseSince_<=80) {
        blockedUntil_=nowMs+1200; return true;
      }
    }
    noise_ = unsigned(std::max(20,int(noise_)+(int(mean)-int(noise_))/32));
    return false;
  }
 private:
  int32_t dc_ = 0;
  unsigned noise_ = 80;
  uint64_t warmUntil_=0, quietSince_=0, pulseSince_=0, lastLoud_=0, blockedUntil_=0;
  bool started_=false, active_=false, candidate_=false;
};
