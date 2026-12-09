#pragma once
#include "wifi_setup_application.h"
#include "clock_model.h"
#include "led_modes.h"

struct DisplaySettings {
  uint8_t theme=0, lights=0, brightness=100, lightStyle=0, volume=15, lightTempo=LedModes::defaultTempo, presenceOnly=0, transportMode=0;
  static constexpr std::array<unsigned,4> clockReturnSeconds{30,60,120,0};
  uint8_t clockReturnOption=1;
  static constexpr std::array<unsigned,4> displayDimMinutes{0,1,5,10};
  static constexpr std::array<unsigned,4> displayOffMinutes{5,10,15,0};
  uint8_t displayDimOption=1, displayOffOption=0;
  bool keepGamesOpen=false;
  bool automaticTheme=false;
  uint8_t dayTheme=0;
  uint8_t dayNightThreshold=50;
  bool wagOnHour=false, wagOnAlarm=false, wagOnArrival=false;
  uint8_t hourlyStartHour=7, hourlyEndHour=22;
  uint8_t displayBrightness=100, headlightThreshold=30, headlightIdleOption=3;
  bool headlightOffWhenBright=false, headlightPresenceOnly=false;
  uint16_t servoRestPulse=1500;
  static constexpr std::array<unsigned,4> headlightIdleMinutes{1,5,15,0};
  unsigned displayBrightnessPercent() const { return 10+(90*displayBrightness+50)/100; }
  unsigned headlightIdleMs() const { return headlightIdleMinutes[headlightIdleOption]*60000; }
  int headlightThresholdAdc() const { return 100+(int(headlightThreshold)*600+50)/100; }
  int dayNightThresholdAdc() const { return 100+(int(dayNightThreshold)*600+50)/100; }
  unsigned clockIdleTimeoutMs() const { return clockReturnSeconds[clockReturnOption]*1000; }
  unsigned displayDimTimeoutMs() const { return displayDimMinutes[displayDimOption]*60000; }
  unsigned displayOffTimeoutMs() const { return displayOffMinutes[displayOffOption]*60000; }
  ClockSettings clock;
  using Record=std::array<uint8_t,49>;
  Record record() const {
    Record bytes{22,theme,lights,brightness};
    for(size_t i=0;i<4;++i) {
      const auto& alarm=clock.alarms[i];
      bytes[4+i*6]=alarm.hour;bytes[5+i*6]=alarm.minute;
      bytes[6+i*6]=alarm.enabled;bytes[7+i*6]=alarm.weekdays;
      bytes[8+i*6]=unsigned(alarm.flashLeds) | (unsigned(alarm.wagTail)<<1);
      bytes[9+i*6]=static_cast<uint8_t>(alarm.tone);
    }
    bytes[28]=lightStyle;bytes[29]=volume;bytes[30]=lightTempo;bytes[31]=presenceOnly;bytes[32]=transportMode;
    bytes[33]=clockReturnOption;
    bytes[34]=keepGamesOpen;
    bytes[35]=unsigned(wagOnHour) | (unsigned(wagOnAlarm)<<1) | (unsigned(wagOnArrival)<<2);
    bytes[36]=displayBrightness;
    bytes[37]=headlightThreshold;
    bytes[38]=headlightIdleOption;
    bytes[39]=unsigned(headlightOffWhenBright) | (unsigned(headlightPresenceOnly)<<1);
    bytes[40]=automaticTheme;
    bytes[41]=dayTheme;
    bytes[42]=displayDimOption;
    bytes[43]=displayOffOption;
    bytes[44]=dayNightThreshold;
    bytes[45]=servoRestPulse&255;
    bytes[46]=servoRestPulse>>8;
    bytes[47]=hourlyStartHour;
    bytes[48]=hourlyEndHour;
    return bytes;
  }
  bool restore(const uint8_t* bytes,size_t size) {
    if(!bytes || size<4) return false;
    const bool legacy=bytes[0]==2 && size==20;
    const bool withTones=bytes[0]==22 && size==49;
    const size_t globalShift=withTones ? 4 : 0;
    const bool withHourlySchedule=withTones || (bytes[0]==21 && size==45);
    const bool withServoRest=withHourlySchedule || (bytes[0]==20 && size==43);
    const bool withDayNightThreshold=withServoRest || (bytes[0]==19 && size==41);
    const bool withLegacyDayNightThreshold=bytes[0]==18 && size==41;
    const bool withV17DayNightThreshold=bytes[0]==17 && size==41;
    const bool withV16DayNightThreshold=bytes[0]==16 && size==41;
    const bool withDisplaySleep=withDayNightThreshold || withLegacyDayNightThreshold || withV17DayNightThreshold || withV16DayNightThreshold || (bytes[0]==15 && size==40);
    const bool withAutomaticTheme=withDisplaySleep || (bytes[0]==14 && size==38);
    const bool withEnergy=withAutomaticTheme || (bytes[0]==13 && size==36);
    const bool withTailOptions=withEnergy || (bytes[0]==12 && size==32);
    const bool withGameException=withTailOptions || (bytes[0]==11 && size==31);
    const bool withClockReturn=withGameException || (bytes[0]==10 && size==30);
    const bool withTransport=withClockReturn || (bytes[0]==9 && size==29);
    const bool withPresence=withTransport || (bytes[0]==8 && size==28);
    const bool withTempo=withPresence || (bytes[0]==7 && size==27);
    const bool withVolume=withTempo || ((bytes[0]==5 || bytes[0]==6) && size==26);
    const bool extendedLights=withTempo || bytes[0]==6;
    const bool current=withVolume || (bytes[0]==4 && size==25) || withTones;
    if(!legacy && !current && !(bytes[0]==3 && size==24)) return false;
    if(bytes[1]>=(withEnergy ? BoardAdapter::themeCount : 3u) || bytes[2]>(extendedLights ? 11 : current ? 5 : 2) || (legacy ? bytes[3]!=0 : bytes[3]>100)) return false;
    if((current && bytes[24+globalShift]>(withTempo ? LedModes::styleCount-1 : extendedLights ? 3u : 2u)) || (withVolume && bytes[25+globalShift]>100) || (withTempo && bytes[26+globalShift]>100) || (withPresence && bytes[27+globalShift]>1) || (withTransport && bytes[28+globalShift]>1))return false;
    if(withClockReturn && bytes[29+globalShift]>=clockReturnSeconds.size()) return false;
    if(withGameException && bytes[30+globalShift]>1) return false;
    if(withTailOptions && bytes[31+globalShift]>7) return false;
    if(withEnergy && (bytes[32+globalShift]>100 || bytes[33+globalShift]>100 ||
                      bytes[34+globalShift]>=headlightIdleMinutes.size() || bytes[35+globalShift]>3)) return false;
    if(withAutomaticTheme && (bytes[36+globalShift]>1 || bytes[37+globalShift]>=BoardAdapter::themeCount ||
                              bytes[37+globalShift]==BoardAdapter::nightTheme)) return false;
    if(withDisplaySleep && (bytes[38+globalShift]>=displayDimMinutes.size() || bytes[39+globalShift]>=displayOffMinutes.size())) return false;
    if((withDayNightThreshold || withLegacyDayNightThreshold || withV17DayNightThreshold || withV16DayNightThreshold) && bytes[40+globalShift]>100) return false;
    if(withServoRest) {
      const uint16_t rest=uint16_t(bytes[41+globalShift])|(uint16_t(bytes[42+globalShift])<<8);
      if(rest<1200 || rest>1800) return false;
    }
    if(withHourlySchedule && (bytes[43+globalShift]>23 || bytes[44+globalShift]>23))return false;
    DisplaySettings candidate;
    candidate.dayTheme=bytes[1]==BoardAdapter::nightTheme ? 0 : bytes[1];
    if(withAutomaticTheme) {
      candidate.automaticTheme=bytes[36]!=0;
      candidate.dayTheme=bytes[37];
    }
    if(withDayNightThreshold) candidate.dayNightThreshold=bytes[40+globalShift];
    else if(withLegacyDayNightThreshold || withV17DayNightThreshold || withV16DayNightThreshold) {
      const int previousAdc=withV16DayNightThreshold
          ? 100+int(bytes[40])*20
          : withV17DayNightThreshold
              ? 300+(int(bytes[40])*850+50)/100
              : 180+(int(bytes[40])*140+50)/100;
      int migrated=((previousAdc-100)*100+300)/600;
      if(migrated<0)migrated=0;
      if(migrated>100)migrated=100;
      candidate.dayNightThreshold=uint8_t(migrated);
    }
    if(withServoRest) candidate.servoRestPulse=uint16_t(bytes[41+globalShift])|(uint16_t(bytes[42+globalShift])<<8);
    if(withHourlySchedule) { candidate.hourlyStartHour=bytes[43+globalShift];candidate.hourlyEndHour=bytes[44+globalShift]; }
    if(withEnergy) {
      candidate.displayBrightness=bytes[32+globalShift];
      if(withDayNightThreshold) candidate.headlightThreshold=bytes[33+globalShift];
      else {
        int migrated=(int(bytes[33+globalShift])*20+3)/6;
        if(migrated>100)migrated=100;
        candidate.headlightThreshold=uint8_t(migrated);
      }
      candidate.headlightIdleOption=bytes[34+globalShift];
      candidate.headlightOffWhenBright=bytes[35+globalShift]&1;
      candidate.headlightPresenceOnly=bytes[35+globalShift]&2;
    }
    if(withDisplaySleep) {
      candidate.displayDimOption=bytes[38+globalShift];
      candidate.displayOffOption=bytes[39+globalShift];
    }
    if(withTailOptions) {
      candidate.wagOnHour=bytes[31+globalShift]&1;
      candidate.wagOnAlarm=bytes[31+globalShift]&2;
      candidate.wagOnArrival=bytes[31+globalShift]&4;
    }
    if(withGameException) candidate.keepGamesOpen=bytes[30+globalShift]!=0;
    if(withClockReturn) candidate.clockReturnOption=bytes[29+globalShift];
    if(withTempo) candidate.lightTempo=bytes[26+globalShift];
    if(withPresence) candidate.presenceOnly=bytes[27+globalShift];
    if(withTransport) candidate.transportMode=bytes[28+globalShift];
    candidate.volume=withVolume ? bytes[25+globalShift] : 15;candidate.lightStyle=current ? bytes[24+globalShift] : 0;candidate.theme=bytes[1];candidate.lights=bytes[2];candidate.brightness=legacy ? 100 : bytes[3];
    for(size_t i=0;i<4;++i) {
      const size_t stride=legacy ? 4 : withTones ? 6 : 5;
      const size_t offset=4+i*stride;
      if(bytes[offset]>23 || bytes[offset+1]>59 || bytes[offset+2]>1 || bytes[offset+3]>127 || (!legacy && bytes[offset+4]>3) || (withTones && bytes[offset+5]>=AlarmTones::count))return false;
      auto& alarm=candidate.clock.alarms[i];
      alarm.hour=bytes[offset];alarm.minute=bytes[offset+1];alarm.enabled=bytes[offset+2];alarm.weekdays=bytes[offset+3];
      alarm.flashLeds=!legacy && (bytes[offset+4]&1);alarm.wagTail=!legacy && (bytes[offset+4]&2);
      if(withTones)alarm.tone=static_cast<AlarmTone>(bytes[offset+5]);
    }
    *this=candidate;return true;
  }
  bool restore(const Record& bytes) { return restore(bytes.data(),bytes.size()); }
  uint32_t encode() const { return 0x01000000u | (uint32_t(lights)<<8) | theme; }
  bool decode(uint32_t value) {
    if ((value & 0xffff0000u) != 0x01000000u || (value & 255)>2 || ((value>>8)&255)>2) return false;
    theme=value&255; lights=(value>>8)&255; return true;
  }
};
class SettingsApplication {
 public:
  SettingsApplication(BoardAdapter& board, WifiPlatform& wifi) : board_(board), wifi_(wifi,board) {}
  void load(DisplaySettings settings) { settings_=settings; appliedTheme_=BoardAdapter::themeCount; applyTheme(); }
  bool updateAmbientLight(int raw);
  const DisplaySettings& values() const { return settings_; }
  void show() { rootTracking_=false; rootPage_=0; activeSlider_=nullptr; view_=View::root; held_=true; dirty_=true; menuRequested_=false; clockRequested_=false; message_=""; }
  void showAlarm(unsigned index) {
    if(index>=4) return;
    show();selectedAlarm_=index;view_=View::editAlarm;
  }
  bool takeClockRequest() { bool value=clockRequested_;clockRequested_=false;return value; }
  int takeServoCalibrationPulse() { int value=servoCalibrationPulse_;servoCalibrationPulse_=-1;return value; }
  bool takeServoTestRequest() { bool value=servoTestRequested_;servoTestRequested_=false;return value; }
  int takeTonePreviewRequest() { int value=tonePreview_;tonePreview_=-1;return value; }
  bool takeVolumeTestRequest() { bool value=volumeTestRequested_;volumeTestRequested_=false;return value; }
  bool servoCalibrationMode() const { return view_==View::servoCalibration; }
  int servoCalibrationPosition() const { return servoCalibrationPosition_; }
  void tick(uint64_t now, const TouchPoint& touch, bool visible);
  bool takeMenuRequest() { bool value=menuRequested_; menuRequested_=false; return value; }
  bool takeChanged() { bool value=changed_; changed_=false; return value; }
  void saved(bool ok) { message_=ok ? "Gespeichert" : "Speichern fehlgeschlagen"; dirty_=true; }
 private:
  enum class View { root, display, nightThreshold, lights, wifi, editAlarm, volume, toneAlarms, alarmTone, displayControl, transportMode, tailOptions, hourlySchedule, servoCalibration, energy, headlightEnergy };
  void render();
  bool applyTheme();
  unsigned appliedTheme_=BoardAdapter::themeCount;
  bool lightKnown_=false, ambientDark_=false;
  int ambientRaw_=-1, ambientFiltered_=-1;
  BoardAdapter& board_;
  WifiSetupApplication wifi_;
  DisplaySettings settings_;
  View view_=View::root;
  unsigned selectedAlarm_=0;
  uint8_t selectedTone_=0;
  int tonePreview_=-1;
  bool rootTracking_=false;
  unsigned rootPage_=0;
  int rootX_=0,rootY_=0,rootLastX_=0,rootLastY_=0;
  uint8_t* activeSlider_=nullptr;
  int servoCalibrationPulse_= -1;
  int servoCalibrationPosition_=1500;
  bool servoTestRequested_=false;
  bool volumeTestRequested_=false;
  uint8_t dragStart_=100;
  bool held_=true, dirty_=true, menuRequested_=false, clockRequested_=false, changed_=false;
  const char* message_="";
};
