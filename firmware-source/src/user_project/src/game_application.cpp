#include "game_application.h"
#include "aquarium_view.h"
#include "navigation_controls.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <cstdio>

namespace {
const char* const gameNames[] = {"NIBBLES", "FROGGER", "ARKANOID", "CAT JUMP", "SPACE INVADERS", "PAC MAZE", "PIPE PUZZLE", "AQUARIUM-FANGER", "AXOLOTL GEGEN MUELL", "BLASENLABYRINTH"};
const char* const gameDescriptions[] = {"Antippen zum Starten", "Antippen zum Starten", "Antippen zum Starten", "Katze springt", "Alien-Welle abwehren", "Punkte sammeln", "Rohre drehen", "Fische antippen", "Muell ausweichen", "Blasenlabyrinth"};
}


void GameApplication::begin(bool initializeHardware) {
  if (initializeHardware) { board_.begin(); sound_.begin(); }
  bootStartMs_ = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  renderBoot(0);
}

void GameApplication::renderBoot(uint32_t elapsedMs) {
  board_.clear(BoardAdapter::black);
  board_.text("GerNetiX 386 Compatible BIOS", 10, 22, BoardAdapter::white, 1);
  board_.text("Copyright (C) 2026 GerNetiX", 10, 40, BoardAdapter::white, 1);
  if (elapsedMs >= 350) board_.text("CPU: ESP32-S3 240 MHz", 10, 76, BoardAdapter::white, 1);
  if (elapsedMs >= 650) board_.text("Memory Test: 320K OK", 10, 94, BoardAdapter::white, 1);
  if (elapsedMs >= 950) board_.text("Touch controller: OK", 10, 112, BoardAdapter::white, 1);
  if (elapsedMs >= 1250) board_.text("Display adapter: ILI9341V", 10, 130, BoardAdapter::white, 1);
  if (elapsedMs >= 1550) board_.text("Booting GerNetiX DOS...", 10, 166, BoardAdapter::yellow, 1);
  if (elapsedMs >= 1850) board_.text("C:\\> GAMES.EXE", 10, 202, BoardAdapter::green, 1);
  board_.present();
}

void GameApplication::renderMenu() {
  board_.clear(BoardAdapter::brandNavy);
  Aquarium::bubble(board_,8,58,4);
  Aquarium::bubble(board_,9,135,3);
  Aquarium::plant(board_,8,216,40);
  board_.titleBar(BoardAdapter::brandBlue);
  board_.text(gamesMenu_ ? "Spiele" : "Dein Wecker",12,10,BoardAdapter::white,2);
  if(gamesMenu_)NavigationControls::drawBack(board_);
  const char* root[]={"UHR","SPIELE","EINSTELLUNGEN"};
  const char* descriptions[]={"Zeit und Weckzeiten","Zehn Spiele entdecken","Ton, Licht und mehr"};
  for(int row=0;row<3;++row) {
    const int item=menuPage_*3+row;if(item>=menuItemCount())continue;
    const int y=44+row*60;board_.menuCard(y,BoardAdapter::brandBlue,false);
    board_.text(gamesMenu_ ? gameNames[item] : root[item],42,y+6,BoardAdapter::white,2);
    board_.text(gamesMenu_ ? gameDescriptions[item] : descriptions[item],42,y+30,BoardAdapter::brandAccent,1);
  }
  if(gamesMenu_) {
    char label[24];std::snprintf(label,sizeof(label),"Seite %u / %u",unsigned(menuPage_+1),unsigned(menuPageCount()));
    board_.text(label,18,228,BoardAdapter::white,1);
    board_.text("Wischen: weitere Spiele",164,228,BoardAdapter::brandAccent,1);
  }
  board_.present();
}

