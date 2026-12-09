#pragma once
namespace Axolotl {
enum class Screen { clock, apps, hardware, settings };
struct Rect {
  int x, y, w, h;
  constexpr bool contains(int px, int py) const { return px >= x && py >= y && px < x+w && py < y+h; }
};
constexpr Rect topButton{232, 12, 80, 16};
class Navigation {
 public:
  int takeAlarmRequest() { int value=alarmRequest_;alarmRequest_=-1;return value; }
  Screen screen() const { return screen_; }
  void show(Screen screen) { screen_ = screen; held_ = false; }
  bool touch(bool pressed, int x, int y) {
    if (screen_ == Screen::apps || screen_ == Screen::settings) return false;
    if (pressed) {
      if (!held_) {
        startX_ = x; startY_ = y;
        if(screen_==Screen::clock) for(int i=0;i<4;++i) {
          if(Rect{8+(i%2)*156,122+(i/2)*33,148,31}.contains(x,y)) {
            alarmRequest_=i;held_=true;screen_=Screen::settings;return true;
          }
        }
        // Open on contact, with edge padding; menu consumes the held finger.
        if (Rect{224, 0, 96, 52}.contains(x,y)) {
          held_ = true; screen_ = screen_==Screen::hardware ? Screen::settings : Screen::apps; return true;
        }
      }
      held_ = true; lastX_ = x; lastY_ = y;
      return false;
    }
    if (!held_) return false;
    held_ = false;
    const auto hit = [this](Rect r) { return r.contains(startX_,startY_) && r.contains(lastX_,lastY_); };
    const Screen before = screen_;
    if (screen_ == Screen::clock) {
      if (hit(topButton)) screen_ = Screen::apps;
    } else if (hit(topButton)) screen_ = Screen::apps;
    return before != screen_;
  }
 private:
  int alarmRequest_=-1;
  Screen screen_ = Screen::clock;
  bool held_ = false;
  int startX_=0, startY_=0, lastX_=0, lastY_=0;
};
}
