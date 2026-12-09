#pragma once
#include "clock_platform.h"
class ProjectClock {
 public:
  ClockSample sample();
  int rssi() const { return rssi_; }
  bool connected() const { return connected_; }
 private:
  int rssi_=-127;
  bool started_ = false, connected_ = false;
  uint64_t nextAttemptMs_ = 0;
};
