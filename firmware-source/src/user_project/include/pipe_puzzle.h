#pragma once
#include "board_adapter.h"
#include "pipe_levels.h"
class SoundDriver;
class PipePuzzle {
 public:
  void reset(SoundDriver& sound);void touch(const TouchPoint& point);void tick(){};void render(BoardAdapter& board) const;
  unsigned levelIndex() const{return level_;}bool isSolved() const{return solved_;}
 private:
  void load(unsigned level);bool solvedPath() const;
  SoundDriver* sound_=nullptr;PipeLevels::Board board_{};
  unsigned level_=0,moves_=0;uint16_t completed_=0;bool solved_=false;
};
