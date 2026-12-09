#include "clock_model.h"
#include <algorithm>

void ClockModel::restore(const ClockSettings& settings, int lastAlarmDay) {
  settings_ = settings.valid() ? settings : ClockSettings{};
  alarms_ = {};
  for (auto& alarm : alarms_) alarm.lastDay = std::max(lastAlarmDay, 0);
  previous_ = {};
}

void ClockModel::configure(const ClockSettings& settings) {
  if (!settings.valid()) return;
  bool scheduleChanged = false;
  for (size_t i = 0; i < alarms_.size(); ++i) {
    const auto& before = settings_.alarms[i];
    const auto& after = settings.alarms[i];
    scheduleChanged |= before.hour != after.hour || before.minute != after.minute || before.enabled != after.enabled || before.weekdays != after.weekdays;
  }
  settings_ = settings;
  // Changing only a sound or volume must not drop an imminent minute transition.
  if (scheduleChanged) previous_ = {};
  for (size_t i = 0; i < alarms_.size(); ++i) {
    if (!settings_.alarms[i].enabled) {
      alarms_[i].phase = AlarmPhase::idle;
      alarms_[i].snoozeUntilMs = 0;
    }
  }
}

bool ClockModel::update(const ClockSample& now) {
  bool started = false;
  const int64_t delta = now.utcSeconds - previous_.utcSeconds;
  const bool crossedMinute = now.dayKey != previous_.dayKey || now.hour != previous_.hour || now.minute != previous_.minute;
  for (size_t i = 0; i < alarms_.size(); ++i) {
    auto& alarm = alarms_[i];
    const auto& schedule = settings_.alarms[i];
    if (alarm.phase == AlarmPhase::ringing && now.monotonicMs - alarm.ringStartedMs >= alarmLimitMs)
      alarm.phase = AlarmPhase::idle;
    if (alarm.phase == AlarmPhase::snoozed && now.monotonicMs >= alarm.snoozeUntilMs) {
      alarm.phase = AlarmPhase::ringing;
      alarm.ringStartedMs = now.monotonicMs;
      started = true;
    }
    if (alarm.phase == AlarmPhase::idle && schedule.enabled && now.valid && previous_.valid &&
        delta > 0 && delta <= 90 && crossedMinute && now.dayKey > alarm.lastDay &&
        now.hour == schedule.hour && now.minute == schedule.minute && (schedule.weekdays & (1<<mondayWeekday(now)))) {
      alarm.lastDay = now.dayKey;
      alarm.phase = AlarmPhase::ringing;
      alarm.ringStartedMs = now.monotonicMs;
      started = true;
    }
  }
  previous_ = now;
  return started;
}

AlarmPhase ClockModel::phase() const {
  for (const auto& alarm : alarms_) if (alarm.phase == AlarmPhase::ringing) return AlarmPhase::ringing;
  for (const auto& alarm : alarms_) if (alarm.phase == AlarmPhase::snoozed) return AlarmPhase::snoozed;
  return AlarmPhase::idle;
}

size_t ClockModel::activeAlarm() const {
  const auto current = phase();
  if (current == AlarmPhase::snoozed) {
    size_t first = 0;
    for (size_t i = 0; i < alarms_.size(); ++i)
      if (alarms_[i].phase == current && (alarms_[first].phase != current || alarms_[i].snoozeUntilMs < alarms_[first].snoozeUntilMs)) first = i;
    return first;
  }
  for (size_t i = 0; i < alarms_.size(); ++i) if (alarms_[i].phase == current) return i;
  return 0;
}

void ClockModel::snooze(uint64_t nowMs) {
  // Acknowledge all currently ringing schedules together; other snoozes keep their deadline.
  for (auto& alarm : alarms_) if (alarm.phase == AlarmPhase::ringing) {
    alarm.phase = AlarmPhase::snoozed;
    alarm.snoozeUntilMs = nowMs + snoozeMs;
  }
}

void ClockModel::stop() {
  for (auto& alarm : alarms_) if (alarm.phase == AlarmPhase::ringing) {
    alarm.phase = AlarmPhase::idle;
    alarm.snoozeUntilMs = 0;
  }
}

uint8_t ClockModel::alarmVolume(uint64_t) const {
  // The selected volume has the same meaning for preview and a real alarm.
  return phase() == AlarmPhase::ringing ? settings_.volume : 0;
}