void GameApplication::renderDifficulty(){
 board_.clear(BoardAdapter::background);board_.titleBar(BoardAdapter::surface);NavigationControls::drawBack(board_);
 board_.text(choosingPac_ ? "PAC MAZE" : "NIBBLES",12,10,BoardAdapter::foreground,2);
 const char* labels[]={"LEICHT","MITTEL","SCHWER"};
 const char* pac[]={"2 Geister, langsamer","3 Geister, normal","4 Geister, schneller"};
 const char* snake[]={"Mehr Zeit zum Lenken","Bisheriges Tempo","Schnellere Schlange"};
 for(int i=0;i<3;++i){int y=44+i*60;board_.menuCard(y,BoardAdapter::surface,false);board_.text(labels[i],42,y+6,BoardAdapter::foreground,2);board_.text(choosingPac_ ? pac[i] : snake[i],42,y+30,BoardAdapter::accent,1);}
 board_.present();
}

void GameApplication::tick() {
  sound_.tick();
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  tick(now, board_.readTouch());
}

void GameApplication::tick(uint32_t now, const TouchPoint& touch) {
  if (screen_ == Screen::boot) {
    const uint32_t elapsed = now - bootStartMs_;
    if (elapsed >= 2300) { screen_ = Screen::menu; renderMenu(); }
    else renderBoot(elapsed);
    return;
  }
  if (ignoreUntilRelease_) {
    if (!touch.pressed) { ignoreUntilRelease_ = false; wasPressed_ = false; }
    return;
  }
  if(screen_==Screen::difficulty){
    const bool contact=touch.pressed&&!wasPressed_;wasPressed_=touch.pressed;
    if(contact){
      if(NavigationControls::backContains(touch)){screen_=Screen::menu;ignoreUntilRelease_=true;renderMenu();return;}
      for(unsigned i=0;i<3;++i)if(touch.x>=18&&touch.x<316&&touch.y>=44+int(i)*60&&touch.y<96+int(i)*60){
        if(choosingPac_){pacMaze_.setDifficulty(i);pacMaze_.reset(sound_);screen_=Screen::pacMaze;}
        else {constexpr unsigned intervals[]={190,130,90};nibblesIntervalMs_=intervals[i];nibbles_.reset(sound_);screen_=Screen::nibbles;}
        lastFrameMs_=now;ignoreUntilRelease_=true;renderActiveGame();return;
      }
    }
    return;
  }
  const bool risingTouch = touch.pressed && !wasPressed_;
  const bool fallingTouch = !touch.pressed && wasPressed_;
  if (risingTouch) { touchStartX_ = touch.x; touchStartY_ = touch.y; }
  if (touch.pressed) lastTouchY_ = touch.y;
  wasPressed_ = touch.pressed;
  // Summaries only for game contacts, never menus, WLAN or password entry.
  // These are UI delivery timings; captured points can arrive in a batch.
  if (screen_ != Screen::menu) {
    if (risingTouch) {
      contactStartMs_ = contactLastMs_ = now; contactMaxGapMs_ = 0;
      contactSamples_ = contactDirections_ = 0;
      contactMinX_ = contactMaxX_ = touch.x; contactMinY_ = contactMaxY_ = touch.y;
    }
    if (touch.pressed) {
      ++contactSamples_;
      const uint32_t gap = now - contactLastMs_; contactLastMs_ = now;
      if (gap > contactMaxGapMs_) contactMaxGapMs_ = gap;
      if (touch.x < contactMinX_) contactMinX_ = touch.x;
      if (touch.x > contactMaxX_) contactMaxX_ = touch.x;
      if (touch.y < contactMinY_) contactMinY_ = touch.y;
      if (touch.y > contactMaxY_) contactMaxY_ = touch.y;
    } else if (fallingTouch) {
      ESP_LOGI("game-touch", "screen=%u samples=%u span=%u,%u duration=%ums maxgap=%ums directions=%u",
               unsigned(screen_), unsigned(contactSamples_), unsigned(contactMaxX_-contactMinX_),
               unsigned(contactMaxY_-contactMinY_), unsigned(now-contactStartMs_),
               unsigned(contactMaxGapMs_), unsigned(contactDirections_));
    }
  }
  if (screen_ == Screen::menu && fallingTouch) {
    if(gamesMenu_ && NavigationControls::backContains({true,touchStartX_,touchStartY_})) {
      gamesMenu_=false;menuPage_=0;renderMenu();return;
    }
    const int16_t swipeY = lastTouchY_ - touchStartY_;
    if (swipeY <= -35 && menuPage_ + 1 < menuPageCount()) { ++menuPage_; renderMenu(); return; }
    if (swipeY >= 35 && menuPage_ > 0) { --menuPage_; renderMenu(); return; }
    if (swipeY > -35 && swipeY < 35) {
      for (int row = 0; row < 3; ++row) {
        const int y = 44 + row * 60;
        if (touchStartY_ < y || touchStartY_ >= y + 52) continue;
        if (touchStartX_ < 18 || touchStartX_ >= 316) break;
        const int item=menuPage_*3+row;if(item>=menuItemCount())break;
        if(!gamesMenu_) {
          if(item==0)clockRequested_=true;
          else if(item==1){gamesMenu_=true;menuPage_=0;renderMenu();}
          else settingsRequested_=true;
          return;
        }
        ESP_LOGI("axolotl-games","Starting game index=%d",item);
        switch(item) {
          case 0: choosingPac_=false;screen_=Screen::difficulty;renderDifficulty();return;
          case 1: screen_ = Screen::frogger; frogger_.reset(sound_); break;
          case 2: screen_ = Screen::arkanoid; arkanoid_.reset(sound_); break;
          case 3: screen_ = Screen::catJump; catJump_.reset(sound_); break;
          case 4: screen_ = Screen::spaceInvaders; spaceInvaders_.reset(sound_); break;
          case 5: choosingPac_=true;screen_=Screen::difficulty;renderDifficulty();return;
          case 6: screen_ = Screen::pipePuzzle; pipePuzzle_.reset(sound_); break;
          case 7: screen_=Screen::aquariumCatch; aquariumCatch_.reset(sound_); lastFrameMs_=now; renderActiveGame(); return;
          case 8: screen_=Screen::axolotlDodger; axolotlDodger_.reset(sound_); lastFrameMs_=now; renderActiveGame(); return;
          case 9: screen_=Screen::axolotlCave; axolotlCave_.reset(sound_); lastFrameMs_=now; renderActiveGame(); return;
        }
        break;
      }
    }
  } else if (screen_ != Screen::menu) {
    if (risingTouch) {
      gameTouchActive_ = touch.y >= 36;
      swipe_.begin(touch);
      if (NavigationControls::backContains(touch)) {
        screen_ = Screen::menu; gameTouchActive_ = false; ignoreUntilRelease_ = true;
        renderMenu(); return;
      }
      if (gameTouchActive_) {
        // A fresh contact may restart a finished game; drag updates never do.
        if (screen_ == Screen::nibbles) nibbles_.touch(touch);
        else if (screen_ == Screen::frogger) frogger_.touch(touch);
        else if (screen_ == Screen::pacMaze) pacMaze_.touch(touch);
        else if (screen_ == Screen::arkanoid) arkanoid_.touch(touch);
        else if (screen_ == Screen::spaceInvaders) spaceInvaders_.touch(touch);
        else if (screen_ == Screen::catJump) catJump_.touch(touch);
        else if (screen_ == Screen::pipePuzzle) pipePuzzle_.touch(touch);
        else if (screen_ == Screen::aquariumCatch) aquariumCatch_.touch(touch);
        else if (screen_ == Screen::axolotlDodger) axolotlDodger_.touch(touch);
        else if (screen_ == Screen::axolotlCave) axolotlCave_.touch(touch);
      }
    }
    if (touch.pressed && gameTouchActive_ && touch.y >= 36) {
      if (screen_ == Screen::arkanoid) arkanoid_.dragTo(touch.x);
      else if (screen_ == Screen::spaceInvaders) spaceInvaders_.dragTo(touch.x);
      else if (screen_ == Screen::axolotlDodger) axolotlDodger_.steer(touch.x);
      else if (screen_ == Screen::nibbles || screen_ == Screen::pacMaze) {
        const bool nibbles = screen_ == Screen::nibbles;
        const int direction = swipe_.update(touch, nibbles ? 3 : 20, nibbles ? 2 : 4);
        if (direction >= 0) {
          ++contactDirections_;
          if (screen_ == Screen::nibbles) nibbles_.steer(direction);
          else if (screen_ == Screen::pacMaze) pacMaze_.steer(direction);
        }
      }
    } else if (!touch.pressed) gameTouchActive_ = false;
  }
  // Die ursprüngliche Spieltaktung bleibt für die Sammlung erhalten.
  const bool aquariumGame=screen_==Screen::aquariumCatch || screen_==Screen::axolotlDodger || screen_==Screen::axolotlCave;
  const uint32_t frameIntervalMs = screen_==Screen::nibbles ? nibblesIntervalMs_ : screen_ == Screen::catJump ? 40 : aquariumGame ? 50 :
                                   ((screen_ == Screen::arkanoid || screen_ == Screen::spaceInvaders || screen_ == Screen::frogger || screen_ == Screen::pacMaze) ? 70 : 130);
  if (now - lastFrameMs_ < frameIntervalMs) return;
  lastFrameMs_ = now;
  if (screen_ == Screen::nibbles) nibbles_.tick();
  if (screen_ == Screen::frogger) frogger_.tick();
  if (screen_ == Screen::arkanoid) arkanoid_.tick();
  if (screen_ == Screen::catJump) catJump_.tick();
  if (screen_ == Screen::spaceInvaders) spaceInvaders_.tick();
  if (screen_ == Screen::pacMaze) pacMaze_.tick();
  if (screen_ == Screen::pipePuzzle) pipePuzzle_.tick();
  if (screen_ == Screen::aquariumCatch) aquariumCatch_.tick();
  if (screen_ == Screen::axolotlDodger) axolotlDodger_.tick();
  if (screen_ == Screen::axolotlCave) axolotlCave_.tick(touch.pressed && gameTouchActive_);
  renderActiveGame();
}

