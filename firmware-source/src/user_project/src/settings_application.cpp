#include "settings_application.h"
#include "screen_navigation.h"
#include "aquarium_view.h"
#include <cstdio>
#include <cstring>

namespace {
constexpr const char* themeLabels[BoardAdapter::themeCount]={
  "Blau / Rosa","Meeresgruen","Nacht","Beige / Rosa"
};
constexpr Axolotl::Rect themeOptionArea(unsigned index) {
  return {16,54+int(index)*34,288,30};
}
constexpr int lightRowY=60, lightRowPitch=45, lightRowHeight=32;
constexpr Axolotl::Rect brightnessArea{16,147,288,36};
constexpr Axolotl::Rect tempoArea{16,189,288,35};
constexpr Axolotl::Rect volumeDownArea{32,88,64,56};
constexpr Axolotl::Rect volumeUpArea{224,88,64,56};
constexpr Axolotl::Rect toneCategoryArea{16,162,288,48};
constexpr Axolotl::Rect automaticThemeArea{16,192,288,30};
constexpr Axolotl::Rect nightThresholdSliderArea{16,146,288,32};
constexpr Axolotl::Rect nightThresholdAutoArea{16,55,288,34};
constexpr Axolotl::Rect displayPresenceArea{16,53,140,27};
constexpr Axolotl::Rect displayBrightnessArea{16,91,288,24};
constexpr Axolotl::Rect headlightBrightArea{16,55,288,30};
constexpr Axolotl::Rect headlightPresenceArea{16,89,288,30};
constexpr Axolotl::Rect headlightThresholdArea{16,136,288,26};
constexpr Axolotl::Rect keepGamesOpenArea{164,53,140,27};
constexpr Axolotl::Rect energyDisplayArea{16,58,288,48};
constexpr Axolotl::Rect energyHeadlightArea{16,114,288,48};
constexpr Axolotl::Rect timeOptionArea(unsigned index,int y) {
  return {16+int(index)*73,y,69,32};
}
constexpr Axolotl::Rect compactTimeOptionArea(unsigned index,int y) {
  return {16+int(index)*73,y,69,27};
}
constexpr const char* headlightIdleLabels[]={"1 Min.","5 Min.","15 Min.","Nie"};
constexpr Axolotl::Rect tailOptionArea(unsigned index) {
  return {16,54+int(index)*40,288,36};
}
constexpr Axolotl::Rect hourlyScheduleArea{16,175,288,26};
constexpr Axolotl::Rect servoCalibrationArea{16,205,288,26};
constexpr Axolotl::Rect servoMinusArea{16,128,90,48};
constexpr Axolotl::Rect servoCenterArea{115,128,90,48};
constexpr Axolotl::Rect servoPlusArea{214,128,90,48};
constexpr Axolotl::Rect servoRestSaveArea{16,202,140,28};
constexpr Axolotl::Rect servoTestArea{164,202,140,28};
constexpr int servoCalibrationMinimum=1200, servoCalibrationMaximum=1800, servoCalibrationStep=10;
constexpr Axolotl::Rect scheduleMinusArea(unsigned row) { return {24,84+int(row)*68,52,44}; }
constexpr Axolotl::Rect schedulePlusArea(unsigned row) { return {244,84+int(row)*68,52,44}; }
constexpr const char* tailLabels[]={"Zur vollen Stunde", "Bei allen Weckern", "Beim Betreten des Raums"};
constexpr const char* tailHints[]={"Zeitfenster und Anzahl nach Uhrzeit", "Solange der Wecker klingelt", "Bei neu erkannter Praesenz"};
constexpr bool DisplaySettings::* tailOptions[]={
  &DisplaySettings::wagOnHour, &DisplaySettings::wagOnAlarm, &DisplaySettings::wagOnArrival
};
constexpr const char* clockReturnLabels[]={"30 Sek.","1 Minute","2 Minuten","Nie"};
constexpr const char* displayDimLabels[]={"Nie","1 Min.","5 Min.","10 Min."};
constexpr const char* displayOffLabels[]={"5 Min.","10 Min.","15 Min.","Nie"};

void drawToggle(BoardAdapter& board, Axolotl::Rect area,const char* label,bool selected) {
  board.roundedRectangle(area.x,area.y,area.w,area.h,6,BoardAdapter::surface);
  const int y=area.y+(area.h-16)/2;
  board.rectangle(28,y,16,16,BoardAdapter::accent);
  if(selected) {
    board.line(31,y+7,34,y+11,BoardAdapter::background);
    board.line(34,y+11,41,y+2,BoardAdapter::background);
  }
  board.text(label,60,area.y+(area.h-8)/2,BoardAdapter::foreground,1);
}

void drawTimeOptions(BoardAdapter& board,int y,const char* const (&labels)[4], unsigned choice) {
  for(unsigned i=0;i<4;++i) {
    const auto area=timeOptionArea(i,y);
    const bool selected=choice==i;
    board.roundedRectangle(area.x,area.y,area.w,area.h,6,
                           selected ? BoardAdapter::accent : BoardAdapter::surface);
    const int x=area.x+(area.w-int(std::strlen(labels[i]))*6)/2;
    board.text(labels[i],x,area.y+12,selected ? BoardAdapter::background : BoardAdapter::foreground,1);
  }
}

void drawCompactToggle(BoardAdapter& board,Axolotl::Rect area,const char* label,bool selected) {
  board.roundedRectangle(area.x,area.y,area.w,area.h,5,BoardAdapter::surface);
  board.rectangle(area.x+7,area.y+5,16,16,BoardAdapter::accent);
  if(selected) {
    board.line(area.x+10,area.y+12,area.x+13,area.y+16,BoardAdapter::background);
    board.line(area.x+13,area.y+16,area.x+20,area.y+8,BoardAdapter::background);
  }
  board.text(label,area.x+29,area.y+9,BoardAdapter::foreground,1);
}

void drawCompactTimeOptions(BoardAdapter& board,int y,const char* const (&labels)[4],unsigned choice) {
  for(unsigned i=0;i<4;++i) {
    const auto area=compactTimeOptionArea(i,y);
    const bool selected=choice==i;
    board.roundedRectangle(area.x,area.y,area.w,area.h,5,selected ? BoardAdapter::accent : BoardAdapter::surface);
    const int x=area.x+(area.w-int(std::strlen(labels[i]))*6)/2;
    board.text(labels[i],x,area.y+9,selected ? BoardAdapter::background : BoardAdapter::foreground,1);
  }
}

void drawSlider(BoardAdapter& board, int y, unsigned value) {
  board.roundedRectangle(24,y-3,272,6,3,BoardAdapter::surface);
  const int filled=272*value/100;
  if(filled) board.rectangle(24,y-3,filled,6,BoardAdapter::accent);
  board.circle(24+filled,y,7,BoardAdapter::accent);
}
}

