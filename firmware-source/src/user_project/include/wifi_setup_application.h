#pragma once
#include "board_adapter.h"
#include "wifi_platform.h"
#include "wifi_keyboard.h"

class WifiSetupApplication {
 public:
  WifiSetupApplication(WifiPlatform& platform, BoardAdapter& board) : platform_(platform), board_(board) {}
  void show();
  void hide();
  void tick(uint64_t nowMs, const TouchPoint& touch, bool visible);
  bool takeMenuRequest() { const bool value = menuRequested_; menuRequested_ = false; return value; }
 private:
  enum class View { networks, ssid, password, connecting, result };
  void scan();
  void connect(uint64_t now);
  void render();
  void touch(const TouchPoint&, uint64_t);
  WifiPlatform& platform_;
  BoardAdapter& board_;
  WifiScanResult networks_;
  View view_ = View::networks;
  WifiKeyboard::Page keyboard_ = WifiKeyboard::Page::lower;
  char ssid_[33]{}, password_[64]{};
  const char* message_ = "";
  size_t page_ = 0;
  uint64_t revealUntilMs_ = 0, connectStartedMs_ = 0, nextStatusMs_ = 0;
  bool scanning_ = false, dirty_ = true, wasPressed_ = true, menuRequested_ = false;
  bool manual_ = false, secure_ = true, reveal_ = false, connectSubmitted_ = false;
};
