#pragma once

#include "board_adapter.h"

class SoundDriver;

class CatJump {
 public:
  unsigned speedLevel() const{return clearedDogs_>=14 ? 50 : clearedDogs_*50/14;}
  unsigned lives() const{return lives_;}
  bool won() const{return won_;}
  void reset(SoundDriver& sound);
  void touch(const TouchPoint& point);
  void tick();
  void render(BoardAdapter& board) const;

 private:
  static constexpr int groundY = BoardAdapter::height - 20;
  static constexpr int catX = 30;
  static constexpr int catWidth = 30;
  static constexpr int catHeight = 22;
  static constexpr int dogWidth = 32;
  static constexpr int dogHeight = 22;

  uint8_t jumpDurationForCurrentDog() const;
  SoundDriver* sound_ = nullptr;
  float catY_ = groundY - catHeight;
  float dogX_ = BoardAdapter::width + 30.0f;
  uint16_t score_ = 0, animationFrame_=0;
  uint8_t lives_=3;
  uint8_t clearedDogs_ = 0;
  uint8_t jumpFrame_ = 0;
  uint8_t jumpDurationFrames_ = 32;
  uint8_t scoreFrames_ = 0;
  bool jumping_ = false;
  bool running_ = true;
  bool won_ = false;
};
