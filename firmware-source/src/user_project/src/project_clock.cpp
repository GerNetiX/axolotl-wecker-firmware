#include "project_clock.h"
#include <atomic>
#include <ctime>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <esp_netif_sntp.h>
#include <esp_timer.h>
#include <esp_log.h>
namespace {
std::atomic<bool> synchronized{false};
void synced(timeval*) { synchronized.store(true); ESP_LOGI("axolotl-clock", "NTP time synchronized"); }
}
ClockSample ProjectClock::sample() {
  const uint64_t nowMs = esp_timer_get_time()/1000;
  auto* station = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_ip_info_t ip{};
  connected_ = station && esp_netif_is_netif_up(station) && esp_netif_get_ip_info(station,&ip)==ESP_OK && ip.ip.addr;
  wifi_ap_record_t accessPoint{};
  rssi_=connected_ && esp_wifi_sta_get_ap_info(&accessPoint)==ESP_OK ? accessPoint.rssi : -127;
  if (!started_ && connected_ && nowMs >= nextAttemptMs_) {
    nextAttemptMs_ = nowMs + 10000;
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.wait_for_sync = false;
    config.sync_cb = synced;
    const auto result = esp_netif_sntp_init(&config);
    started_ = result == ESP_OK;
    ESP_LOGI("axolotl-clock", "NTP start: %s", esp_err_to_name(result));
  }
  if (synchronized.load()) return berlinTime(static_cast<int64_t>(std::time(nullptr)),nowMs);
  ClockSample waiting;
  waiting.monotonicMs = nowMs;
  return waiting;
}
