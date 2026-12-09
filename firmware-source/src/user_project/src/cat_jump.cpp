#include "navigation_controls.h"
#include "cat_jump.h"

#include "sound_driver.h"

#include <cmath>
#include <cstdio>

namespace {
constexpr float pi = 3.1415926f;
// Mit der wachsenden Hundegeschwindigkeit muss auch der Sprung zügig sein:
// bei 40 ms pro Frame rund 0,9 Sekunden in der Luft.
constexpr uint8_t winAt = 15;

float dogSpeed(uint8_t clearedDogs) { return 3.8f + (clearedDogs>=14 ? 50 : clearedDogs*50/14)*0.12f; }

void drawCat(BoardAdapter& b,int x,int y,unsigned frame){
 constexpr uint16_t fur=0xFCA6,shade=0xA2E3,cream=0xFF79,ink=0x18A3;
 b.line(x+3,y+13,x,y+7,fur);b.line(x,y+7,x+2,y+3,fur);
 b.roundedRectangle(x+3,y+8,21,12,5,fur);b.roundedRectangle(x+7,y+13,13,5,3,cream);
 b.circle(x+23,y+8,7,fur);
 for(int i=0;i<6;++i){b.line(x+17+i/2,y+1+i,x+20+i/2,y+1+i,fur);b.line(x+25,y+i,x+28-i/2,y+i,fur);}
 b.line(x+20,y+3,x+20,y+5,BoardAdapter::pink);b.line(x+26,y+2,x+26,y+4,BoardAdapter::pink);
 b.circle(x+25,y+7,1,ink);b.circle(x+29,y+11,1,ink);
 b.line(x+26,y+12,x+30,y+13,shade);b.line(x+26,y+13,x+29,y+15,shade);
 for(int i=0;i<3;++i)b.line(x+7+i*4,y+8,x+8+i*4,y+11,shade);
 const int stride=(frame/3)%2;b.rectangle(x+7+stride,y+18,4,4,fur);b.rectangle(x+19-stride,y+18,4,4,fur);
}
void drawDog(BoardAdapter& b,int x,int y,unsigned frame){
 constexpr uint16_t fur=0xA3A5,ear=0x51A2,cream=0xEED8,ink=0x18A3;
 // The dog moves left; head, muzzle and eye face the cat on the left.
 b.roundedRectangle(x+11,y+8,18,11,4,fur);b.circle(x+7,y+8,7,fur);
 b.roundedRectangle(x,y+9,10,5,2,cream);b.circle(x+1,y+10,2,ink);b.circle(x+5,y+6,1,ink);
 b.roundedRectangle(x+10,y+2,4,10,2,ear);b.rectangle(x+10,y+13,4,2,BoardAdapter::red);
 b.line(x+28,y+10,x+31,y+4,fur);b.line(x+29,y+10,x+31,y+5,fur);
 const int stride=(frame/3)%2;b.rectangle(x+13+stride,y+17,4,5,fur);b.rectangle(x+25-stride,y+17,4,5,fur);
}
}  // namespace

void CatJump::reset(SoundDriver& sound) {
  sound_ = &sound;
  catY_ = groundY - catHeight;
  dogX_ = BoardAdapter::width + 8.0f;
  score_ = 0;lives_=3;animationFrame_=0;
  clearedDogs_ = 0;
  jumpFrame_ = 0;
  jumpDurationFrames_ = jumpDurationForCurrentDog();
  scoreFrames_ = 0;
  jumping_ = false;
  running_ = true;
  won_ = false;
  sound_->play(SoundEffect::gameStart);
}

uint8_t CatJump::jumpDurationForCurrentDog() const {
  const float crossingDistance = catWidth + dogWidth + 32.0f;
  const float frames = crossingDistance / dogSpeed(clearedDogs_) + 6.0f;
  if (frames < 16.0f) return 16;
  if (frames > 32.0f) return 32;
  return static_cast<uint8_t>(frames);
}

