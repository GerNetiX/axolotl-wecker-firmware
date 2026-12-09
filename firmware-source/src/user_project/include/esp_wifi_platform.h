#pragma once
#include "wifi_platform.h"
#include <atomic>

class EspWifiPlatform final : public WifiPlatform {
 public:
  bool startScan() override;
  bool takeScan(WifiScanResult&) override;
  bool startConnect(const char*, const char*) override;
  bool takeConnect(WifiConnectResult&) override;
  WifiConnection connection() override;
 private:
  enum class Operation { scan, connect };
  bool start(Operation);
  static void worker(void*);
  std::atomic<bool> busy_{false}, ready_{false};
  Operation operation_ = Operation::scan;
  WifiScanResult scan_;
  WifiConnectResult connect_ = WifiConnectResult::startFailed;
  char ssid_[33]{}, password_[64]{};
};
