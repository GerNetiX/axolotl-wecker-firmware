#pragma once
#include <cstddef>
#include <cstdint>

struct WifiNetwork { char ssid[33]{}; int rssi = 0; bool secure = true; };
struct WifiScanResult {
  static constexpr size_t capacity = 16;
  WifiNetwork networks[capacity]{};
  size_t count = 0;
  bool success = false, truncated = false;
};
struct WifiConnection {
  bool connected = false, connecting = false;
  char address[16]{};
  char ssid[33]{};
  int rssi = -127;
};
enum class WifiConnectResult { savedAndStarted, saveFailed, startFailed };
class WifiPlatform {
 public:
  virtual ~WifiPlatform() = default;
  virtual bool startScan() = 0;
  virtual bool takeScan(WifiScanResult&) = 0;
  virtual bool startConnect(const char* ssid, const char* password) = 0;
  virtual bool takeConnect(WifiConnectResult&) = 0;
  virtual WifiConnection connection() = 0;
};
class NoWifiPlatform final : public WifiPlatform {
 public:
  bool startScan() override { return false; }
  bool takeScan(WifiScanResult&) override { return false; }
  bool startConnect(const char*, const char*) override { return false; }
  bool takeConnect(WifiConnectResult&) override { return false; }
  WifiConnection connection() override { return {}; }
};
