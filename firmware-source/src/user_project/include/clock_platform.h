#pragma once
#include "clock_model.h"

class ClockPlatform {
 public:
  virtual ~ClockPlatform() = default;
  virtual ClockSample sample() = 0;
  virtual bool loadAlarm(ClockSettings& settings) = 0;
  virtual bool saveAlarm(const ClockSettings& settings) = 0;
};

// Explicit Europe/Berlin conversion, without changing the basis software's TZ.
ClockSample berlinTime(int64_t utcSeconds, uint64_t monotonicMs);
