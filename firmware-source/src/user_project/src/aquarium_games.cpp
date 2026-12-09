#include "aquarium_games.h"
#include "aquarium_view.h"
#include "navigation_controls.h"
#include "sound_driver.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
constexpr unsigned roundFrames=600;
constexpr int caveX=64, caveTop=61, caveBottom=215, gateWidth=28;
constexpr int dodgeY=194;
constexpr uint16_t underwaterBlue=0xb61f, underwaterInk=0x192d, foamWhite=0xffff;
enum class WaterStyle { themed, underwater };

unsigned dodgeLevel(unsigned passed) {
  return 1+std::min(4u,passed/8);
}
constexpr int gapCenters[]={138,106,143,169,126,110,154,173};

void water(BoardAdapter& board, unsigned frame, WaterStyle style=WaterStyle::themed) {
  const uint16_t background=style==WaterStyle::underwater ? underwaterBlue : BoardAdapter::background;
  board.clear(background);
  if(style==WaterStyle::themed) Aquarium::floor(board);
  for(int i=0;i<6;++i) {
    const int y=226-int((frame*(1+i%2)+i*29)%160);
    const int x=22+i*53+int((frame/4+i*3)%7)-3, radius=3+i%3;
    if(style!=WaterStyle::themed) {
      board.circle(x,y,radius,foamWhite);
      board.circle(x,y,radius-1,background);
      board.circle(x-1,y-1,1,foamWhite);
    } else Aquarium::bubble(board,x,y,radius-1);
  }
}

void hud(BoardAdapter& board, const char* title, const char* status, const char* hint, WaterStyle style=WaterStyle::themed) {
  board.titleBar(BoardAdapter::surface);
  NavigationControls::drawBack(board);
  board.text(title,8,11,BoardAdapter::foreground,1);
  const uint16_t textColor=style==WaterStyle::underwater ? underwaterInk : BoardAdapter::foreground;
  const uint16_t footer=style==WaterStyle::underwater ? underwaterBlue : BoardAdapter::background;
  board.text(status,12,44,textColor,1);
  board.rectangle(0,221,320,13,footer);
  board.text(hint,12,223,style==WaterStyle::themed ? BoardAdapter::accent : textColor,1);
}

void roundOver(BoardAdapter& board, const char* title, const char* result) {
  board.roundedRectangle(42,86,236,82,9,BoardAdapter::surface);
  board.text(title,57,99,BoardAdapter::foreground,2);
  board.text(result,57,123,BoardAdapter::foreground,1);
  board.text("Tippen: neue Runde",57,144,BoardAdapter::accent,1);
}

void drawFish(BoardAdapter& board, int x, int y, int direction, uint16_t color, unsigned frame) {
  const int wag=frame%8<4 ? 1 : -1;
  for(int dy=-9;dy<=9;++dy)
    board.line(x-direction*10,y,x-direction*23,y+dy+wag,color);
  board.roundedRectangle(x-15,y-10,30,20,8,color);
  board.circle(x+direction*8,y-3,3,0xffff);
  board.circle(x+direction*9,y-3,1,0x18a3);
  board.line(x,y+1,x-direction*5,y+6,0x3967);
}

void drawPuffer(BoardAdapter& board,int x,int y,int direction) {
  constexpr uint16_t spike=0x792c, body=0xfaa8, belly=0xff38;
  for(int dx : {-10,0,10}) {
    board.line(x+dx,y-8,x+dx+dx/4,y-15,spike);
    board.line(x+dx,y+8,x+dx+dx/4,y+15,spike);
  }
  board.line(x-11,y,x-18,y,spike);
  board.line(x+11,y,x+18,y,spike);
  board.circle(x,y,13,spike);
  board.circle(x,y,11,body);
  board.roundedRectangle(x-7,y+2,14,7,3,belly);
  board.circle(x+direction*5,y-3,2,0x18a3);
}

void drawSwimmingAxolotl(BoardAdapter& board, int x, int y, unsigned frame) {
  constexpr uint16_t skin=0xfcd5, belly=0xfef9, gills=0xe396, ink=0x392c;
  const int sway=(frame/4)%2 ? 3 : -3;
  for(int offset=-5;offset<=5;++offset)
    board.line(x-13,y+4+offset,x-27,y+1+sway+offset/3,skin);
  for(int foot : {-14,-4,5,13}) {
    const int stride=foot<0 ? sway : -sway;
    board.line(x+foot,y+6,x+foot+stride,y+14,gills);
    board.roundedRectangle(x+foot+stride-2,y+12,6,4,2,skin);
  }
  board.roundedRectangle(x-20,y-5,35,18,9,skin);
  board.roundedRectangle(x-15,y+4,27,7,3,belly);
  for(int branch : {-9,-4,2}) {
    board.line(x+8,y-2,x+2,y+branch-6,gills);
    board.circle(x+2,y+branch-6,2,gills);
  }
  board.roundedRectangle(x+7,y-10,19,21,8,skin);
  board.circle(x+19,y-3,2,ink);
  board.circle(x+20,y+2,2,gills);
  board.line(x+19,y+6,x+24,y+5,ink);
}

