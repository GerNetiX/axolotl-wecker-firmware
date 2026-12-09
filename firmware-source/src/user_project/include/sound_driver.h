#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "alarm_tones.h"
#include "clap_detector.h"
enum class SoundEffect : uint8_t { gameStart, move, collect, hit, brick, paddle, lifeLost, gameOver };
class SoundDriver {
 public:
  struct Note { uint16_t frequency; uint16_t durationMs; };
  // Manual service is for deterministic host tests; products use the worker.
  explicit SoundDriver(bool background = true) : background_(background) {}
  void begin(bool microphone = false);
  void tick();
  void play(SoundEffect effect);
  void playAlarmTone(AlarmTone tone);
  void stopAlarmTone();
  bool alarmTonePlaying() const {
    const auto command = command_.load();
    return ready_ && (command & 0x80) && command != completed_.load();
  }
  void setVolumePercent(uint8_t percent);
  bool ready() const { return ready_.load(); }
  bool microphoneReady() const { return ready_.load() && microphoneReady_.load(); }
  bool takeClap() { return clap_.exchange(false); }
  uint8_t volumePercent() const { return volumePercent_.load(); }
 private:
  static void audioTask(void* context);
  bool serviceAudio();
  void serviceMicrophone();
  bool prepareTone(AlarmTone tone, uint32_t request);
  void post(uint8_t command);
  bool writePcm(const int16_t* samples, size_t frames);
  bool writeCodecRegister(uint8_t reg, uint8_t value);
  bool background_;
  std::atomic<bool> ready_{false};
  std::atomic<bool> microphoneReady_{false}, clap_{false};
  ClapDetector clapDetector_;
  uint64_t speakerQuietUntilMs_ = 0;
  std::atomic<uint8_t> volumePercent_{70};
  std::atomic<uint32_t> command_{0}, completed_{0};
  uint32_t current_ = 0, frame_ = 0;
  AlarmTone cachedTone_ = static_cast<AlarmTone>(255);
};
