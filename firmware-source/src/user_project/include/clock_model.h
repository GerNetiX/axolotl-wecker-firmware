#pragma once
#include <cstdint>
#include <array>
#include <cstddef>
#include "alarm_tones.h"

struct AlarmSchedule {
  uint8_t hour = 7;
  uint8_t minute = 0;
  bool enabled = false;
  AlarmTone tone = AlarmTone::noteBlock;
  uint8_t weekdays = 0x7f; // Monday bit 0, Sunday bit 6.
  bool flashLeds = false, wagTail = false;
  bool valid() const { return hour < 24 && minute < 60 && weekdays < 128 && AlarmTones::valid(tone); }
};

struct ClockSettings {
  static constexpr size_t alarmCount = 4;
  std::array<AlarmSchedule, alarmCount> alarms{};
  uint8_t volume = 60;
  bool valid() const {
    for (const auto& alarm : alarms) if (!alarm.valid()) return false;
    return volume <= 100;
  }
};

struct ClockSample {
  bool valid = false;
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  int dayKey = 0;
  int64_t utcSeconds = 0;
  uint64_t monotonicMs = 0;
};

inline int mondayWeekday(const ClockSample& now) {
  constexpr int offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
  if(!now.valid || now.month<1 || now.month>12) return 0;
  int year=now.year-(now.month<3);
  return (year+year/4-year/100+year/400+offsets[now.month-1]+now.day+6)%7;
}

enum class AlarmPhase { idle, ringing, snoozed };

class ClockModel {
 public:
  static constexpr uint64_t snoozeMs = 5 * 60 * 1000;
  static constexpr uint64_t alarmLimitMs = 10 * 60 * 1000;
  void restore(const ClockSettings& settings, int lastAlarmDay);
  void configure(const ClockSettings& settings);
  bool update(const ClockSample& now);
  void snooze(uint64_t nowMs);
  void stop();
  uint8_t alarmVolume(uint64_t nowMs) const;
  const ClockSettings& settings() const { return settings_; }
  AlarmPhase phase() const;
  bool flashLeds() const { for(size_t i=0;i<alarms_.size();++i) if(alarms_[i].phase==AlarmPhase::ringing && settings_.alarms[i].flashLeds)return true;return false; }
  bool wagTail() const { for(size_t i=0;i<alarms_.size();++i) if(alarms_[i].phase==AlarmPhase::ringing && settings_.alarms[i].wagTail)return true;return false; }
  size_t activeAlarm() const;
  AlarmTone activeTone() const { return settings_.alarms[activeAlarm()].tone; }
  AlarmPhase alarmPhase(size_t index) const { return alarms_[index].phase; }
  int lastAlarmDay() const { return alarms_[activeAlarm()].lastDay; }
  uint64_t snoozeUntilMs() const { return alarms_[activeAlarm()].snoozeUntilMs; }
  static bool night(const ClockSample& now) { return now.valid && (now.hour >= 22 || now.hour < 7); }
 private:
  ClockSettings settings_;
  struct AlarmState {
    AlarmPhase phase = AlarmPhase::idle;
    int lastDay = 0;
    uint64_t ringStartedMs = 0, snoozeUntilMs = 0;
  };
  std::array<AlarmState, ClockSettings::alarmCount> alarms_{};
  ClockSample previous_;
};