bool SettingsApplication::applyTheme() {
  const unsigned theme=settings_.automaticTheme
      ? (ambientDark_ ? BoardAdapter::nightTheme : settings_.dayTheme)
      : settings_.theme;
  if(theme==appliedTheme_) return false;
  BoardAdapter::setTheme(theme);
  appliedTheme_=theme;
  dirty_=true;
  return true;
}

bool SettingsApplication::updateAmbientLight(int raw) {
  if(raw<0) return false;
  if(raw!=ambientRaw_) {
    ambientRaw_=raw;
    if(view_==View::nightThreshold || view_==View::headlightEnergy) dirty_=true;
  }
  if(ambientFiltered_<0) ambientFiltered_=raw;
  else ambientFiltered_=(ambientFiltered_*3+raw+2)/4;
  const int threshold=settings_.dayNightThresholdAdc();
  if(!lightKnown_) {
    ambientDark_=ambientFiltered_<threshold;
    lightKnown_=true;
  } else if(ambientFiltered_<=threshold-20) ambientDark_=true;
  else if(ambientFiltered_>=threshold+20) ambientDark_=false;
  return applyTheme();
}

void SettingsApplication::tick(uint64_t now, const TouchPoint& touch, bool visible) {
  wifi_.tick(now,touch,visible && view_==View::wifi);
  if (!visible) return;
  if (view_==View::wifi) {
    if (wifi_.takeMenuRequest()) { wifi_.hide(); view_=View::root; held_=true; dirty_=true; }
    else return;
  }
  bool contact=touch.pressed && !held_;
  held_=touch.pressed;
  if(contact) {
    if(view_==View::lights && brightnessArea.contains(touch.x,touch.y))
      activeSlider_=&settings_.brightness;
    if(view_==View::lights && tempoArea.contains(touch.x,touch.y))
      activeSlider_=&settings_.lightTempo;
    if(view_==View::displayControl && displayBrightnessArea.contains(touch.x,touch.y))
      activeSlider_=&settings_.displayBrightness;
    if(view_==View::nightThreshold && nightThresholdSliderArea.contains(touch.x,touch.y))
      activeSlider_=&settings_.dayNightThreshold;
    if(view_==View::headlightEnergy && settings_.headlightOffWhenBright &&
       headlightThresholdArea.contains(touch.x,touch.y))
      activeSlider_=&settings_.headlightThreshold;
    if(activeSlider_) dragStart_=*activeSlider_;
  }
  if(activeSlider_) {
    if(touch.pressed) {
      const bool thresholdSlider=activeSlider_==&settings_.dayNightThreshold;
      int percent=(int(touch.x)-(thresholdSlider ? 24 : 48))*100/(thresholdSlider ? 272 : 224);
      if(percent<0) percent=0;
      if(percent>100) percent=100;
      if(*activeSlider_!=percent) {
        *activeSlider_=percent; dirty_=true; message_="";
        if(activeSlider_==&settings_.dayNightThreshold) applyTheme();
      }
    } else {
      if(*activeSlider_!=dragStart_) changed_=true;
      activeSlider_=nullptr;
    }
    if(dirty_) { render(); dirty_=false; }
    return;
  }
  if(view_==View::root && rootTracking_) {
    if(touch.pressed) {rootLastX_=touch.x;rootLastY_=touch.y;}
    else {
      rootTracking_=false;const int distance=rootLastY_-rootY_;
      if(distance<=-35 && rootPage_<2)++rootPage_;
      else if(distance>=35 && rootPage_>0)--rootPage_;
      else if(distance>-35 && distance<35) {
        for(unsigned row=0;row<(rootPage_==0 ? 3u : 2u);++row) {
          const Axolotl::Rect area{16,58+int(row)*56,288,48};
          if(!area.contains(rootX_,rootY_) || !area.contains(rootLastX_,rootLastY_))continue;
          message_="";
          if(rootPage_==0)view_=row==0 ? View::volume : row==1 ? View::lights : View::display;
          else if(rootPage_==1 && row==0){view_=View::wifi;wifi_.show();return;}
          else if(rootPage_==1) view_=View::energy;
          else view_=row==0 ? View::transportMode : View::tailOptions;
          break;
        }
      }
      dirty_=true;
    }
  }
  if (contact) {
    if (Axolotl::Rect{204,0,116,50}.contains(touch.x,touch.y)) {
      if (view_==View::root) menuRequested_=true;
      else if(view_==View::editAlarm) clockRequested_=true;
      else {
        view_=view_==View::nightThreshold ? View::display :
              (view_==View::servoCalibration || view_==View::hourlySchedule) ? View::tailOptions :
              (view_==View::displayControl || view_==View::headlightEnergy) ? View::energy :
              view_==View::alarmTone ? View::toneAlarms :
              view_==View::toneAlarms ? View::volume : View::root;
        message_="";
      }
      dirty_=true;
    } else if(view_==View::root) {
      rootTracking_=true;rootX_=rootLastX_=touch.x;rootY_=rootLastY_=touch.y;
    } else if(view_==View::lights) {
      for(int row=0;row<2;++row)for(int side=0;side<2;++side) {
        if(Axolotl::Rect{16+side*244,lightRowY+row*lightRowPitch,44,lightRowHeight}.contains(touch.x,touch.y)) {
          if(row==0)settings_.lights=LedModes::nextColor(settings_.lights,side ? 1 : -1);
          else settings_.lightStyle=(settings_.lightStyle+(side ? 1 : LedModes::styleCount-1))%LedModes::styleCount;
          changed_=true;dirty_=true;message_="";
        }
      }
    } else if (view_==View::editAlarm) {
      auto& alarm=settings_.clock.alarms[selectedAlarm_];
      bool adjusted=false;
      for(int column=0;column<2;++column) for(int plus=0;plus<2;++plus) {
        if(Axolotl::Rect{16+column*156+plus*96,56,40,40}.contains(touch.x,touch.y)) {
          auto& value=column==0 ? alarm.hour : alarm.minute;
          const int limit=column==0 ? 24 : 60;
          value=(int(value)+(plus ? 1 : -1)+limit)%limit;adjusted=true;
        }
      }
      for(unsigned day=0;day<7;++day) if(Axolotl::Rect{6+int(day)*44,105,42,32}.contains(touch.x,touch.y)) {alarm.weekdays^=1<<day;adjusted=true;}
      if(Axolotl::Rect{16,145,140,32}.contains(touch.x,touch.y)) {alarm.flashLeds=!alarm.flashLeds;adjusted=true;}
      if(Axolotl::Rect{164,145,140,32}.contains(touch.x,touch.y)) {alarm.wagTail=!alarm.wagTail;adjusted=true;}
      if(Axolotl::Rect{16,188,288,36}.contains(touch.x,touch.y)) {alarm.enabled=!alarm.enabled;adjusted=true;}
      if(adjusted) {changed_=true;dirty_=true;message_="";}
    } else if(view_==View::volume) {
      if(volumeDownArea.contains(touch.x,touch.y) || volumeUpArea.contains(touch.x,touch.y)) {
        const int delta=volumeUpArea.contains(touch.x,touch.y) ? 5 : -5;
        const int updated=static_cast<int>(settings_.volume)+delta;
        settings_.volume=static_cast<uint8_t>(updated<0 ? 0 : updated>100 ? 100 : updated);
        changed_=dirty_=true;volumeTestRequested_=true;message_="";
      } else if(toneCategoryArea.contains(touch.x,touch.y)) {view_=View::toneAlarms;dirty_=true;message_="";}
    } else if(view_==View::toneAlarms) {
      for(unsigned alarm=0;alarm<4;++alarm) {
        if(!Axolotl::Rect{16,54+int(alarm)*42,288,38}.contains(touch.x,touch.y)) continue;
        selectedAlarm_=alarm;
        selectedTone_=static_cast<uint8_t>(settings_.clock.alarms[alarm].tone);
        tonePreview_=selectedTone_;
        view_=View::alarmTone;dirty_=true;message_="";break;
      }
    } else if(view_==View::alarmTone) {
      if(Axolotl::Rect{16,84,44,56}.contains(touch.x,touch.y)) {
        selectedTone_=static_cast<uint8_t>((selectedTone_+AlarmTones::count-1)%AlarmTones::count);tonePreview_=selectedTone_;dirty_=true;message_="";
      } else if(Axolotl::Rect{260,84,44,56}.contains(touch.x,touch.y)) {
        selectedTone_=static_cast<uint8_t>((selectedTone_+1)%AlarmTones::count);tonePreview_=selectedTone_;dirty_=true;message_="";
      } else if(Axolotl::Rect{16,158,288,48}.contains(touch.x,touch.y)) {
        auto& alarm=settings_.clock.alarms[selectedAlarm_];
        const auto tone=static_cast<AlarmTone>(selectedTone_);
        if(alarm.tone!=tone) {alarm.tone=tone;changed_=true;}
        view_=View::toneAlarms;message_="Weckton gespeichert";dirty_=true;
      }
    } else if(view_==View::tailOptions) {
      if(settings_.wagOnHour && hourlyScheduleArea.contains(touch.x,touch.y)) {
        view_=View::hourlySchedule;dirty_=true;message_="";
      } else if(servoCalibrationArea.contains(touch.x,touch.y)) {
        view_=View::servoCalibration;
        servoCalibrationPosition_=settings_.servoRestPulse;
        servoCalibrationPulse_=settings_.transportMode ? -1 : servoCalibrationPosition_;
        dirty_=true;message_="";
      }
      for(unsigned i=0;i<3;++i) {
        if(view_!=View::tailOptions) break;
        if(!tailOptionArea(i).contains(touch.x,touch.y)) continue;
        auto& value=settings_.*tailOptions[i];
        value=!value;
        changed_=dirty_=true;
        message_="";
        break;
      }
    } else if(view_==View::hourlySchedule) {
      for(unsigned row=0;row<2;++row) {
        uint8_t& hour=row==0 ? settings_.hourlyStartHour : settings_.hourlyEndHour;
        if(scheduleMinusArea(row).contains(touch.x,touch.y)) {
          hour=(hour+23)%24;changed_=dirty_=true;message_="";break;
        }
        if(schedulePlusArea(row).contains(touch.x,touch.y)) {
          hour=(hour+1)%24;changed_=dirty_=true;message_="";break;
        }
      }
    } else if(view_==View::servoCalibration) {
      if(settings_.transportMode) {
        message_="Transportmodus sperrt den Servo";
        dirty_=true;
      } else if(servoMinusArea.contains(touch.x,touch.y)) {
        servoCalibrationPosition_-=servoCalibrationStep;
        if(servoCalibrationPosition_<servoCalibrationMinimum)servoCalibrationPosition_=servoCalibrationMinimum;
        servoCalibrationPulse_=servoCalibrationPosition_;dirty_=true;message_="";
      } else if(servoPlusArea.contains(touch.x,touch.y)) {
        servoCalibrationPosition_+=servoCalibrationStep;
        if(servoCalibrationPosition_>servoCalibrationMaximum)servoCalibrationPosition_=servoCalibrationMaximum;
        servoCalibrationPulse_=servoCalibrationPosition_;dirty_=true;message_="";
      } else if(servoCenterArea.contains(touch.x,touch.y)) {
        servoCalibrationPosition_=1500;servoCalibrationPulse_=servoCalibrationPosition_;dirty_=true;message_="";
      } else if(servoRestSaveArea.contains(touch.x,touch.y)) {
        settings_.servoRestPulse=uint16_t(servoCalibrationPosition_);
        servoCalibrationPulse_=servoCalibrationPosition_;
        changed_=dirty_=true;message_="Ruheposition gespeichert";
      } else if(servoTestArea.contains(touch.x,touch.y)) {
        servoTestRequested_=true;dirty_=true;message_="Endpunkt-Test laeuft";
      }
    } else if(view_==View::energy) {
      if(energyDisplayArea.contains(touch.x,touch.y)) view_=View::displayControl;
      else if(energyHeadlightArea.contains(touch.x,touch.y)) view_=View::headlightEnergy;
      dirty_=true;
    } else if(view_==View::displayControl || view_==View::headlightEnergy) {
      bool adjusted=false;
      const bool headlight=view_==View::headlightEnergy;
      if(headlight) {
        if(headlightBrightArea.contains(touch.x,touch.y)) {
          settings_.headlightOffWhenBright=!settings_.headlightOffWhenBright;
          adjusted=true;
        } else if(headlightPresenceArea.contains(touch.x,touch.y)) {
          settings_.headlightPresenceOnly=!settings_.headlightPresenceOnly;
          adjusted=true;
        }
      } else if(displayPresenceArea.contains(touch.x,touch.y)) {
        settings_.presenceOnly=!settings_.presenceOnly;
        adjusted=true;
      } else if(!headlight && keepGamesOpenArea.contains(touch.x,touch.y)) {
        settings_.keepGamesOpen=!settings_.keepGamesOpen;
        adjusted=true;
      }
      auto& option=headlight ? settings_.headlightIdleOption : settings_.clockReturnOption;
      for(unsigned i=0;i<4;++i) {
        const auto area=headlight ? timeOptionArea(i,198) : compactTimeOptionArea(i,124);
        if(area.contains(touch.x,touch.y) && option!=i) {
          option=i;
          adjusted=true;
          break;
        }
      }
      if(!headlight) {
        for(unsigned i=0;i<4;++i) {
          if(compactTimeOptionArea(i,167).contains(touch.x,touch.y) && settings_.displayDimOption!=i) {
            settings_.displayDimOption=i;adjusted=true;break;
          }
        }
        if(!adjusted) for(unsigned i=0;i<4;++i) {
          if(compactTimeOptionArea(i,210).contains(touch.x,touch.y) && settings_.displayOffOption!=i) {
            settings_.displayOffOption=i;adjusted=true;break;
          }
        }
      }
      if(adjusted) { changed_=dirty_=true; message_=""; }
    } else if(view_==View::transportMode) {
      if(Axolotl::Rect{16,70,288,52}.contains(touch.x,touch.y)) {
        settings_.transportMode=!settings_.transportMode;
        changed_=dirty_=true;
        message_="";
      }
    } else if(view_==View::display) {
      if(automaticThemeArea.contains(touch.x,touch.y)) {
        settings_.automaticTheme=true;
        view_=View::nightThreshold;
        changed_=dirty_=true;
        message_="";
        applyTheme();
      }
      for(unsigned row=0;row<BoardAdapter::themeCount;++row) {
        if(!themeOptionArea(row).contains(touch.x,touch.y)) continue;
        if(settings_.theme!=row || (settings_.automaticTheme && row==BoardAdapter::nightTheme)) {
          settings_.theme=row;
          if(row==BoardAdapter::nightTheme) settings_.automaticTheme=false;
          else settings_.dayTheme=row;
          changed_=dirty_=true;
          message_="";
          applyTheme();
        }
        break;
      }
    } else if(view_==View::nightThreshold) {
      if(nightThresholdAutoArea.contains(touch.x,touch.y)) {
        settings_.automaticTheme=!settings_.automaticTheme;
        changed_=dirty_=true;
        message_="";
        applyTheme();
      }
    }
  }
  if (dirty_) { render(); dirty_=false; }
}
void SettingsApplication::render() {
  board_.clear(BoardAdapter::background); Aquarium::floor(board_);
  char alarmTitle[24];std::snprintf(alarmTitle,sizeof(alarmTitle),"Weckzeit %u",selectedAlarm_+1);
  const char* title=view_==View::root ? "Einstellungen" : view_==View::volume ? "Lautstaerke & Toene" : view_==View::toneAlarms ? "Wecktoene" : view_==View::alarmTone ? alarmTitle : view_==View::editAlarm ? alarmTitle : view_==View::display ? "Farbschema" : view_==View::nightThreshold ? "Tag / Nacht" : view_==View::energy ? "Energieeinstellungen" : view_==View::displayControl ? "Display" : view_==View::headlightEnergy ? "Kopfbeleuchtung" : view_==View::transportMode ? "Transportmodus" : view_==View::tailOptions ? "Schwanz wackeln" : view_==View::hourlySchedule ? "Stundenbereich" : view_==View::servoCalibration ? "Servo einstellen" : "LED-Leuchtschema";
  board_.text(title,16,14,BoardAdapter::foreground,(view_==View::energy || view_==View::volume) ? 1 : 2);
  board_.roundedRectangle(232,8,80,34,7,BoardAdapter::surface);
  board_.text(view_==View::root ? "APPS" : "ZURUECK",240,20,BoardAdapter::foreground,1);
  if(view_==View::editAlarm) {
    const auto& alarm=settings_.clock.alarms[selectedAlarm_];
    for(int column=0;column<2;++column) for(int plus=0;plus<2;++plus) {
      const int x=16+column*156+plus*96;
      board_.roundedRectangle(x,56,40,40,7,BoardAdapter::surface);
      board_.text(plus ? "+" : "-",x+14,68,BoardAdapter::foreground,2);
    }
    char value[8];std::snprintf(value,sizeof(value),"%02u",alarm.hour);
    board_.text(value,64,63,BoardAdapter::foreground,3);
    board_.text(":",151,63,BoardAdapter::foreground,3);
    std::snprintf(value,sizeof(value),"%02u",alarm.minute);board_.text(value,220,63,BoardAdapter::foreground,3);
    const char* days[]={"Mo","Di","Mi","Do","Fr","Sa","So"};
    for(unsigned day=0;day<7;++day) {
      const bool active=alarm.weekdays & (1<<day);
      board_.roundedRectangle(6+day*44,105,42,32,5,active ? BoardAdapter::accent : BoardAdapter::surface);
      board_.text(days[day],12+day*44,115,active ? BoardAdapter::background : BoardAdapter::foreground,1);
      if(active){const int x=36+day*44;board_.line(x,118,x+3,121,BoardAdapter::background);board_.line(x+3,121,x+8,113,BoardAdapter::background);}
    }
    for(int effect=0;effect<2;++effect) {
      const int x=16+effect*148;const bool active=effect ? alarm.wagTail : alarm.flashLeds;
      board_.roundedRectangle(x,145,140,32,6,BoardAdapter::surface);
      board_.rectangle(x+6,154,14,14,BoardAdapter::accent);
      board_.rectangle(x+8,156,10,10,active ? BoardAdapter::accent : BoardAdapter::surface);
      if(active) {board_.line(x+8,160,x+11,164,BoardAdapter::background);board_.line(x+11,164,x+17,157,BoardAdapter::background);}
      board_.text(effect ? "Schwanz wackeln" : "LEDs blinken",x+26,157,BoardAdapter::foreground,1);
    }
    board_.roundedRectangle(16,188,288,36,7,BoardAdapter::surface);
    board_.text(alarm.enabled ? (alarm.weekdays ? "Wecker AN" : "AN / Kein Tag gewaehlt") : "Wecker AUS",72,202,BoardAdapter::foreground,1);
    if(message_[0]) board_.text(message_,16,39,BoardAdapter::accent,1);
    board_.present();return;
  }
  if(view_==View::lights) {
    for(int row=0;row<2;++row) {
      const int y=lightRowY+row*lightRowPitch;
      board_.text(row ? "LEUCHTART" : "FARBE",74,y-10,BoardAdapter::accent,1);
      board_.roundedRectangle(70,y,180,lightRowHeight,7,BoardAdapter::surface);
      const char* name=row ? LedModes::styles[settings_.lightStyle] : LedModes::colors[settings_.lights];
      const int size=std::strlen(name)>14 ? 1 : 2;
      board_.text(name,(320-int(std::strlen(name))*6*size)/2,y+(lightRowHeight-8*size)/2,BoardAdapter::foreground,size);
      for(int side=0;side<2;++side) {
        const int x=16+side*244;
        board_.roundedRectangle(x,y,44,lightRowHeight,7,BoardAdapter::surface);
        board_.text(side ? ">" : "<",x+16,y+8,BoardAdapter::foreground,2);
      }
    }
  } else if(view_==View::volume) {
    char value[12];std::snprintf(value,sizeof(value),"%u %%",settings_.volume);
    board_.roundedRectangle(volumeDownArea.x,volumeDownArea.y,volumeDownArea.w,volumeDownArea.h,8,BoardAdapter::surface);
    board_.text("-",58,101,BoardAdapter::foreground,4);
    board_.roundedRectangle(volumeUpArea.x,volumeUpArea.y,volumeUpArea.w,volumeUpArea.h,8,BoardAdapter::surface);
    board_.text("+",246,101,BoardAdapter::foreground,4);
    board_.text(value,120,105,BoardAdapter::foreground,3);
    board_.text("Lautstaerke",126,148,BoardAdapter::accent,1);
    board_.roundedRectangle(toneCategoryArea.x,toneCategoryArea.y,toneCategoryArea.w,toneCategoryArea.h,7,BoardAdapter::surface);
    board_.text("Wecktoene",32,177,BoardAdapter::foreground,2);
    board_.text("Auswahl und Probehoeren  >",32,195,BoardAdapter::accent,1);
  } else if(view_==View::toneAlarms) {
    for(unsigned alarm=0;alarm<4;++alarm) {
      const auto& item=settings_.clock.alarms[alarm];
      const Axolotl::Rect area{16,54+int(alarm)*42,288,38};
      board_.roundedRectangle(area.x,area.y,area.w,area.h,6,BoardAdapter::surface);
      char label[32];std::snprintf(label,sizeof(label),"Wecker %u   %02u:%02u",alarm+1,item.hour,item.minute);
      board_.text(label,28,area.y+3,BoardAdapter::foreground,1);
      board_.text(AlarmTones::name(item.tone),28,area.y+19,BoardAdapter::accent,1);
      board_.text(">",282,area.y+11,BoardAdapter::foreground,2);
    }
  } else if(view_==View::alarmTone) {
    board_.text("Weckton auswaehlen",74,57,BoardAdapter::accent,1);
    board_.roundedRectangle(16,84,44,56,7,BoardAdapter::surface);board_.text("<",30,101,BoardAdapter::foreground,3);
    board_.roundedRectangle(260,84,44,56,7,BoardAdapter::surface);board_.text(">",274,101,BoardAdapter::foreground,3);
    board_.roundedRectangle(68,84,184,56,7,BoardAdapter::surface);
    const char* toneName=AlarmTones::name(static_cast<AlarmTone>(selectedTone_));
    board_.text(toneName,(320-int(std::strlen(toneName))*12)/2,101,BoardAdapter::foreground,2);
    char number[24];std::snprintf(number,sizeof(number),"%u von %u",unsigned(selectedTone_)+1,unsigned(AlarmTones::count));
    board_.text(number,130,124,BoardAdapter::accent,1);
    board_.roundedRectangle(16,158,288,48,7,BoardAdapter::accent);board_.text("Diesen Weckton auswaehlen",65,176,BoardAdapter::background,1);
  } else if(view_==View::tailOptions) {
    for(unsigned i=0;i<3;++i) {
      const auto area=tailOptionArea(i);
      board_.roundedRectangle(area.x,area.y,area.w,area.h,7,BoardAdapter::surface);
      const int y=area.y+9;
      board_.rectangle(28,y,18,18,BoardAdapter::accent);
      if(settings_.*tailOptions[i]) {
        board_.line(31,y+8,35,y+13,BoardAdapter::background);
        board_.line(35,y+13,43,y+3,BoardAdapter::background);
      }
      board_.text(tailLabels[i],56,area.y+5,BoardAdapter::foreground,1);
      board_.text(tailHints[i],56,area.y+21,BoardAdapter::accent,1);
    }
    if(settings_.wagOnHour) {
      char scheduleLabel[36];
      std::snprintf(scheduleLabel,sizeof(scheduleLabel),"Stunden: %02u:00 bis %02u:00",settings_.hourlyStartHour,settings_.hourlyEndHour);
      board_.roundedRectangle(hourlyScheduleArea.x,hourlyScheduleArea.y,hourlyScheduleArea.w,hourlyScheduleArea.h,5,BoardAdapter::surface);
      board_.text(scheduleLabel,28,hourlyScheduleArea.y+9,BoardAdapter::foreground,1);
      board_.text(">",282,hourlyScheduleArea.y+4,BoardAdapter::accent,2);
    }
    board_.roundedRectangle(servoCalibrationArea.x,servoCalibrationArea.y,servoCalibrationArea.w,servoCalibrationArea.h,6,BoardAdapter::surface);
    board_.text(settings_.transportMode ? "Servo einstellen (Transport gesperrt)" : "Servo manuell einstellen",32,servoCalibrationArea.y+8,BoardAdapter::foreground,1);
    board_.text(">",282,servoCalibrationArea.y+3,BoardAdapter::accent,2);
  } else if(view_==View::hourlySchedule) {
    board_.text("Startzeit",24,66,BoardAdapter::foreground,1);
    board_.text("Ende (erste Stunde ohne Bewegung)",24,134,BoardAdapter::foreground,1);
    const uint8_t hours[]={settings_.hourlyStartHour,settings_.hourlyEndHour};
    for(unsigned row=0;row<2;++row) {
      const auto minus=scheduleMinusArea(row),plus=schedulePlusArea(row);
      board_.roundedRectangle(minus.x,minus.y,minus.w,minus.h,6,BoardAdapter::surface);
      board_.roundedRectangle(plus.x,plus.y,plus.w,plus.h,6,BoardAdapter::surface);
      board_.text("-",minus.x+20,minus.y+14,BoardAdapter::foreground,2);
      board_.text("+",plus.x+20,plus.y+14,BoardAdapter::foreground,2);
      char hour[8];std::snprintf(hour,sizeof(hour),"%02u:00",hours[row]);
      board_.text(hour,128,minus.y+15,BoardAdapter::foreground,2);
    }
    board_.text("Ende ist die erste Stunde ohne Bewegung",16,207,BoardAdapter::accent,1);
    board_.text("Start = Ende bedeutet ganztags; Licht egal",16,222,BoardAdapter::accent,1);
  } else if(view_==View::servoCalibration) {
    char position[32],offset[40];
    std::snprintf(position,sizeof(position),"%d us",servoCalibrationPosition_);
    std::snprintf(offset,sizeof(offset),"Mitte 1500 us | Offset %+d us",servoCalibrationPosition_-1500);
    board_.text(position,106,61,BoardAdapter::foreground,4);
    board_.text(offset,16,98,BoardAdapter::accent,1);
    board_.text("Endanschlaege: 1200 / 1800 us",16,113,BoardAdapter::accent,1);
    const Axolotl::Rect buttons[]={servoMinusArea,servoCenterArea,servoPlusArea};
    const char* labels[]={"- 10 us","MITTE","+ 10 us"};
    for(unsigned i=0;i<3;++i) {
      board_.roundedRectangle(buttons[i].x,buttons[i].y,buttons[i].w,buttons[i].h,7,
          settings_.transportMode ? BoardAdapter::background : BoardAdapter::surface);
      board_.text(labels[i],buttons[i].x+12,buttons[i].y+12,BoardAdapter::foreground,1);
      if(i==0)board_.text("gegen Uhrz.",buttons[i].x+12,buttons[i].y+30,BoardAdapter::accent,1);
      else if(i==2)board_.text("im Uhrzeiger",buttons[i].x+12,buttons[i].y+30,BoardAdapter::accent,1);
    }
    char restLabel[40];std::snprintf(restLabel,sizeof(restLabel),"Ruheposition aktuell: %u us",settings_.servoRestPulse);
    board_.text(restLabel,16,184,BoardAdapter::foreground,1);
    board_.roundedRectangle(servoRestSaveArea.x,servoRestSaveArea.y,servoRestSaveArea.w,servoRestSaveArea.h,6,BoardAdapter::surface);
    board_.text("Ruhe speichern",servoRestSaveArea.x+20,servoRestSaveArea.y+9,BoardAdapter::foreground,1);
    board_.roundedRectangle(servoTestArea.x,servoTestArea.y,servoTestArea.w,servoTestArea.h,6,BoardAdapter::surface);
    board_.text("Test hin/zurueck",servoTestArea.x+17,servoTestArea.y+9,BoardAdapter::foreground,1);
    board_.text(message_[0] ? message_ : "Vor mechanischem Anschlag stoppen",16,232,BoardAdapter::accent,1);
  } else if(view_==View::energy) {
    board_.menuCard(energyDisplayArea.y,BoardAdapter::surface,false);
    board_.text("Display",32,energyDisplayArea.y+15,BoardAdapter::foreground,2);
    board_.menuCard(energyHeadlightArea.y,BoardAdapter::surface,false);
    board_.text("Kopfbeleuchtung",32,energyHeadlightArea.y+15,BoardAdapter::foreground,2);
  } else if(view_==View::displayControl) {
    drawCompactToggle(board_,displayPresenceArea,"Praesenz",settings_.presenceOnly);
    drawCompactToggle(board_,keepGamesOpenArea,"Spiele offen",settings_.keepGamesOpen);
    char label[32];
    const unsigned percent=settings_.displayBrightnessPercent();
    std::snprintf(label,sizeof(label),"Displayhelligkeit: %u %%",percent);
    board_.text(label,24,81,BoardAdapter::foreground,1);
    drawSlider(board_,101,settings_.displayBrightness);
    board_.text("Aus Apps zur Uhr nach",16,112,BoardAdapter::foreground,1);
    drawCompactTimeOptions(board_,124,clockReturnLabels,settings_.clockReturnOption);
    board_.text("Ohne Beruehrung abdunkeln",16,155,BoardAdapter::foreground,1);
    drawCompactTimeOptions(board_,167,displayDimLabels,settings_.displayDimOption);
    board_.text("Display ausschalten nach",16,198,BoardAdapter::foreground,1);
    drawCompactTimeOptions(board_,210,displayOffLabels,settings_.displayOffOption);
  } else if(view_==View::nightThreshold) {
    drawToggle(board_,nightThresholdAutoArea,"Tag/Nacht automatisch",settings_.automaticTheme);
    board_.text("Lichtsensor-Schwelle",16,105,BoardAdapter::foreground,1);
    const int threshold=settings_.dayNightThresholdAdc();
    char label[48];
    std::snprintf(label,sizeof(label),"Nacht unter %d / Tag ab %d",threshold-20,threshold+20);
    board_.text(label,16,124,BoardAdapter::accent,1);
    drawSlider(board_,162,settings_.dayNightThreshold);
    board_.text(ambientDark_ ? "Aktuell: Nacht" : "Aktuell: Tag",16,190,BoardAdapter::foreground,1);
    char rawLabel[40];
    if(ambientRaw_>=0) std::snprintf(rawLabel,sizeof(rawLabel),"Sensor aktuell: %d / 4095",ambientRaw_);
    else std::snprintf(rawLabel,sizeof(rawLabel),"Sensor: wartet auf Messwert");
    board_.text(rawLabel,16,208,BoardAdapter::accent,1);
  } else if(view_==View::headlightEnergy) {
    drawToggle(board_,headlightBrightArea,"Bei hellem Raum ausschalten",settings_.headlightOffWhenBright);
    drawToggle(board_,headlightPresenceArea,"Nur bei Praesenz",settings_.headlightPresenceOnly);
    if(settings_.headlightOffWhenBright) {
      char label[40];
      std::snprintf(label,sizeof(label),"Lichtgrenze: %d (Sensorwert)",settings_.headlightThresholdAdc());
      board_.text(label,24,124,BoardAdapter::foreground,1);
      drawSlider(board_,148,settings_.headlightThreshold);
      char rawLabel[40];
      if(ambientRaw_>=0) std::snprintf(rawLabel,sizeof(rawLabel),"Sensor aktuell: %d / 4095",ambientRaw_);
      else std::snprintf(rawLabel,sizeof(rawLabel),"Sensor: wartet auf Messwert");
      board_.text(rawLabel,24,165,BoardAdapter::accent,1);
    } else {
      char rawLabel[40];
      if(ambientRaw_>=0) std::snprintf(rawLabel,sizeof(rawLabel),"Sensor aktuell: %d / 4095",ambientRaw_);
      else std::snprintf(rawLabel,sizeof(rawLabel),"Sensor: wartet auf Messwert");
      board_.text(rawLabel,24,128,BoardAdapter::accent,1);
    }
    board_.text("Ohne Beruehrung ausschalten nach",16,178,BoardAdapter::foreground,1);
    drawTimeOptions(board_,198,headlightIdleLabels,settings_.headlightIdleOption);
  } else if(view_==View::transportMode) {
    drawToggle(board_,{16,70,288,52},"Servo im Transportmodus sperren",settings_.transportMode);
  } else if(view_==View::display) {
    for(unsigned row=0;row<BoardAdapter::themeCount;++row) {
      const auto area=themeOptionArea(row);
      board_.roundedRectangle(area.x,area.y,area.w,area.h,8,BoardAdapter::surface);
      board_.text(themeLabels[row],28,area.y+7,BoardAdapter::foreground,2);
      if(row==appliedTheme_) board_.circle(286,area.y+area.h/2,5,BoardAdapter::accent);
    }
    drawToggle(board_,automaticThemeArea,"Tag/Nacht automatisch",settings_.automaticTheme);
    if(settings_.automaticTheme)
      board_.text(ambientDark_ ? "Nacht" : "Tag",254,203,BoardAdapter::accent,1);
  } else {
    const char* root[]{"Lautstaerke & Toene","LED-Leuchtschema","Display-Farbschema","WLAN","Energieeinstellungen","Transportmodus","Schwanz wackeln"};
    for(unsigned row=0;row<(rootPage_==0 ? 3u : 2u);++row) {
      const int y=58+row*56;
      board_.roundedRectangle(16,y,288,48,8,BoardAdapter::surface);
      board_.text(root[(rootPage_==2 ? 5 : rootPage_*3)+row],28,y+16,BoardAdapter::foreground,2);
      board_.text(">",282,y+16,BoardAdapter::accent,2);
    }
  }
  if(view_==View::lights) {
    char label[32];
    std::snprintf(label,sizeof(label),"Helligkeit: %u %%",settings_.brightness);
    board_.text(label,24,145,BoardAdapter::foreground,1);
    drawSlider(board_,167,settings_.brightness);
    board_.text("Tempo (Oben nach unten)",24,187,BoardAdapter::foreground,1);
    const unsigned hundredths=LedModes::rowDurationMs(settings_.lightTempo)/10;
    std::snprintf(label,sizeof(label),"%u,%02u s / Reihe",hundredths/100,hundredths%100);
    board_.text(label,212,187,BoardAdapter::accent,1);
    drawSlider(board_,209,settings_.lightTempo);
  }
  if(view_==View::root)board_.text(rootPage_==2 ? "Seite 3 / 3  -  nach unten wischen" : rootPage_==1 ? "Seite 2 / 3  -  nach oben oder unten wischen" : "Seite 1 / 3  -  nach oben wischen",16,226,BoardAdapter::accent,1);
  else board_.text(message_,16,226,BoardAdapter::accent,1);
  board_.present();
}
