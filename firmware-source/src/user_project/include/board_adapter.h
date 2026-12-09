#pragma once

#include <stdint.h>
#include "board_geometry.h"
#include "battery_status.h"

struct TouchPoint {
  bool pressed;
  int16_t x;
  int16_t y;
};

class BoardAdapter {
 public:
  static constexpr int16_t width = BoardGeometry::width;
  static constexpr int16_t height = BoardGeometry::height;
  // Local aquarium theme. Legacy game color names map to readable theme roles.
  static constexpr unsigned nightTheme = 2;
  static constexpr unsigned beigeRoseTheme = 3;
  static constexpr unsigned themeCount = 4;
  static constexpr uint16_t aquariumBlue = 0xBE9F;
  static constexpr uint16_t roseSurface = 0xF61D;
  static constexpr uint16_t roseAccent = 0x5988;
  static inline uint16_t background = aquariumBlue;
  static inline uint16_t surface = roseSurface;
  static inline uint16_t foreground = 0x49A7;
  static inline uint16_t accent = roseAccent;
  static inline uint16_t seaweed = 0x7CD1;
  static inline uint16_t bubble = 0xBE78;
  static inline uint16_t sand = 0xEED8;
  static inline uint16_t pink = 0xDD56;
  static inline uint16_t black = background;
  static inline uint16_t white = foreground;
  static inline uint16_t brandNavy = background;
  static inline uint16_t brandBlue = surface;
  static inline uint16_t brandAccent = accent;
  static constexpr uint16_t blue = 0x53F2;
  static constexpr uint16_t green = 0x540D;
  static constexpr uint16_t red = 0xB28C;
  static constexpr uint16_t yellow = 0xB446;
  static constexpr uint16_t cyan = 0x4C92;
  static constexpr uint16_t magenta = 0x9B32;

  static void setTheme(unsigned theme) {
    if (theme == 1) { // Sea glass: pale mint and muted teal.
      background=0xEF7C; surface=0xBE78; foreground=0x21C8; accent=0x32CC;
      seaweed=0x540D; bubble=0x9E36; sand=0xEED8; pink=0xDD56;
    } else if (theme == nightTheme) { // Night aquarium.
      background=0x10E4; surface=0x21A7; foreground=0xF75B; accent=0xDDF9;
      seaweed=0x7CD1; bubble=0x53F2; sand=0x31C8; pink=0xDD56;
    } else {
      background=theme==beigeRoseTheme ? 0xF75B : aquariumBlue; surface=roseSurface; foreground=0x49A7; accent=roseAccent;
      seaweed=0x7CD1; bubble=0xBE78; sand=0xEED8; pink=0xDD56;
    }
    black=brandNavy=background; white=foreground; brandBlue=surface; brandAccent=accent;
  }
  void begin();
  TouchPoint readTouch();
  void clear(uint16_t color);
  void rectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
  void line(int16_t startX, int16_t startY, int16_t endX, int16_t endY, uint16_t color);
  void roundedRectangle(int16_t x, int16_t y, int16_t w, int16_t h, int16_t radius, uint16_t color);
  void circle(int16_t x, int16_t y, int16_t radius, uint16_t color);
  void text(const char* value, int16_t x, int16_t y, uint16_t color, uint8_t size = 1);
  void unicodeText(const char* value, int16_t x, int16_t y, uint16_t color);
  void present();
  void setBrightness(uint8_t brightness);
  void setBacklightSleeping(bool sleeping);
  void setBatteryStatus(const BatteryStatus& status) { battery_ = status; }
  void drawBatteryStatus(int16_t x, int16_t y);
  void titleBar(uint16_t color);
  void menuCard(int16_t y, uint16_t color, bool selected);
 private:
  uint8_t requestedBrightness_ = 255;
  bool backlightSleeping_ = false;
  BatteryStatus battery_;

};
