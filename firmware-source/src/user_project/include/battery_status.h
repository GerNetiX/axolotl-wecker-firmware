#pragma once
#include <cstdint>

enum class BatteryCharge { unknown, charging, notCharging };
struct BatteryStatus {
  bool monitoring = false, voltageValid = false;
  uint16_t millivolts = 0;
  uint8_t percent = 0;
  BatteryCharge charge = BatteryCharge::unknown;
};
inline bool operator==(const BatteryStatus& a, const BatteryStatus& b) {
  return a.monitoring==b.monitoring && a.voltageValid==b.voltageValid &&
      a.millivolts==b.millivolts && a.percent==b.percent && a.charge==b.charge;
}
// Approximate single-cell 3.7 V Li-poly state of charge, not a fuel gauge.
inline BatteryStatus batteryFromMillivolts(int mv) {
  BatteryStatus status; status.monitoring = true;
  if (mv < 2500 || mv > 4350) return status;
  status.voltageValid = true; status.millivolts = static_cast<uint16_t>(mv);
  constexpr int volts[] = {3300,3500,3600,3700,3750,3800,3850,3900,4000,4100,4200};
  constexpr int levels[] = {0,5,10,20,30,40,50,60,75,90,100};
  if (mv <= volts[0]) return status;
  status.percent = 100;
  for (unsigned i=1;i<sizeof(volts)/sizeof(volts[0]);++i) {
    if (mv <= volts[i]) {
      status.percent = levels[i-1] + (mv-volts[i-1])*(levels[i]-levels[i-1])/(volts[i]-volts[i-1]);
      break;
    }
  }
  return status;
}
