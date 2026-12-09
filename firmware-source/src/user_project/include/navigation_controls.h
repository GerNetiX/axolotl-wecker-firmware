#pragma once
#include <board_adapter.h>

namespace NavigationControls {
// Keep the visible button; enlarge its touch area to the screen edges.
constexpr int16_t backX = 240, backY = 2, backWidth = 76, backHeight = 30;
inline bool backContains(const TouchPoint& p) {
  return p.pressed && p.x >= 224 && p.x < 320 && p.y >= 0 && p.y < 52;
}
inline void drawBack(BoardAdapter& board) {
  board.rectangle(backX, backY, backWidth, backHeight, BoardAdapter::white);
  board.rectangle(backX + 2, backY + 2, backWidth - 4, backHeight - 4, BoardAdapter::black);
  board.text("< ZURUECK", backX + 8, backY + 10, BoardAdapter::white, 1);
}
}
