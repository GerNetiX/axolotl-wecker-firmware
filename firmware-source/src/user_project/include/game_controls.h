#pragma once
#include "board_adapter.h"

namespace GameControls {
struct Rect {
 int16_t x, y, w, h;
 bool contains(const TouchPoint& p) const { return p.pressed && p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
};
// Direction values: left=0, right=1, up=2, down=3.
// The header is navigation-only. Swipes may start anywhere below it.
class Swipe {
 public:
  void begin(const TouchPoint& p) { x_ = p.x; y_ = p.y; }
  int update(const TouchPoint& p, int minimumDistance = 20, int axisMargin = 4) {
    const int dx = p.x - x_, dy = p.y - y_;
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if ((ax < minimumDistance && ay < minimumDistance) ||
        (ax - ay < axisMargin && ay - ax < axisMargin)) return -1;
    x_ = p.x; y_ = p.y;
    return ax > ay ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3);
  }
 private:
  int16_t x_ = 0, y_ = 0;
};
// Keyboard arrow cluster: up above the left/down/right row.
constexpr Rect froggerButtons[] = {{192,160,40,60}, {280,160,40,60}, {236,96,40,60}, {236,160,40,60}};
inline int froggerDirection(const TouchPoint& p) {
 for (int direction = 0; direction < 4; ++direction)
   if (froggerButtons[direction].contains(p)) return direction;
 return -1;
}
inline void drawFrogger(BoardAdapter& b) {
 for (int direction = 0; direction < 4; ++direction) {
   const auto& r = froggerButtons[direction];
   b.roundedRectangle(r.x,r.y,r.w,r.h,5,BoardAdapter::blue);
   const int cx = r.x+r.w/2, cy = r.y+r.h/2;
   // Filled geometry rather than font glyphs: clear arrows on every font.
   if (direction < 2) {
     const int sign = direction == 0 ? -1 : 1;
     for (int d=0;d<10;++d) b.rectangle(cx+sign*(12-d),cy-d,1,2*d+1,BoardAdapter::white);
     b.rectangle(direction == 0 ? cx-3 : cx-12,cy-3,16,6,BoardAdapter::white);
   } else {
     const int sign = direction == 2 ? -1 : 1;
     for (int d=0;d<10;++d) b.rectangle(cx-d,cy+sign*(12-d),2*d+1,1,BoardAdapter::white);
     b.rectangle(cx-3,direction == 2 ? cy-3 : cy-12,6,16,BoardAdapter::white);
   }
 }
}
constexpr Rect action{240, 156, 80, 80};
inline void draw(BoardAdapter& b, bool withFire = false) {
 b.text("WISCHEN", 242, 64, BoardAdapter::white, 1);
 b.text("Richtung", 242, 84, BoardAdapter::brandAccent, 1);
 b.text("waehlen", 242, 100, BoardAdapter::brandAccent, 1);
 if (withFire) {
   b.roundedRectangle(action.x, action.y, action.w, action.h, 5, BoardAdapter::red);
   b.text("AKTION", 246, 188, BoardAdapter::white, 2);
 }
}
inline void drawHorizontal(BoardAdapter& b) {
 b.text("ZIEHEN", 242, 64, BoardAdapter::white, 1);
 b.text("Schlaeger", 242, 84, BoardAdapter::brandAccent, 1);
 b.text("folgt dem", 242, 100, BoardAdapter::brandAccent, 1);
 b.text("Finger", 242, 116, BoardAdapter::brandAccent, 1);
}
}