void CatJump::touch(const TouchPoint&) {
  if (!running_ || won_) {
    if (sound_) reset(*sound_);
    return;
  }
  if (!jumping_) {
    jumping_ = true;
    jumpFrame_ = 0;
    jumpDurationFrames_ = jumpDurationForCurrentDog();
    if (sound_) sound_->play(SoundEffect::move);
  }
}

void CatJump::tick() {
  if (!running_ || won_) return;
  ++animationFrame_;

  if (jumping_) {
    const float progress = static_cast<float>(jumpFrame_) / jumpDurationFrames_;
    catY_ = (groundY - catHeight) - std::sin(progress * pi) * 102.0f;
    if (++jumpFrame_ > jumpDurationFrames_) {
      catY_ = groundY - catHeight;
      jumping_ = false;
    }
  }

  // Jeder übersprungene Hund beschleunigt die Runde deutlich. Der Unterschied
  // ist schon nach einem einzelnen Sprung sichtbar und steigt fortlaufend.
  const float speed = dogSpeed(clearedDogs_);
  dogX_ -= speed;
  if (dogX_ < -dogWidth) {
    ++clearedDogs_;
    score_ += 100;
    dogX_ = BoardAdapter::width + 8.0f;
    if (sound_) sound_->play(SoundEffect::collect);
    if (clearedDogs_ >= winAt) {
      won_ = true;
      return;
    }
  }
  if (++scoreFrames_ >= 8) {
    ++score_;
    scoreFrames_ = 0;
  }

  const int catLeft = catX + 3;
  const int catRight = catX + catWidth - 3;
  const int catTop = static_cast<int>(catY_) + 3;
  const int catBottom = static_cast<int>(catY_) + catHeight;
  const int dogLeft = static_cast<int>(dogX_);
  const int dogRight = dogLeft + dogWidth;
  const int dogTop = groundY - dogHeight + 2;
  const bool hitX = catLeft < dogRight && catRight > dogLeft;
  const bool hitY = catTop < groundY && catBottom > dogTop;
  if (hitX && hitY) {
    if(--lives_==0){running_=false;if(sound_)sound_->play(SoundEffect::gameOver);}
    else {dogX_=BoardAdapter::width+8.0f;catY_=groundY-catHeight;jumping_=false;jumpFrame_=0;if(sound_)sound_->play(SoundEffect::lifeLost);}
  }
}

void CatJump::render(BoardAdapter& board) const {
  board.clear(BoardAdapter::brandNavy);
  board.titleBar(BoardAdapter::brandBlue); NavigationControls::drawBack(board);
  board.text("CAT JUMP", 8, 10, BoardAdapter::white, 1);
  char status[32];
  std::snprintf(status, sizeof(status), "Punkte: %u", score_);
  board.text(status, 128, 10, BoardAdapter::brandAccent, 1);

  board.rectangle(0, groundY, BoardAdapter::width, BoardAdapter::height - groundY, BoardAdapter::brandBlue);
  for (int x = 0; x < BoardAdapter::width; x += 12) {
    board.rectangle(x, groundY + 8, 3, 4, BoardAdapter::brandAccent);
  }
  std::snprintf(status,sizeof(status),"Leben: %u/3   Tempo: %u/50",lives_,speedLevel());board.text(status,12,43,BoardAdapter::foreground,1);
  std::snprintf(status,sizeof(status),"Hunde: %u",clearedDogs_);board.text(status,12,60,BoardAdapter::accent,1);
  board.text("Tippen: springen",182,60,BoardAdapter::accent,1);
  drawCat(board, catX, static_cast<int>(catY_),animationFrame_);
  drawDog(board, static_cast<int>(dogX_), groundY - dogHeight,animationFrame_);

  if (!running_ || won_) {
    board.roundedRectangle(65, 92, 190, 78, 8, BoardAdapter::brandBlue);
    board.text(won_ ? "GESCHAFFT!" : "GAME OVER", 106, 110, BoardAdapter::white, 2);
    board.text("Antippen: Neustart", 109, 144, BoardAdapter::brandAccent, 1);
  }
  board.present();
}
