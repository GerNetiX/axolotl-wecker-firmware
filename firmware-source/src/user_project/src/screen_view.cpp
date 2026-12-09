#include "screen_view.h"
#include "aquarium_view.h"
#include <cstdio>
#include <cstring>
namespace Axolotl {
namespace {
void button(BoardAdapter& b, Rect r, const char* title) {
  b.roundedRectangle(r.x,r.y,r.w,r.h,4,BoardAdapter::brandBlue);
  b.text(title,r.x+(r.w-int(std::strlen(title))*6)/2,r.y+4,BoardAdapter::white,1);
}
}
void renderScreen(BoardAdapter& b, Screen screen, const ClockSample& now, bool wifi, const HardwareView& h, const ClockSettings& alarms, int rssi) {
  if (screen == Screen::apps || screen == Screen::settings) return; // Games own this screen and its touch handling.
  b.clear(BoardAdapter::brandNavy);
  Aquarium::floor(b);
  b.text("Dein Wecker",16,12,BoardAdapter::white,2);
  button(b,topButton,screen==Screen::hardware ? "ZURUECK" : "APPS");
  if (screen==Screen::clock) {
    const int strength=!wifi ? 0 : rssi>=-55 ? 4 : rssi>=-67 ? 3 : rssi>=-78 ? 2 : 1;
    for(int bar=0;bar<4;++bar) b.rectangle(198+bar*6,24-bar*4,4,4+bar*4,bar<strength ? BoardAdapter::accent : BoardAdapter::surface);
    if(!wifi) b.line(197,12,222,28,BoardAdapter::accent);
    Aquarium::background(b,now.monotonicMs);
    Aquarium::clockBubbles(b,now.monotonicMs);
    for(unsigned i=0;i<4;++i) {
      const int x=8+(i%2)*156,y=122+(i/2)*33;
      b.roundedRectangle(x,y,148,31,5,BoardAdapter::surface);
    }
    Aquarium::school(b,now.monotonicMs);
    Aquarium::bubbles(b,now.monotonicMs);
    char time[12] = "--:--", date[32] = "Warte auf Uhrzeit";
    if (now.valid) {
      std::snprintf(time,sizeof(time),"%02d:%02d",now.hour,now.minute);
      std::snprintf(date,sizeof(date),"%02d.%02d.%04d",now.day,now.month,now.year);
    }
    b.text(time,70,48,BoardAdapter::white,6);
    if(now.valid) {
      const char* weekdays[]={"Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag","Sonntag"};
      std::snprintf(date,sizeof(date),"%s, %02d.%02d.%04d",weekdays[mondayWeekday(now)],now.day,now.month,now.year);
    }
    unsigned dateLength=0;while(date[dateLength])++dateLength;
    b.text(date,(320-int(dateLength)*12)/2,102,BoardAdapter::brandAccent,2);
    const char* days[]={"Mo","Di","Mi","Do","Fr","Sa","So"};
    for(unsigned i=0;i<4;++i) {
      const auto& alarm=alarms.alarms[i];
      const int x=8+(i%2)*156,y=122+(i/2)*33;
      char label[8];std::snprintf(label,sizeof(label),"%u",i+1);
      b.text(label,x+5,y+6,BoardAdapter::accent,1);
      std::snprintf(label,sizeof(label),"%02u:%02u",alarm.hour,alarm.minute);
      b.text(label,x+24,y+2,BoardAdapter::foreground,2);
      b.text(alarm.enabled ? "AN" : "AUS",x+121,y+6,BoardAdapter::accent,1);
      for(unsigned day=0;day<7;++day) b.text(alarm.weekdays&(1<<day) ? days[day] : "--",x+5+day*20,y+21,BoardAdapter::accent,1);
    }
  } else {
    b.text("HARDWARE",16,40,BoardAdapter::brandAccent,1);
    b.text(h.leds,16,60,BoardAdapter::white,2);
    b.line(16,86,304,86,BoardAdapter::brandBlue);
    b.text("RADAR LD2412",16,96,BoardAdapter::brandAccent,1);
    b.text(h.radar,16,112,BoardAdapter::white,2);
    char count[40];
    std::snprintf(count,sizeof(count),"Telegramme: %u",h.frames);
    b.text(count,16,135,BoardAdapter::brandAccent,1);
    b.text(h.light,16,155,BoardAdapter::white,2);
    b.text(h.servo,16,180,BoardAdapter::white,1);
    char audio[40];std::snprintf(audio,sizeof(audio),"Ton: %u %%",h.volume);
    b.text(h.audioReady ? audio : "Ton: Treiberfehler",16,198,BoardAdapter::white,1);
    b.text(h.button,16,216,BoardAdapter::white,1);
  }
  b.present();
}
void renderAlarm(BoardAdapter& b,unsigned index,const AlarmSchedule& alarm) {
  b.clear(BoardAdapter::background);
  char label[24];std::snprintf(label,sizeof(label),"Weckzeit %u",index+1);
  b.text(label,88,20,BoardAdapter::foreground,2);
  std::snprintf(label,sizeof(label),"%02u:%02u",alarm.hour,alarm.minute);
  b.text(label,70,64,BoardAdapter::foreground,6);
  Aquarium::axolotl(b,160,131);
  b.roundedRectangle(32,163,256,58,9,BoardAdapter::surface);
  b.text("WECKER STOPPEN",76,184,BoardAdapter::foreground,2);
  b.present();
}

}
