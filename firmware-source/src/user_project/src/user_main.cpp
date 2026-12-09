#include "user/user_app.h"
#include "board_adapter.h"
#include "bringup_protocol.h"
#include "wiring.h"
#include "sound_driver.h"
#include "project_clock.h"
#include "screen_view.h"
#include "game_application.h"
#include "settings_application.h"
#include "esp_wifi_platform.h"
#include "aquarium_view.h"
#include "nvs.h"
#include <memory>
#include <esp_adc/adc_oneshot.h>
#include <cstdio>

#include <string_view>

#include <driver/i2c_master.h>
#include <driver/uart.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#if !defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG) || defined(CONFIG_ESP_CONSOLE_UART)
#error "The Axolotl radar shares the default UART0 pins. Enable the native USB console."
#endif

namespace {
constexpr char tag[] = "axolotl-bringup";
constexpr uart_port_t radarUart = UART_NUM_1;
constexpr uint64_t briefTailWagMs = 2100;

bool scanForPwm(i2c_master_bus_handle_t bus) {
  bool pwmFound = false;
  ESP_LOGI(tag, "I2C0 scan (SDA GPIO16, SCL GPIO15)");
  for (unsigned address = 0x08; address <= 0x77; ++address) {
    const esp_err_t result = i2c_master_probe(bus, address, 10);
    if (result == ESP_ERR_NOT_FOUND) continue;
    if (result != ESP_OK) {
      ESP_LOGE(tag, "I2C scan failed at 0x%02x: %s", address, esp_err_to_name(result));
      return false;
    }
    ESP_LOGI(tag, "I2C ACK at 0x%02x", address);
    if (address == Wiring::pwmAddress) return true;
  }
  if (!pwmFound) ESP_LOGW(tag, "Expected PWM address 0x%02x did not respond",
                          static_cast<unsigned>(Wiring::pwmAddress));
  return pwmFound;
}

i2c_master_dev_handle_t ledDevice = nullptr;

const char* startLeds() {
  i2c_master_bus_handle_t bus = nullptr;
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return "I2C-Busfehler";
  if (!scanForPwm(bus)) return "I2C-Scan: siehe USB";

  i2c_device_config_t config{};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address = Wiring::pwmAddress;
  config.scl_speed_hz = 100000;
  i2c_master_dev_handle_t device = nullptr;
  if (i2c_master_bus_add_device(bus, &config, &device) != ESP_OK) return "I2C-Fehler";

  const uint8_t mode1[]{0x00, 0x20};  // Auto-increment, no group address.
  const uint8_t mode2[]{0x01, 0x10};  // Open drain, inverted (active LOW), update on STOP.
  constexpr auto pwm = Bringup::ledChannel(-1);
  const bool ok = i2c_master_transmit(device, mode2, sizeof(mode2), 50) == ESP_OK &&
                  i2c_master_transmit(device, mode1, sizeof(mode1), 50) == ESP_OK &&
                  i2c_master_transmit(device, pwm.data(), pwm.size(), 50) == ESP_OK;
  if (ok) ledDevice = device;
  else i2c_master_bus_rm_device(device);
  return ok ? "Regenbogen: alle LEDs" : "PCA9685 Schreibfehler";
}

bool startRadarUart() {
  uart_config_t config{};
  config.baud_rate = Wiring::radarBaud;
  config.data_bits = UART_DATA_8_BITS;
  config.parity = UART_PARITY_DISABLE;
  config.stop_bits = UART_STOP_BITS_1;
  config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  config.source_clk = UART_SCLK_DEFAULT;
  return uart_param_config(radarUart, &config) == ESP_OK &&
         uart_set_pin(radarUart, Wiring::radarTx, Wiring::radarRx,
                      UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK &&
         uart_driver_install(radarUart, 1024, 0, 0, nullptr, 0) == ESP_OK;
}

adc_oneshot_unit_handle_t lightAdc = nullptr;
bool startLightSensor() {
  adc_oneshot_unit_init_cfg_t unit{};
  unit.unit_id = ADC_UNIT_1;
  if (adc_oneshot_new_unit(&unit, &lightAdc) != ESP_OK) return false;
  adc_oneshot_chan_cfg_t channel{};
  channel.atten = ADC_ATTEN_DB_12;
  channel.bitwidth = ADC_BITWIDTH_12;
  if (adc_oneshot_config_channel(lightAdc, ADC_CHANNEL_1, &channel) != ESP_OK) {
    adc_oneshot_del_unit(lightAdc);
    lightAdc = nullptr;
    return false;
  }
  return true;
}

// Display backlight owns channel 7 / timer 3; servo uses channel 0 / timer 0.
bool startServo() {
  ledc_timer_config_t timer{};
  timer.speed_mode = LEDC_LOW_SPEED_MODE;
  timer.duty_resolution = LEDC_TIMER_14_BIT;
  timer.timer_num = LEDC_TIMER_0;
  timer.freq_hz = 50;
  timer.clk_cfg = LEDC_AUTO_CLK;
  if (ledc_timer_config(&timer) != ESP_OK) return false;
  ledc_channel_config_t channel{};
  channel.gpio_num = Wiring::servoPin;
  channel.speed_mode = LEDC_LOW_SPEED_MODE;
  channel.channel = LEDC_CHANNEL_0;
  channel.timer_sel = LEDC_TIMER_0;
  channel.duty = 0;
  return ledc_channel_config(&channel) == ESP_OK;
}
bool setServoPulse(unsigned microseconds) {
  if (microseconds < 1200 || microseconds > 1800) return false;
  const unsigned duty = (microseconds * 16384u + 10000u) / 20000u;
  return ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty) == ESP_OK &&
         ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0) == ESP_OK;
}

