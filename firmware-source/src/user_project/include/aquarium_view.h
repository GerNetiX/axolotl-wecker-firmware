#pragma once
#include "board_adapter.h"
#include <initializer_list>

namespace Aquarium {
inline void bubble(BoardAdapter& b, int x, int y, int r) {
  // Outline only: preserve the card or fish underneath the bubble.
  for(int dy=-r;dy<=r;++dy) for(int dx=-r;dx<=r;++dx) {
    const int distance=dx*dx+dy*dy;
    if(distance<=r*r && distance>(r-1)*(r-1)) b.rectangle(x+dx,y+dy,1,1,BoardAdapter::bubble);
  }
}
inline void plant(BoardAdapter& b, int x, int bottom, int height) {
  b.line(x,bottom,x,bottom-height,BoardAdapter::seaweed);
  for (int dy=8; dy<height; dy+=9) {
    b.line(x,bottom-dy,x-5,bottom-dy-5,BoardAdapter::seaweed);
    b.line(x,bottom-dy-4,x+5,bottom-dy-9,BoardAdapter::seaweed);
  }
}
inline void axolotl(BoardAdapter& b, int x, int y) {
  // Tiny smiling axolotl, drawn at display resolution with external gills.
  for (int side : {-1,1}) {
    for (int dy : {-7,0,7}) {
      b.line(x+side*12,y,x+side*23,y+dy,BoardAdapter::pink);
      b.circle(x+side*23,y+dy,2,BoardAdapter::pink);
    }
  }
  b.roundedRectangle(x-16,y-11,32,23,10,BoardAdapter::surface);
  b.circle(x-7,y-2,2,BoardAdapter::foreground);
  b.circle(x+7,y-2,2,BoardAdapter::foreground);
  b.circle(x-11,y+4,2,BoardAdapter::pink);
  b.circle(x+11,y+4,2,BoardAdapter::pink);
  b.line(x-3,y+5,x,y+7,BoardAdapter::accent);
  b.line(x,y+7,x+3,y+5,BoardAdapter::accent);
}
inline void floor(BoardAdapter& b) {
  b.rectangle(0,234,320,6,BoardAdapter::sand);
  plant(b,7,237,29); plant(b,313,237,36);
}
inline uint16_t softColor(uint16_t color) {
  const uint16_t base=BoardAdapter::background;
  return ((((color>>11)+(base>>11))/2)<<11) |
         (((((color>>5)&63)+((base>>5)&63))/2)<<5) |
         (((color&31)+(base&31))/2);
}
inline void fish(BoardAdapter& b, unsigned phase, int y, uint16_t color) {
  color=softColor(color);
  // Triangular horizontal path: turn at the glass, never overlap clock text.
  const unsigned travel=phase%520;
  const int direction=travel<260 ? 1 : -1;
  const int x=30+int(travel<260 ? travel : 520-travel);
  const int wag=(phase/6)%2 ? 1 : -1;
  for (int dy=-5;dy<=5;++dy)
    b.line(x-direction*9,y,x-direction*17,y+dy+wag,color);
  b.roundedRectangle(x-11,y-6,22,13,6,color);
  b.circle(x+direction*6,y-2,2,softColor(BoardAdapter::foreground));
  b.line(x-2,y+1,x-direction*5,y+4,softColor(BoardAdapter::accent));
}
inline void background(BoardAdapter& b, uint64_t) {
  b.rectangle(0,122,320,118,BoardAdapter::background);
  floor(b); plant(b,44,236,22); plant(b,276,236,29);
}
inline void bubbles(BoardAdapter& b,uint64_t nowMs) {
  for (int i=0;i<4;++i) {
    const int y=229-int((nowMs/100+i*24)%96);
    bubble(b,63+i*65,y,2+i%2);
  }
}
inline void clockBubbles(BoardAdapter& b,uint64_t nowMs) {
  for(unsigned side=0;side<2;++side) {
    const unsigned phase=unsigned((nowMs/45+side*53)%100);
    const int x=side ? 294 : 26;
    const int drift=int((phase/20)%3)-1;
    const int y=112-int(phase);
    const int radius=side ? 9 : 8;
    bubble(b,x+drift,y,radius);
    b.rectangle(x+drift-3,y-3,2,2,BoardAdapter::white);
  }
}
inline void school(BoardAdapter& b, uint64_t nowMs) {
  // Foreground fish: card surfaces below, alarm lettering above.
  const auto swimY=[](uint64_t phase) { const int t=phase%140;return 150+(t<70 ? t : 140-t); };
  const auto bottomY=[](uint64_t phase,int base) {const int t=phase%22;return base+(t<11 ? t : 22-t);};
  fish(b,unsigned((nowMs/95)%520),bottomY(nowMs/400,202),BoardAdapter::pink);
  fish(b,unsigned((nowMs/130+210)%520),swimY(nowMs/230+60),BoardAdapter::seaweed);
  fish(b,unsigned((nowMs/110+380)%520),swimY(nowMs/210+95),BoardAdapter::bubble);
  fish(b,unsigned((nowMs/120+120)%520),bottomY(nowMs/500+6,216),BoardAdapter::yellow);
}

inline void animate(BoardAdapter& b, uint64_t nowMs) { background(b,nowMs); school(b,nowMs); bubbles(b,nowMs); }

}
