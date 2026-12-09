#pragma once

#include "board_adapter.h"

class SoundDriver;

class AquariumCatch {
 public:
  void reset(SoundDriver& sound);
  void touch(const TouchPoint& point);
  void tick();
  void render(BoardAdapter& board) const;

 private:
  void respawn(unsigned index);
  enum class FishKind { normal, gold, puffer };
  struct Fish { int x, y, direction; FishKind kind; };
  Fish fish_[3]{};
  SoundDriver* sound_=nullptr;
  unsigned frame_=0, score_=0, spawn_=0, best_=0;
  unsigned chances_=5, feedbackUntil_=0;
  const char* feedback_="";
};

class AxolotlDodger {
 public:
  void reset(SoundDriver& sound);
  void touch(const TouchPoint& point);
  void steer(int x);
  void tick();
  void render(BoardAdapter& board) const;

 private:
  struct Trash { int x=0, y=0; unsigned kind=0; bool active=false; };
  Trash trash_[5]{};
  SoundDriver* sound_=nullptr;
  unsigned frame_=0, nextDrop_=0, spawn_=0, passed_=0;
  int x_=160, target_=160;
  bool running_=true;
};

class AxolotlCave {
 public:
  void reset(SoundDriver& sound);
  void touch(const TouchPoint& point);
  void tick(bool rising);
  void render(BoardAdapter& board) const;

 private:
  struct Gate { int x, center; };
  Gate gates_[2]{};
  SoundDriver* sound_=nullptr;
  unsigned frame_=0, passed_=0, nextGap_=0;
  float y_=138, velocity_=0;
  bool running_=true;
};
