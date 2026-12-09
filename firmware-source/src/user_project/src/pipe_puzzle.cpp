#include "pipe_puzzle.h"
#include "sound_driver.h"
#include "navigation_controls.h"
#include <cstdio>
namespace {constexpr int x0=24,gridY=44;
bool hit(const TouchPoint&p,int x,int y,int w,int h){return p.pressed&&p.x>=x&&p.x<x+w&&p.y>=y&&p.y<y+h;}}
void PipePuzzle::load(unsigned level){level_=level%10;board_=PipeLevels::initial(level_);moves_=0;solved_=false;}
void PipePuzzle::reset(SoundDriver& sound){sound_=&sound;completed_=0;load(0);sound_->play(SoundEffect::gameStart);}
bool PipePuzzle::solvedPath() const {
 const unsigned size=board_.size,target=(size-1)*size;
 if(!(board_.tiles[0]&8)||!(board_.tiles[target]&8))return false;
 bool seen[36]{};unsigned queue[36]{},head=0,tail=1;seen[0]=true;
 const int dr[]={-1,0,1,0},dc[]={0,1,0,-1};
 while(head<tail){unsigned i=queue[head++];for(unsigned d=0;d<4;++d){
  int r=int(i/size)+dr[d],c=int(i%size)+dc[d];
  if(r<0||c<0||r>=int(size)||c>=int(size))continue;
  unsigned j=r*size+c;
  if(!seen[j]&&(board_.tiles[i]&(1<<d))&&(board_.tiles[j]&(1<<((d+2)%4)))){seen[j]=true;queue[tail++]=j;}
 }}return seen[target];
}
void PipePuzzle::touch(const TouchPoint& p){
 if(!p.pressed)return;
 if(hit(p,232,154,38,36)){load((level_+9)%10);return;}
 if(hit(p,278,154,38,36)){load(level_+1);return;}
 if(hit(p,232,198,84,32)){load(level_);return;}
 if(solved_){if(hit(p,24,108,192,72))load(level_+1);return;}
 const int cell=192/board_.size;
 if(!hit(p,x0,gridY,cell*board_.size,cell*board_.size))return;
 unsigned i=((p.y-gridY)/cell)*board_.size+(p.x-x0)/cell;
 if(!board_.tiles[i])return;
 board_.tiles[i]=PipeLevels::rotate(board_.tiles[i]);++moves_;
 if(sound_)sound_->play(SoundEffect::move);
 if(solvedPath()){solved_=true;completed_|=1<<level_;if(sound_)sound_->play(SoundEffect::gameStart);}
}
void PipePuzzle::render(BoardAdapter& b) const {
 b.clear(BoardAdapter::background);b.titleBar(BoardAdapter::surface);NavigationControls::drawBack(b);
 b.text("PIPE PUZZLE",8,10,BoardAdapter::foreground,1);b.text("Verbinde S mit Z",104,10,BoardAdapter::accent,1);
 const int cell=192/board_.size;
 for(unsigned r=0;r<board_.size;++r)for(unsigned c=0;c<board_.size;++c){
  const int x=x0+c*cell,y=gridY+r*cell,cx=x+cell/2,cy=y+cell/2;const uint8_t tile=board_.tiles[r*board_.size+c];
  b.roundedRectangle(x+1,y+1,cell-2,cell-2,4,BoardAdapter::surface);
  if(!tile){b.circle(cx,cy,2,BoardAdapter::accent);continue;}
  const uint16_t color=solved_ ? BoardAdapter::green : BoardAdapter::foreground;
  if(tile&1)b.rectangle(cx-3,y+2,6,cell/2,color);
  if(tile&2)b.rectangle(cx,cy-3,cell/2-2,6,color);
  if(tile&4)b.rectangle(cx-3,cy,6,cell/2-2,color);
  if(tile&8)b.rectangle(x+2,cy-3,cell/2,6,color);
  b.circle(cx,cy,4,color);
 }
 const int startY=gridY+cell/2,targetY=gridY+(board_.size-1)*cell+cell/2;
 b.text("S",5,startY-13,BoardAdapter::green,1);b.rectangle(2,startY-2,22,4,BoardAdapter::green);
 b.text("Z",5,targetY-13,BoardAdapter::accent,1);b.rectangle(2,targetY-2,22,4,BoardAdapter::accent);
 b.text("LEVEL",232,55,BoardAdapter::accent,1);char label[24];std::snprintf(label,sizeof(label),"%u/10",level_+1);b.text(label,232,72,BoardAdapter::foreground,2);
 b.text(level_<3 ? "LEICHT" : level_<7 ? "MITTEL" : "SCHWER",232,99,BoardAdapter::accent,1);
 std::snprintf(label,sizeof(label),"Zuege: %u",moves_);b.text(label,232,118,BoardAdapter::foreground,1);b.text("Tippen dreht",232,135,BoardAdapter::accent,1);
 b.roundedRectangle(232,154,38,36,6,BoardAdapter::surface);b.text("<",245,165,BoardAdapter::foreground,2);
 b.roundedRectangle(278,154,38,36,6,BoardAdapter::surface);b.text(">",291,165,BoardAdapter::foreground,2);
 b.roundedRectangle(232,198,84,32,6,BoardAdapter::surface);b.text("NEU",265,210,BoardAdapter::foreground,1);
 if(solved_){b.roundedRectangle(24,108,192,72,7,BoardAdapter::surface);b.text(completed_==1023 ? "ALLE 10 GELOEST" : "GESCHAFFT!",38,122,BoardAdapter::foreground,2);b.text("Tippen: naechstes Level",31,157,BoardAdapter::accent,1);}
 b.present();
}
