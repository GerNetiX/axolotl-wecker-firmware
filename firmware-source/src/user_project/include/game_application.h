#pragma once
#include "arkanoid.h"
#include "board_adapter.h"
#include "cat_jump.h"
#include "frogger.h"
#include "nibbles.h"
#include "pipe_puzzle.h"
#include "pac_maze.h"
#include "sound_driver.h"
#include "space_invaders.h"
#include "game_controls.h"
#include "aquarium_games.h"

class GameApplication {
 public:
  explicit GameApplication(BoardAdapter* board = nullptr, SoundDriver* sound = nullptr)
      : board_(board ? *board : ownedBoard_), sound_(sound ? *sound : ownedSound_) {}
  void begin(bool initializeHardware = true);
  void tick();
  void tick(uint32_t now, const TouchPoint& touch);
  void resume(uint32_t now);
  void refreshStatus() {
    if (screen_ == Screen::menu) renderMenu();
    else if (screen_ == Screen::difficulty) renderDifficulty();
  }
  void cancelTouchInput() { wasPressed_ = false; gameTouchActive_ = false; ignoreUntilRelease_ = true; }
  void showMenu(uint32_t now);
  bool gameOpen() const {
    return screen_!=Screen::boot && screen_!=Screen::menu && screen_!=Screen::difficulty;
  }
  bool takeSettingsRequest() { const bool value = settingsRequested_; settingsRequested_ = false; return value; }
  bool takeClockRequest() { const bool request = clockRequested_; clockRequested_ = false; return request; }
 private:
  enum class Screen { boot, menu, difficulty, nibbles, frogger, arkanoid, catJump, spaceInvaders, pacMaze, pipePuzzle, aquariumCatch, axolotlDodger, axolotlCave };
  uint8_t menuItemCount() const { return gamesMenu_ ? 10 : 3; }
  uint8_t menuPageCount() const { return (menuItemCount() + 2) / 3; }
  void renderMenu();
  void renderDifficulty();
  bool choosingPac_=false;
  uint32_t nibblesIntervalMs_=130;
  void renderBoot(uint32_t elapsedMs);
  void renderActiveGame();
  BoardAdapter ownedBoard_;
  SoundDriver ownedSound_;
  BoardAdapter& board_;
  SoundDriver& sound_;
  Nibbles nibbles_;
  Frogger frogger_;
  Arkanoid arkanoid_;
  CatJump catJump_;
  SpaceInvaders spaceInvaders_;
  PipePuzzle pipePuzzle_;
  PacMaze pacMaze_;
  AquariumCatch aquariumCatch_; AxolotlDodger axolotlDodger_; AxolotlCave axolotlCave_;
  bool clockRequested_=false, settingsRequested_=false, gamesMenu_=false;
  Screen screen_ = Screen::boot;
  bool wasPressed_ = false;
  bool gameTouchActive_ = false, ignoreUntilRelease_ = false;
  GameControls::Swipe swipe_;
  uint32_t contactStartMs_ = 0, contactLastMs_ = 0, contactMaxGapMs_ = 0;
  uint16_t contactSamples_ = 0, contactDirections_ = 0;
  int16_t contactMinX_ = 0, contactMaxX_ = 0, contactMinY_ = 0, contactMaxY_ = 0;
  uint32_t lastFrameMs_ = 0;
  uint32_t bootStartMs_ = 0;
  int16_t touchStartX_ = 0;
  int16_t touchStartY_ = 0;
  int16_t lastTouchY_ = 0;
  uint8_t menuPage_ = 0;
};
