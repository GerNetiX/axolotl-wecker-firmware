#include "esp_wifi_platform.h"
#include "wifi_keyboard.h"
#include "basissoftware/wifi_manager.h"
#include "basissoftware/functions/initWifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include <esp_wifi.h>
#include <cstring>
#include <cstdio>
#include <memory>
#include <new>
#include <algorithm>

bool EspWifiPlatform::start(Operation operation) {
  if (ready_.load() || busy_.exchange(true)) return false;
  operation_=operation;
  if (xTaskCreate(worker,"clock-wifi",4096,this,1,nullptr)!=pdPASS) {
    WifiKeyboard::wipe(password_,sizeof(password_)); busy_.store(false); return false;
  }
  return true;
}
bool EspWifiPlatform::startScan() { return start(Operation::scan); }
bool EspWifiPlatform::startConnect(const char* ssid,const char* password) {
  if (!ssid || !password || !*ssid || std::strlen(ssid)>32 || std::strlen(password)>63 || ready_.load() || busy_.load()) return false;
  std::strcpy(ssid_,ssid); std::strcpy(password_,password);
  const bool accepted=start(Operation::connect);
  if(!accepted) { WifiKeyboard::wipe(password_,sizeof(password_)); WifiKeyboard::wipe(ssid_,sizeof(ssid_)); }
  return accepted;
}
bool EspWifiPlatform::takeScan(WifiScanResult& result) {
  if (busy_.load() || !ready_.load() || operation_!=Operation::scan) return false;
  result=scan_; ready_.store(false); return true;
}
bool EspWifiPlatform::takeConnect(WifiConnectResult& result) {
  if (busy_.load() || !ready_.load() || operation_!=Operation::connect) return false;
  result=connect_; ready_.store(false); return true;
}
WifiConnection EspWifiPlatform::connection() {
  WifiConnection result;
  result.connecting=std::strcmp(wifiStationStateName(),"connecting")==0;
  const char* ip=wifiStationIpv4();
  result.connected=std::strcmp(wifiStationStateName(),"connected")==0 && ip && *ip;
  if(result.connected) {
    std::snprintf(result.address,sizeof(result.address),"%s",ip);
    wifi_ap_record_t accessPoint{};
    if(esp_wifi_sta_get_ap_info(&accessPoint)==ESP_OK) {
      std::memcpy(result.ssid,accessPoint.ssid,sizeof(result.ssid)-1);
      result.rssi=accessPoint.rssi;
    }
  }
  return result;
}
void EspWifiPlatform::worker(void* context) {
  auto& self=*static_cast<EspWifiPlatform*>(context);
  if(self.operation_==Operation::scan) {
    self.scan_={};
    constexpr size_t size=8192;
    std::unique_ptr<char[]> json(new(std::nothrow) char[size]{});
    if(json && scanWifiNetworksJson(json.get(),size)==ESP_OK) {
      cJSON* root=cJSON_Parse(json.get());
      const cJSON* networks=root?cJSON_GetObjectItemCaseSensitive(root,"networks"):nullptr;
      if(cJSON_IsArray(networks)) {
        self.scan_.success=true;
        self.scan_.truncated=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"truncated"));
        const cJSON* item=nullptr;
        cJSON_ArrayForEach(item,networks) {
          const cJSON* ssid=cJSON_GetObjectItemCaseSensitive(item,"ssid");
          const cJSON* rssi=cJSON_GetObjectItemCaseSensitive(item,"rssi");
          const cJSON* secure=cJSON_GetObjectItemCaseSensitive(item,"secure");
          if(!cJSON_IsString(ssid) || !ssid->valuestring || !*ssid->valuestring || std::strlen(ssid->valuestring)>32 || !cJSON_IsNumber(rssi) || !cJSON_IsBool(secure)) continue;
          bool valid=true;
          for(const auto* p=reinterpret_cast<const unsigned char*>(ssid->valuestring);*p;++p) if(*p<32 || *p==127) valid=false;
          if(!valid) continue;
          bool duplicate=false;
          for(size_t i=0;i<self.scan_.count;++i) if(std::strcmp(self.scan_.networks[i].ssid,ssid->valuestring)==0) duplicate=true;
          if(duplicate) continue;
          if(self.scan_.count==WifiScanResult::capacity) { self.scan_.truncated=true; break; }
          auto& network=self.scan_.networks[self.scan_.count++];
          std::strcpy(network.ssid,ssid->valuestring);network.rssi=rssi->valueint;network.secure=cJSON_IsTrue(secure);
        }
        std::sort(self.scan_.networks,self.scan_.networks+self.scan_.count,[](const auto& a,const auto& b){return a.rssi>b.rssi;});
      }
      cJSON_Delete(root);
    }
  } else {
    const auto status=saveWifiStationCredentials(self.ssid_,self.password_);
    WifiKeyboard::wipe(self.password_,sizeof(self.password_));
    self.connect_=status!=ESP_OK?WifiConnectResult::saveFailed:
      requestWifiStationConnectFromSavedCredentials()==ESP_OK?WifiConnectResult::savedAndStarted:WifiConnectResult::startFailed;
    WifiKeyboard::wipe(self.ssid_,sizeof(self.ssid_));
  }
  // Publish results only once every worker-owned buffer is final.
  self.ready_.store(true); self.busy_.store(false);
  vTaskDelete(nullptr);
}