void drawTrash(BoardAdapter& board, int x, int y, unsigned kind) {
  if(kind==0) {
    board.roundedRectangle(x-7,y-6,14,20,4,0x75b1);
    board.rectangle(x-3,y-12,6,7,0x75b1);
    board.rectangle(x-4,y-13,8,3,0x2965);
    board.rectangle(x-7,y+1,14,5,0xffda);
  } else if(kind==1) {
    board.roundedRectangle(x-9,y-10,18,20,3,0xd3cc);
    board.rectangle(x-9,y-9,18,3,0xbdf7);
    board.rectangle(x-9,y+7,18,3,0xbdf7);
    board.rectangle(x-9,y-2,18,6,0xffdc);
  } else {
    board.roundedRectangle(x-10,y-6,20,16,3,0xc5be);
    board.line(x-8,y-6,x-6,y-12,0x6352);
    board.line(x+8,y-6,x+6,y-12,0x6352);
    board.line(x-6,y-12,x+6,y-12,0x6352);
  }
}
}

void AquariumCatch::reset(SoundDriver& sound) {
  sound_=&sound;
  frame_=score_=spawn_=feedbackUntil_=0;
  chances_=5;
  fish_[0]={72,90,1,FishKind::normal};
  fish_[1]={246,138,-1,FishKind::normal};
  fish_[2]={130,185,1,FishKind::puffer};
}

void AquariumCatch::respawn(unsigned index) {
  auto& fish=fish_[index];
  fish.direction=(spawn_+index)%2 ? -1 : 1;
  fish.x=fish.direction>0 ? -24 : 344;
  fish.y=78+int((++spawn_*43+index*31)%119);
  fish.kind=index==2 ? FishKind::puffer :
            spawn_%4==0 ? FishKind::gold : FishKind::normal;
}

void AquariumCatch::touch(const TouchPoint& point) {
  if(frame_>=roundFrames || chances_==0) { reset(*sound_); return; }
  int nearest=-1, nearestDistance=10000;
  for(unsigned i=0;i<3;++i) {
    const auto& fish=fish_[i];
    const int dx=point.x-fish.x, dy=point.y-fish.y;
    if(std::abs(dx)>21 || std::abs(dy)>14) continue;
    const int distance=dx*dx+dy*dy;
    if(distance<nearestDistance) { nearest=int(i); nearestDistance=distance; }
  }

  if(nearest<0 || fish_[nearest].kind==FishKind::puffer) {
    --chances_;
    feedback_=nearest<0 ? "Daneben! -1 Versuch" : "Kugelfisch! -1 Versuch";
    sound_->play(chances_ ? SoundEffect::lifeLost : SoundEffect::gameOver);
  } else {
    const bool gold=fish_[nearest].kind==FishKind::gold;
    score_+=gold ? 3 : 1;
    best_=std::max(best_,score_);
    feedback_=gold ? "Goldfisch! +3 Punkte" : "+1 Punkt";
    sound_->play(SoundEffect::collect);
  }
  feedbackUntil_=frame_+14;
  if(nearest>=0) respawn(unsigned(nearest));
}

void AquariumCatch::tick() {
  if(frame_>=roundFrames || chances_==0) return;
  ++frame_;
  for(unsigned i=0;i<3;++i) {
    auto& fish=fish_[i];
    fish.x+=fish.direction*(3+int(i)+int(frame_/150)+(fish.kind==FishKind::gold));
    if((fish.direction>0 && fish.x>344) || (fish.direction<0 && fish.x<-24)) respawn(i);
  }
}

void AquariumCatch::render(BoardAdapter& board) const {
  water(board,frame_);
  constexpr uint16_t colors[]={0x2e1b,0xecb3};
  for(unsigned i=0;i<3;++i) {
    const auto& fish=fish_[i];
    if(fish.kind==FishKind::puffer) {
      drawPuffer(board,fish.x,fish.y,fish.direction);
    } else {
      const bool gold=fish.kind==FishKind::gold;
      drawFish(board,fish.x,fish.y,fish.direction,gold ? 0xfe05 : colors[i%2],frame_);
      if(gold) board.text("+3",fish.x-6,fish.y+12,BoardAdapter::foreground,1);
    }
  }
  char status[56];
  std::snprintf(status,sizeof(status),"Punkte: %u   Zeit: %u s   Versuche: %u",
                score_,(roundFrames-frame_+19)/20,chances_);
  hud(board,"AQUARIUM-FANGER",status,
      frame_<feedbackUntil_ ? feedback_ : "Fische antippen, Kugelfisch auslassen");
  if(frame_>=roundFrames || chances_==0) {
    std::snprintf(status,sizeof(status),"Punkte: %u   Bester Lauf: %u",score_,best_);
    roundOver(board,chances_ ? "Zeit vorbei" : "Keine Versuche",status);
  }
  board.present();
}

