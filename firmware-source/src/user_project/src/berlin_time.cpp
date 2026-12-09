#include "clock_platform.h"
#include <ctime>

namespace {
int weekday(int year, int month, int day) {
  constexpr int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (month < 3) --year;
  return (year + year / 4 - year / 100 + year / 400 + offsets[month - 1] + day) % 7;
}
}

ClockSample berlinTime(int64_t utcSeconds, uint64_t monotonicMs) {
  ClockSample sample;
  sample.utcSeconds = utcSeconds;
  sample.monotonicMs = monotonicMs;
  if (utcSeconds < 1767225600LL || utcSeconds >= 4102444800LL) return sample;
  std::time_t utc = static_cast<std::time_t>(utcSeconds);
  std::tm date{};
  if (gmtime_r(&utc, &date) == nullptr) return sample;
  const int year = date.tm_year + 1900;
  const int month = date.tm_mon + 1;
  const int lastSunday = 31 - weekday(year, month, 31);
  const bool summer = (month > 3 && month < 10) ||
      (month == 3 && (date.tm_mday > lastSunday || (date.tm_mday == lastSunday && date.tm_hour >= 1))) ||
      (month == 10 && (date.tm_mday < lastSunday || (date.tm_mday == lastSunday && date.tm_hour < 1)));
  const std::time_t local = utc + (summer ? 7200 : 3600);
  if (gmtime_r(&local, &date) == nullptr) return sample;
  sample.valid = true;
  sample.year = date.tm_year + 1900;
  sample.month = date.tm_mon + 1;
  sample.day = date.tm_mday;
  sample.hour = date.tm_hour;
  sample.minute = date.tm_min;
  sample.second = date.tm_sec;
  sample.dayKey = sample.year * 10000 + sample.month * 100 + sample.day;
  return sample;
}