void GameApplication::showMenu(uint32_t now) {
  gamesMenu_=false;menuPage_=0;
  screen_ = Screen::menu;
  wasPressed_ = false;
  gameTouchActive_ = false;
  ignoreUntilRelease_ = true;
  lastFrameMs_ = now;
  renderMenu();
}

void GameApplication::resume(uint32_t now) {
  wasPressed_ = false;
  gameTouchActive_ = false; ignoreUntilRelease_ = false;
  lastFrameMs_ = now;
  if (screen_ == Screen::menu) renderMenu();
  else if (screen_ == Screen::boot) renderBoot(now - bootStartMs_);
  else renderActiveGame();
}

void GameApplication::renderActiveGame() {
  if(screen_==Screen::difficulty){renderDifficulty();return;}
  if (screen_ == Screen::nibbles) nibbles_.render(board_);
  if (screen_ == Screen::frogger) frogger_.render(board_);
  if (screen_ == Screen::arkanoid) arkanoid_.render(board_);
  if (screen_ == Screen::catJump) catJump_.render(board_);
  if (screen_ == Screen::spaceInvaders) spaceInvaders_.render(board_);
  if (screen_ == Screen::pacMaze) pacMaze_.render(board_);
  if (screen_ == Screen::pipePuzzle) pipePuzzle_.render(board_);
  if (screen_ == Screen::aquariumCatch) aquariumCatch_.render(board_);
  if (screen_ == Screen::axolotlDodger) axolotlDodger_.render(board_);
  if (screen_ == Screen::axolotlCave) axolotlCave_.render(board_);
}