void AxolotlDodger::reset(SoundDriver& sound) {
  sound_=&sound;
  for(auto& item:trash_) item={};
  frame_=passed_=spawn_=0;
  nextDrop_=10;
  x_=target_=160;
  running_=true;
}

void AxolotlDodger::touch(const TouchPoint& point) {
  if(!running_) reset(*sound_);
  steer(point.x);
}

void AxolotlDodger::steer(int x) { target_=std::clamp(x,28,293); }

void AxolotlDodger::tick() {
  if(!running_) return;
  ++frame_;
  x_+=std::clamp(target_-x_,-12,12);
  if(frame_>=nextDrop_) {
    for(auto& item:trash_) {
      if(item.active) continue;
      // Occasionally aim at the player's current lane, with time to move.
      const int dropX=spawn_%3==0 ? x_ : 18+int((spawn_*97)%284);
      item={dropX,70,spawn_%3,true};
      ++spawn_;
      break;
    }
    nextDrop_=frame_+26;
  }
  const int fallSpeed=2+int(dodgeLevel(passed_));
  for(auto& item:trash_) {
    if(!item.active) continue;
    item.y+=fallSpeed;
    if(std::abs(item.x-x_)<24 && std::abs(item.y-dodgeY)<19) {
      running_=false;
      return;
    }
    if(item.y>233) { item.active=false; ++passed_; }
  }
}

void AxolotlDodger::render(BoardAdapter& board) const {
  water(board,frame_,WaterStyle::underwater);
  for(const auto& item:trash_) if(item.active) drawTrash(board,item.x,item.y,item.kind);
  drawSwimmingAxolotl(board,x_,dodgeY,frame_);
  char status[48];
  std::snprintf(status,sizeof(status),"Tempo: Level %u/5   Ausgewichen: %u",dodgeLevel(passed_),passed_);
  hud(board,"AXOLOTL GEGEN MUELL",status,"Ziehe nach links oder rechts",WaterStyle::underwater);
  if(!running_) roundOver(board,"Getroffen!",status);
  board.present();
}

void AxolotlCave::reset(SoundDriver& sound) {
  sound_=&sound;
  frame_=passed_=0;
  nextGap_=2;
  y_=138;
  velocity_=0;
  gates_[0]={205,gapCenters[0]};
  gates_[1]={365,gapCenters[1]};
  running_=true;
}

void AxolotlCave::touch(const TouchPoint&) {
  if(!running_) reset(*sound_);
}

void AxolotlCave::tick(bool rising) {
  if(!running_) return;
  ++frame_;
  velocity_=std::clamp(velocity_+(rising ? -0.65f : 0.48f),-4.4f,4.0f);
  y_=std::clamp(y_+velocity_,float(caveTop+11),float(caveBottom-11));
  const int speed=std::min(6,3+int(passed_/5));
  const int halfGap=std::max(33,46-int(passed_/2));
  for(auto& gate:gates_) {
    const int oldRight=gate.x+gateWidth;
    gate.x-=speed;
    if(gate.x<caveX+16 && gate.x+gateWidth>caveX-16 &&
       (y_-10<gate.center-halfGap || y_+10>gate.center+halfGap)) {
      running_=false;
      return;
    }
    if(oldRight>=caveX-16 && gate.x+gateWidth<caveX-16) ++passed_;
    if(gate.x+gateWidth<=0) {
      gate.x+=320;
      gate.center=gapCenters[nextGap_++%8];
    }
  }
}

void AxolotlCave::render(BoardAdapter& board) const {
  water(board,frame_,WaterStyle::underwater);
  const int halfGap=std::max(33,46-int(passed_/2));
  for(const auto& gate:gates_) {
    if(gate.x>=320 || gate.x+gateWidth<=0) continue;
    const int left=std::max(0,gate.x), right=std::min(320,gate.x+gateWidth);
    const int upperEnd=gate.center-halfGap, lowerStart=gate.center+halfGap;
    if(upperEnd>caveTop) board.rectangle(left,caveTop,right-left,upperEnd-caveTop,BoardAdapter::seaweed);
    if(lowerStart<caveBottom) board.rectangle(left,lowerStart,right-left,caveBottom-lowerStart,BoardAdapter::seaweed);
  }
  board.rectangle(0,caveTop-3,320,3,BoardAdapter::seaweed);
  board.rectangle(0,caveBottom,320,4,BoardAdapter::seaweed);
  Aquarium::axolotl(board,caveX,int(y_));
  char status[40];
  std::snprintf(status,sizeof(status),"Durchgaenge: %u",passed_);
  hud(board,"BLASENLABYRINTH",status,"Halten: steigen   Loslassen: sinken",WaterStyle::underwater);
  if(!running_) roundOver(board,"Wand beruehrt",status);
  board.present();
}