DisplaySettings loadDisplaySettings() {
  DisplaySettings settings;
  nvs_handle_t handle;
  if (nvs_open("lenes_display",NVS_READONLY,&handle)==ESP_OK) {
    uint32_t value=0;
    if(nvs_get_u32(handle,"choices",&value)==ESP_OK) settings.decode(value);
    DisplaySettings::Record bytes{};size_t size=bytes.size();
    if(nvs_get_blob(handle,"config",bytes.data(),&size)==ESP_OK && size<=bytes.size()) settings.restore(bytes.data(),size);
    nvs_close(handle);
  }
  return settings;
}
bool saveDisplaySettings(const DisplaySettings& settings) {
  nvs_handle_t handle;
  if(nvs_open("lenes_display",NVS_READWRITE,&handle)!=ESP_OK) return false;
  const auto bytes=settings.record();
  bool ok=nvs_set_blob(handle,"config",bytes.data(),bytes.size())==ESP_OK;
  if(ok) ok=nvs_commit(handle)==ESP_OK;
  nvs_close(handle); return ok;
}

void run(void*) {
  BoardAdapter display;
  display.begin();
  const char* leds = startLeds();
  const bool uartReady = startRadarUart();
  const bool lightReady = startLightSensor();
  SoundDriver sound;
  sound.setVolumePercent(15);
  sound.begin(false);
  // Large game state lives on the heap, not the hardware task stack.
  auto games = std::make_unique<GameApplication>(&display, &sound);
  auto wifi = std::make_unique<EspWifiPlatform>();
  auto settings = std::make_unique<SettingsApplication>(display,*wifi);
  settings->load(loadDisplaySettings());
  ClockModel alarmModel;alarmModel.restore(settings->values().clock,0);
  bool alarmVisible=false, alarmTouchHeld=true;
  
  uint64_t alarmStartedMs=0;
  bool tailEffectActive=false;
  unsigned tailPulse=0;
  bool tailReturningToRest=false;
  uint64_t tailReturnStartedMs=0;
  unsigned tailReturnFromPulse=1500;
  bool servoCalibrationTestActive=false;
  uint64_t servoCalibrationTestStartedMs=0;
  uint64_t briefTailStartedMs=0;
  bool briefTailActive=false;
  unsigned briefTailCycles=0;
  uint64_t briefTailDurationMs=briefTailWagMs;
  bool transportBlocked=settings->values().transportMode;
  gpio_config_t buttonConfig{};
  buttonConfig.pin_bit_mask = 1ULL << Wiring::buttonPin;
  buttonConfig.mode = GPIO_MODE_INPUT;
  buttonConfig.pull_up_en = GPIO_PULLUP_ENABLE;
  buttonConfig.pull_down_en = GPIO_PULLDOWN_DISABLE;
  buttonConfig.intr_type = GPIO_INTR_DISABLE;
  const bool buttonReady = gpio_config(&buttonConfig) == ESP_OK;
  Bringup::DebouncedButton button;
  unsigned buttonPresses = 0;
  char buttonLabel[48] = "Taster: bereit (GPIO14)";
  if (!buttonReady) std::snprintf(buttonLabel, sizeof(buttonLabel), "Taster: Initialisierungsfehler");
  bool servoReady = startServo();
  bool buttonArmed = false;
  char servoLabel[48];
  std::snprintf(servoLabel, sizeof(servoLabel), "%s", transportBlocked ? "Servo: Transportmodus gesperrt" : servoReady ? "Servo: bereit" : "Servo: Initialisierungsfehler");
  ESP_LOGI(tag, "Servo: no startup movement");
  bool tonePlayed = false;
  const int64_t toneAt = esp_timer_get_time() + 3000000;
  int64_t nextLightRead = 0;
  int64_t nextLightDiagnostic = 0;
  int lightRaw = -1;
  bool headlightRoomIsBright=false;
  int appliedDisplayBrightness=-1;
  char lightLabel[40] = "Licht: ADC nicht bereit";

  Bringup::RadarFrames frames;
  Bringup::PresenceTransition presenceTransition;
  int64_t lastFrame = 0;
  unsigned radarBytes = 0, radarValidFrames = 0;
  int64_t nextRadarDiagnostic = 0;
  const char* previous = nullptr;
  const int64_t rainbowStart = esp_timer_get_time();
  int64_t nextLedChange = 0;
  LedModes::RowPulse rowPulse;
  uint64_t previousLedMs = rainbowStart / 1000;
  int previousSector = -1;
  ProjectClock clock;
  ClockSample clockSample;
  int hourlyDayKey=0;
  uint32_t observedHours=0;
  Axolotl::Navigation navigation;
  int64_t nextClockSample = 0;
  bool uiDirty = true;
  int64_t nextAquariumFrame = 0;
  uint64_t lastTouchMs = esp_timer_get_time() / 1000;
  ESP_LOGI(tag, "UI started: aquarium clock, Apps, Hardware and Settings");
  while (true) {
    bool ledChanged = false;
    const auto touch = display.readTouch();
    const uint64_t nowMs=esp_timer_get_time()/1000;
    if (touch.pressed) lastTouchMs = nowMs;
    bool hourStarted=false;
    if (esp_timer_get_time() >= nextClockSample) {
      const ClockSample previousClock=clockSample;
      clockSample = clock.sample();
      if (clockSample.valid && previousClock.valid) {
        const int64_t elapsed=clockSample.utcSeconds-previousClock.utcSeconds;
        if (elapsed>0 && elapsed<=5 && previousClock.minute==59 && clockSample.minute==0) {
          if (hourlyDayKey!=clockSample.dayKey) {
            hourlyDayKey=clockSample.dayKey;
            observedHours=0;
          }
          const uint32_t hourBit=uint32_t{1}<<clockSample.hour;
          hourStarted=(observedHours&hourBit)==0;
          observedHours|=hourBit;
        }
      }
      nextClockSample = esp_timer_get_time() + 1000000;
      uiDirty = true;
      if (clockSample.valid && clockSample.second % 15 == 0)
        ESP_LOGI(tag, "Clock Berlin: %04d-%02d-%02d %02d:%02d:%02d", clockSample.year, clockSample.month, clockSample.day, clockSample.hour, clockSample.minute, clockSample.second);
    }
    clockSample.monotonicMs=nowMs;
    alarmModel.update(clockSample);
    const bool ringing=alarmModel.phase()==AlarmPhase::ringing;
    const bool settingsVisible=!ringing && navigation.screen()==Axolotl::Screen::settings;
    settings->tick(nowMs,touch,settingsVisible);
    sound.setVolumePercent(settings->values().volume);
    if(settingsVisible) {
      const int previewTone=settings->takeTonePreviewRequest();
      if(previewTone>=0) sound.playAlarmTone(static_cast<AlarmTone>(previewTone));
      if(settings->takeVolumeTestRequest()) sound.playAlarmTone(AlarmTone::noteBlock);
    }
    if(ringing) {
      if(!alarmVisible) {
        alarmVisible=true;alarmTouchHeld=true;alarmStartedMs=nowMs;
        sound.setVolumePercent(settings->values().volume);
        Axolotl::renderAlarm(display,alarmModel.activeAlarm(),alarmModel.settings().alarms[alarmModel.activeAlarm()]);
        ESP_LOGI(tag,"Alarm started: %u",unsigned(alarmModel.activeAlarm()+1));
      }
      if(!sound.alarmTonePlaying()) sound.playAlarmTone(alarmModel.activeTone());
      if(touch.pressed && !alarmTouchHeld && Axolotl::Rect{32,163,256,58}.contains(touch.x,touch.y)) alarmModel.stop();
      alarmTouchHeld=touch.pressed;
    } else if (settingsVisible) {
      if(settings->takeClockRequest()) {
        navigation.show(Axolotl::Screen::clock);uiDirty=true;
      } else if (settings->takeMenuRequest()) {
        navigation.show(Axolotl::Screen::apps); games->showMenu(nowMs);
      }
      if (settings->takeChanged()) {
        settings->saved(saveDisplaySettings(settings->values()));
        alarmModel.configure(settings->values().clock);
        nextLedChange=0;
        ESP_LOGI(tag,"Settings changed: theme=%u lights=%u",settings->values().theme,settings->values().lights);
      }
    } else if (navigation.screen() == Axolotl::Screen::apps) {
      games->tick(static_cast<uint32_t>(esp_timer_get_time()/1000),touch);
      if (games->takeClockRequest()) {
        navigation.show(Axolotl::Screen::clock);
        uiDirty = true;
        ESP_LOGI(tag, "Screen changed: clock");
      } else if (games->takeSettingsRequest()) {
        navigation.show(Axolotl::Screen::settings); settings->show();
        ESP_LOGI(tag,"Screen changed: settings");
      }
    } else if (navigation.touch(touch.pressed, touch.x, touch.y)) {
      uiDirty = true;
      if (navigation.screen() == Axolotl::Screen::apps)
        games->showMenu(static_cast<uint32_t>(esp_timer_get_time()/1000));
      const int editAlarm=navigation.takeAlarmRequest();
      if(editAlarm>=0) settings->showAlarm(unsigned(editAlarm));
      ESP_LOGI(tag, "Screen changed: %d", static_cast<int>(navigation.screen()));
    }
    if (buttonReady) {
      const bool wasPressed = button.pressed();
      const bool rawPressed = gpio_get_level(static_cast<gpio_num_t>(Wiring::buttonPin)) == 0;
      if (!rawPressed) buttonArmed = true;
      if (button.update(rawPressed, esp_timer_get_time()) && buttonArmed) {
        ++buttonPresses;
        alarmModel.stop();
        ESP_LOGI(tag,"Button GPIO14: acknowledge current alarm; no test sound or servo movement");
      }
      if (button.pressed() != wasPressed) {
        std::snprintf(buttonLabel, sizeof(buttonLabel), "Taster: %s (%u)", button.pressed() ? "gedrueckt" : "frei", buttonPresses);
        ledChanged = true;
      }
    }
    if (!tonePlayed && esp_timer_get_time() >= toneAt) {
      if (sound.ready() && !alarmVisible) {
        sound.play(SoundEffect::gameStart);
        ESP_LOGI(tag, "Speaker: startup tone, volume=%u%%",settings->values().volume);
      } else ESP_LOGE(tag, "Speaker: audio driver not ready");
      tonePlayed = true;
      ledChanged = true;
    }
    if (lightReady && esp_timer_get_time() >= nextLightRead) {
      int sum = 0;
      bool ok = true;
      for (int i = 0; i < 8; ++i) {
        int raw = 0;
        if (adc_oneshot_read(lightAdc, ADC_CHANNEL_1, &raw) != ESP_OK) { ok = false; break; }
        sum += raw;
      }
      if (ok) {
        lightRaw = sum / 8;
        std::snprintf(lightLabel, sizeof(lightLabel), "Licht: %d / 4095", lightRaw);
        if(esp_timer_get_time()>=nextLightDiagnostic) {
          ESP_LOGI(tag, "LDR GPIO2 raw=%d (8-sample mean, not lux)", lightRaw);
          nextLightDiagnostic=esp_timer_get_time()+1000000;
        }
      } else {
        lightRaw=-1;
        std::snprintf(lightLabel, sizeof(lightLabel), "Licht: Lesefehler");
      }
      if(settings->updateAmbientLight(lightRaw)) {
        uiDirty=true;
        if(alarmVisible)
          Axolotl::renderAlarm(display,alarmModel.activeAlarm(),alarmModel.settings().alarms[alarmModel.activeAlarm()]);
        else if(navigation.screen()==Axolotl::Screen::apps) games->refreshStatus();
        ESP_LOGI(tag,"Automatic display theme changed, light=%d",lightRaw);
      }
      nextLightRead = esp_timer_get_time() + 250000;
      ledChanged = true;
    }
    const char* radar = "UART-Initialisierungsfehler";
    bool arrived=false;
    if (uartReady) {
      uint8_t bytes[256];
      const int count = uart_read_bytes(radarUart, bytes, sizeof(bytes), 0);
      if (count > 0) {
        if (radarBytes == 0) ESP_LOG_BUFFER_HEX_LEVEL(tag, bytes, count < 64 ? count : 64, ESP_LOG_INFO);
        radarBytes += static_cast<unsigned>(count);
      }
      for (int i = 0; i < count; ++i) {
        if (frames.push(bytes[i])) {
          lastFrame = esp_timer_get_time();
          ++radarValidFrames;
          if (presenceTransition.update(frames.presence(), lastFrame)) {
            arrived=arrived || frames.presence();
            if (sound.ready() && !alarmVisible) sound.play(SoundEffect::gameStart);
            ESP_LOGI(tag, "Radar presence transition: %s; chime requested=%d", frames.presence() ? "Praesenz" : "Frei", sound.ready());
          }
        }
      }
      if (esp_timer_get_time() >= nextRadarDiagnostic) {
        ESP_LOGI(tag, "Radar RX GPIO%d baud=%d: bytes=%u valid_frames=%u", Wiring::radarRx, Wiring::radarBaud, radarBytes, radarValidFrames);
        nextRadarDiagnostic = esp_timer_get_time() + 5000000;
      }
      radar = lastFrame > 0 && esp_timer_get_time() - lastFrame < 2000000
          ? (frames.presence() ? "Praesenz" : "Frei") : "Warte auf UART-Daten";
    }
    const bool presenceFresh=lastFrame>0 && esp_timer_get_time()-lastFrame<2000000;
    const bool presenceDetected=presenceFresh && frames.presence();
    const auto& energy=settings->values();
    const uint64_t idleForMs=nowMs-lastTouchMs;
    const unsigned displayDimMs=energy.displayDimTimeoutMs();
    const unsigned displayOffMs=energy.displayOffTimeoutMs();
    const bool displayIdleOff=displayOffMs!=0 && idleForMs>=displayOffMs;
    const bool displayIdleDim=displayDimMs!=0 && idleForMs>=displayDimMs && !displayIdleOff;
    const unsigned requestedBrightness=energy.displayBrightnessPercent()*(displayIdleDim && !alarmVisible ? 15u : 100u)/100u;
    const int displayBrightness=int((requestedBrightness*255+50)/100);
    if (displayBrightness!=appliedDisplayBrightness) {
      display.setBrightness(uint8_t(displayBrightness));
      appliedDisplayBrightness=displayBrightness;
    }
    display.setBacklightSleeping(((energy.presenceOnly && !presenceDetected) || displayIdleOff) && !alarmVisible);
    // A small band around the configured threshold avoids flicker as the sensor fluctuates.
    if (!energy.headlightOffWhenBright || lightRaw<0) headlightRoomIsBright=false;
    else if (lightRaw>=energy.headlightThresholdAdc()) headlightRoomIsBright=true;
    else if (lightRaw<energy.headlightThresholdAdc()-50) headlightRoomIsBright=false;
    if (ledDevice && esp_timer_get_time() >= nextLedChange) {
      const unsigned phase = static_cast<unsigned>(((esp_timer_get_time() - rainbowStart) % 12000000) * 6144 / 12000000);
      const unsigned rowPhase = rowPulse.advance(nowMs - previousLedMs, energy.lightTempo,
                                                  energy.lightStyle==5 ? 4 : 3);
      previousLedMs = nowMs;
      const bool alarmFlash = alarmModel.flashLeds();
      const unsigned idleMs = energy.headlightIdleMs();
      const bool headlightSleeping =
          (energy.headlightOffWhenBright && headlightRoomIsBright) ||
          (energy.headlightPresenceOnly && !presenceDetected) ||
          (idleMs != 0 && nowMs-lastTouchMs >= idleMs);
      std::array<uint8_t,65> registers;
      if (alarmFlash) {
        registers=Bringup::dimPwm(Bringup::alarmFlash(nowMs-alarmStartedMs),energy.brightness);
        leds="LEDs: Weckblinken";
      } else if (headlightSleeping) {
        registers=Bringup::ledChannel(-1);
        leds="Kopflicht: Energiesparen";
      } else {
        const auto pwm=Bringup::ambientPwm(energy.lights,energy.lightStyle,phase,nowMs,rowPhase);
        const unsigned intensity=LedModes::level(energy.lightStyle,nowMs);
        registers=Bringup::dimPwm(pwm,energy.brightness*intensity/100);
        leds=LedModes::colors[energy.lights];
      }
      if (i2c_master_transmit(ledDevice, registers.data(), registers.size(), 50) == ESP_OK) {
        const int sector = phase / 1024;
        if (!headlightSleeping && sector != previousSector) {
          const auto rgb = Bringup::rainbow(phase);
          ESP_LOGI(tag, "Rainbow sector %d: R=%u G=%u B=%u", sector, rgb.red, rgb.green, rgb.blue);
          previousSector = sector;
        }
      } else {
        leds = "PCA9685 Schreibfehler";
        // Best effort: release all outputs and stop the sequence on failure.
        const auto off = Bringup::ledChannel(-1);
        i2c_master_transmit(ledDevice, off.data(), off.size(), 50);
        i2c_master_bus_rm_device(ledDevice);
        ledDevice = nullptr;
        ledChanged = true;
      }
      nextLedChange = esp_timer_get_time() + 25000;
    }
    const auto& tailSettings=settings->values();
    const bool servoCalibrationMode=settings->servoCalibrationMode();
    const bool alarmWag=alarmModel.phase()==AlarmPhase::ringing &&
                         (tailSettings.wagOnAlarm || alarmModel.wagTail());
    const unsigned currentHour=unsigned(clockSample.hour);
    const unsigned startHour=tailSettings.hourlyStartHour,endHour=tailSettings.hourlyEndHour;
    const bool withinHourlyWindow=startHour==endHour ||
        (startHour<endHour ? currentHour>=startHour && currentHour<endHour
                           : currentHour>=startHour || currentHour<endHour);
    const bool hourlyWag=tailSettings.wagOnHour && hourStarted && withinHourlyWindow;
    const bool arrivalWag=tailSettings.wagOnArrival && arrived && frames.presence();
    if (tailSettings.transportMode) {
      settings->takeServoCalibrationPulse();
      settings->takeServoTestRequest();
      servoCalibrationTestActive=false;
      tailReturningToRest=false;
      if (!transportBlocked && servoReady)
        ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,0);
      briefTailActive=false;
      tailEffectActive=false;
      tailPulse=0;
      if (!transportBlocked)
        std::snprintf(servoLabel,sizeof(servoLabel),"Servo: Transportmodus gesperrt");
    } else if (servoCalibrationMode && !alarmWag) {
      briefTailActive=false;
      tailReturningToRest=false;
      if(settings->takeServoTestRequest() && servoReady) {
        servoCalibrationTestActive=true;
        servoCalibrationTestStartedMs=nowMs;
        tailReturningToRest=false;
      }
      if(servoCalibrationTestActive && servoReady) {
        const uint64_t elapsed=nowMs-servoCalibrationTestStartedMs;
        const unsigned pulse=Bringup::servoCalibrationTestPulse(elapsed,unsigned(settings->servoCalibrationPosition()));
        if(elapsed>=3*Bringup::servoWagHalfPeriodMs+Bringup::servoSoftReturnMs)
          servoCalibrationTestActive=false;
        if(!tailEffectActive || tailPulse!=pulse) {
          servoReady=setServoPulse(pulse);tailEffectActive=servoReady;tailPulse=pulse;
          std::snprintf(servoLabel,sizeof(servoLabel),"Servo-Test: %u us",pulse);
        }
      } else {
        const int calibrationPulse=settings->takeServoCalibrationPulse();
        if(calibrationPulse>=0 && servoReady) {
          servoReady=setServoPulse(unsigned(calibrationPulse));
          tailEffectActive=servoReady;
          tailPulse=unsigned(calibrationPulse);
          std::snprintf(servoLabel,sizeof(servoLabel),"Servo-Test: %d us",calibrationPulse);
        } else if(servoReady && (!tailEffectActive || tailPulse!=unsigned(settings->servoCalibrationPosition()))) {
          const unsigned pulse=unsigned(settings->servoCalibrationPosition());
          servoReady=setServoPulse(pulse);
          tailEffectActive=servoReady;
          tailPulse=pulse;
          std::snprintf(servoLabel,sizeof(servoLabel),"Servo-Test: %u us",pulse);
        }
      }
    } else if (servoReady) {
      if (transportBlocked)
        std::snprintf(servoLabel,sizeof(servoLabel),"Servo: bereit");
      if (alarmWag) {
        briefTailActive=false;
        briefTailCycles=0;
        servoCalibrationTestActive=false;
        tailReturningToRest=false;
      } else if (!briefTailActive && (hourlyWag || arrivalWag)) {
        briefTailStartedMs=nowMs;
        briefTailActive=true;
        briefTailCycles=hourlyWag ? (clockSample.hour%12==0 ? 12 : unsigned(clockSample.hour%12)) : 0;
        briefTailDurationMs=briefTailCycles
            ? uint64_t(briefTailCycles)*2*Bringup::servoWagHalfPeriodMs
            : briefTailWagMs;
        ESP_LOGI(tag,"Tail wag: %s, cycles=%u",hourlyWag ? "full hour" : "arrival",briefTailCycles ? briefTailCycles : 1);
      }
      if (briefTailActive && nowMs-briefTailStartedMs>=briefTailDurationMs) {
        briefTailActive=false;
        briefTailCycles=0;
      }
      if (alarmWag || briefTailActive) {
        tailReturningToRest=false;
        const uint64_t started=alarmWag ? alarmStartedMs : briefTailStartedMs;
        const unsigned pulse=alarmWag
            ? Bringup::alarmTailPulse(nowMs-started,tailSettings.servoRestPulse)
            : briefTailCycles
                ? Bringup::hourlyTailPulse(nowMs-started,briefTailCycles,tailSettings.servoRestPulse)
                : Bringup::alarmTailPulse(nowMs-started,tailSettings.servoRestPulse);
        if (!tailEffectActive || pulse!=tailPulse) {
          tailEffectActive=true;
          tailPulse=pulse;
          servoReady=setServoPulse(pulse);
        }
      } else if (tailEffectActive) {
        if(!tailReturningToRest) {
          tailReturningToRest=true;
          tailReturnStartedMs=nowMs;
          tailReturnFromPulse=tailPulse;
        }
        const uint64_t elapsed=nowMs-tailReturnStartedMs;
        const unsigned rest=tailSettings.servoRestPulse;
        const unsigned pulse=elapsed>=Bringup::servoSoftReturnMs ? rest : unsigned(int(tailReturnFromPulse)+
            (int(rest)-int(tailReturnFromPulse))*int(elapsed)/int(Bringup::servoSoftReturnMs));
        if(pulse!=tailPulse) {
          servoReady=setServoPulse(pulse);
          tailPulse=pulse;
        }
        if(elapsed>=Bringup::servoSoftReturnMs) {
          tailEffectActive=false;
          tailPulse=0;
          tailReturningToRest=false;
          std::snprintf(servoLabel,sizeof(servoLabel),"Servo: Ruhe %u us",rest);
        }
      }
      if (!servoReady) {
        ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,0);
        std::snprintf(servoLabel,sizeof(servoLabel),"Servo: PWM-Fehler");
        ESP_LOGE(tag,"Tail servo PWM failed");
      }
    }
    transportBlocked=tailSettings.transportMode;
    if (previous == nullptr || std::string_view(previous) != radar) {
      ESP_LOGI(tag, "LED: %s, LD2412: %s", leds, radar);
      previous = radar;
      uiDirty = true;
    }
    if(alarmVisible && alarmModel.phase()!=AlarmPhase::ringing) {
      sound.stopAlarmTone();sound.setVolumePercent(settings->values().volume);alarmVisible=false;
      navigation.show(Axolotl::Screen::clock);uiDirty=true;
      ESP_LOGI(tag,"Alarm stopped");
    }
    const unsigned clockTimeoutMs = settings->values().clockIdleTimeoutMs();
    const bool keepGameOpen = settings->values().keepGamesOpen &&
                              navigation.screen() == Axolotl::Screen::apps && games->gameOpen();
    if (clockTimeoutMs != 0 && !keepGameOpen && !alarmVisible && navigation.screen() != Axolotl::Screen::clock &&
        nowMs - lastTouchMs >= clockTimeoutMs) {
      navigation.show(Axolotl::Screen::clock);
      uiDirty = true;
      ESP_LOGI(tag, "Screen changed: clock after touch inactivity");
    }
    if (!alarmVisible && navigation.screen() != Axolotl::Screen::apps && navigation.screen() != Axolotl::Screen::settings &&
        (uiDirty || (ledChanged && navigation.screen() == Axolotl::Screen::hardware))) {
      clockSample.monotonicMs=nowMs;
      Axolotl::renderScreen(display,navigation.screen(),clockSample,clock.connected(),
        {leds,radar,lightLabel,servoLabel,buttonLabel,sound.ready(),radarValidFrames,settings->values().volume},settings->values().clock,clock.rssi());
      uiDirty = false;
      nextAquariumFrame=esp_timer_get_time()+100000;
    } else if (!alarmVisible && navigation.screen()==Axolotl::Screen::clock && esp_timer_get_time()>=nextAquariumFrame) {
      clockSample.monotonicMs=nowMs;
      Axolotl::renderScreen(display,navigation.screen(),clockSample,clock.connected(),
        {leds,radar,lightLabel,servoLabel,buttonLabel,sound.ready(),radarValidFrames,settings->values().volume},settings->values().clock,clock.rssi());
      nextAquariumFrame=esp_timer_get_time()+100000;
    }
    vTaskDelay(pdMS_TO_TICKS(25));
  }
}
}

extern "C" void userMain() {
  if (xTaskCreate(run, "axolotl-bringup", 8192, nullptr, 2, nullptr) != pdPASS) {
    ESP_LOGE(tag, "Unable to start hardware test task");
  }
}

extern "C" void userTick() {}
