#pragma once
#include "board_adapter.h"
#include "clock_model.h"
#include "screen_navigation.h"
namespace Axolotl {
struct HardwareView {
  const char* leds;
  const char* radar;
  const char* light;
  const char* servo;
  const char* button;
  bool audioReady;
  unsigned frames;
  uint8_t volume=15;
};
void renderScreen(BoardAdapter& board, Screen screen, const ClockSample& time, bool wifi, const HardwareView& hardware, const ClockSettings& alarms = {}, int rssi = -127);
void renderAlarm(BoardAdapter& board, unsigned index, const AlarmSchedule& alarm);
}
