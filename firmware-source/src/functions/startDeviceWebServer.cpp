#include "basissoftware/functions/startDeviceWebServer.h"

#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <memory>

#include "esp_http_server.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "basissoftware/config.h"
#include "basissoftware/crash_diagnostics.h"
#include "basissoftware/feedback.h"
#include "basissoftware/functions/initWifi.h"
#include "basissoftware/mqtt_ota.h"
#include "basissoftware/ota_update.h"
#include "basissoftware/project_hooks.h"
#include "basissoftware/provisioning_config.h"
#include "basissoftware/wifi_manager.h"

namespace {
constexpr const char *TAG = "deviceWeb";
constexpr size_t LOG_RESPONSE_SIZE = 2304;
constexpr size_t WIFI_SCAN_RESPONSE_SIZE = 2048;
httpd_handle_t server = nullptr;

const char *resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_EXT: return "external_reset";
    case ESP_RST_SW: return "software_reset";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt_watchdog";
    case ESP_RST_TASK_WDT: return "task_watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "sdio";
    case ESP_RST_UNKNOWN:
    default: return "unknown";
  }
}

esp_err_t sendPortalPage(httpd_req_t *request) {
  constexpr const char *body =
      "<!doctype html>"
      "<html lang=\"de\">"
      "<head>"
      "<meta charset=\"utf-8\">"
      "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
      "<title>GerNetiX Device</title>"
      "<style>"
      ":root{color-scheme:dark;--bg:#0b1018;--panel:#111827;--line:#334155;--text:#e5e7eb;--muted:#94a3b8;--accent:#22d3ee;--accent-dark:#0e7490}"
      "*{box-sizing:border-box}"
      "body{min-height:100vh;margin:0;background:radial-gradient(circle at top,#164e63 0,#0b1018 42rem);color:var(--text);font:16px/1.45 system-ui,-apple-system,BlinkMacSystemFont,Segoe UI,sans-serif}"
      "main{width:min(100% - 2rem,42rem);margin:0 auto;padding:2.5rem 0}"
      ".brand{margin-bottom:1.25rem}.brand-row{display:flex;align-items:center;gap:.8rem}.brand-logo{width:52px;height:52px;flex:0 0 auto}.brand-word{margin:0 0 .28rem;color:#f8fafc;font-size:1.05rem;font-weight:900;letter-spacing:.12em}.brand-word span{color:var(--accent)}.eyebrow{margin:0 0 .35rem;color:var(--accent);font-size:.78rem;font-weight:800;letter-spacing:.09em;text-transform:uppercase}"
      "h1{margin:0;font-size:clamp(1.65rem,6vw,2.2rem);line-height:1.1}.basis-meta{margin:.65rem 0 0;color:var(--muted);font-size:.9rem}"
      ".panel{border:1px solid var(--line);border-radius:14px;padding:1.25rem;background:rgba(15,23,42,.92);box-shadow:0 24px 60px rgba(0,0,0,.22)}"
      ".intro{margin:0 0 1.15rem;color:#cbd5e1}.intro code{color:#cffafe}"
      "label{display:grid;gap:.45rem;margin:1rem 0 0;color:#cbd5e1;font-size:.88rem;font-weight:750}"
      "select,input,button{width:100%;border-radius:8px;font:inherit}select,input{min-height:44px;border:1px solid var(--line);padding:.65rem .75rem;background:#0b1018;color:var(--text)}"
      "select:focus,input:focus{outline:2px solid var(--accent);outline-offset:2px;border-color:var(--accent)}"
      "button{min-height:44px;margin-top:1.25rem;border:1px solid var(--accent-dark);padding:.65rem .9rem;background:var(--accent-dark);color:#ecfeff;font-weight:800;cursor:pointer}button:hover{background:#0891b2;border-color:var(--accent)}"
      "#wifi-status{min-height:48px;margin-top:1rem;border:1px solid #155e75;border-radius:8px;padding:.75rem;background:#0c2130;color:#cffafe;white-space:pre-wrap;font-size:.9rem}"
      ".tech{margin-top:1rem;color:var(--muted);font-size:.85rem}.tech summary{cursor:pointer;color:#cbd5e1}#tech-status{white-space:pre-wrap;margin:.5rem 0;font:inherit}.links{display:flex;gap:1rem;margin-top:.5rem}.links a{color:#67e8f9;font-size:.88rem;text-decoration:none}.links a:hover{text-decoration:underline}"
      "</style>"
      "</head>"
      "<body>"
      "<main>"
      "<header class=\"brand\">"
      "<div class=\"brand-row\">"
      "<svg class=\"brand-logo\" viewBox=\"0 0 64 64\" role=\"img\" aria-label=\"GerNetiX\"><defs><linearGradient id=\"gx\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop stop-color=\"#62e6f4\"/><stop offset=\"1\" stop-color=\"#2378ef\"/></linearGradient></defs><rect width=\"64\" height=\"64\" rx=\"15\" fill=\"#07111e\"/><path d=\"M31 20a17 17 0 1 0 1 25V33H20\" fill=\"none\" stroke=\"#f5f8fb\" stroke-width=\"7\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/><path d=\"m38 18 20 28m0-28L38 46\" fill=\"none\" stroke=\"url(#gx)\" stroke-width=\"8\" stroke-linecap=\"round\"/></svg>"
      "<div><p class=\"brand-word\">GerNeti<span>X</span></p>"
      "<p class=\"eyebrow\">Dein Board</p>"
      "<h1>WLAN einrichten</h1>"
      "</div>"
      "</div>"
      "</header>"
      "<section class=\"panel\">"
      "<p class=\"intro\">Du bist mit dem Setup-WLAN deines Boards verbunden. Waehle dein Heim-WLAN und gib das Passwort ein; das Board wechselt danach von selbst hinueber.</p>"
      "<form method=\"post\" action=\"/wifi\">"
      "<label for=\"ssid\">WLAN</label>"
      "<select id=\"ssid\" name=\"ssid\"><option value=\"\">Suche Netzwerke...</option></select>"
      "<label for=\"password\">Passwort</label>"
      "<input id=\"password\" name=\"password\" type=\"password\" autocomplete=\"current-password\">"
      "<button type=\"submit\">Verbinden</button>"
      "</form>"
      "<div id=\"wifi-status\" role=\"status\">Waehle dein WLAN und gib das Passwort ein.</div>"
      "</section>"
      "<details class=\"tech\"><summary>Technische Details</summary>"
      "<p id=\"basis-meta\" class=\"basis-meta\"><strong>GerNetiX Basissoftware:</strong> wird geladen...</p>"
      "<pre id=\"tech-status\">Noch keine Verbindungsdaten.</pre>"
      "<nav class=\"links\"><a href=\"/status\">Statusdaten</a><a href=\"/logs\">Diagnose-Logs</a></nav></details>"
      "</main>"
      "<script>"
      "const statusBox=document.getElementById('wifi-status');"
      "const basisMeta=document.getElementById('basis-meta');"
      "const tech=document.getElementById('tech-status');let chosen='dein WLAN';"
      "function showStatus(s){basisMeta.innerHTML='<strong>GerNetiX Basissoftware:</strong> '+(s.basissoftwareVersion||s.runtimeVersion||'unbekannt')+' · Variante '+(s.basissoftwareVariant||'unbekannt');return s;}"
      "function signal(r){return r>=-60?'sehr gut':r>=-70?'gut':r>=-80?'maessig':'schwach';}"
      "function reasonHint(r){if(r===15||r===202||r===204)return 'Das Passwort scheint nicht zu stimmen.';if(r===201)return 'Das WLAN wurde nicht gefunden. Ist das Board in Reichweite?';if(r===203)return 'Der Router hat die Verbindung abgelehnt.';return 'Bitte Passwort und Reichweite pruefen.';}"
      "fetch('/status').then(r=>r.json()).then(showStatus).catch(()=>{basisMeta.textContent='Basissoftware-Metadaten nicht erreichbar.';});"
      "fetch('/wifi/scan').then(r=>r.json()).then(d=>{"
      "const s=document.getElementById('ssid');s.innerHTML='';"
      "(d.networks||[]).forEach(n=>{const o=document.createElement('option');"
      "o.value=n.ssid;o.textContent=n.ssid+' · Empfang '+signal(n.rssi)+(n.secure?'':' · offen');s.appendChild(o);});"
      "if(!s.children.length){const o=document.createElement('option');o.value='';o.textContent='Keine Netzwerke gefunden';s.appendChild(o);}"
      "}).catch(()=>{document.getElementById('ssid').innerHTML='<option value=\"\">Scan fehlgeschlagen</option>';});"
      "function poll(){fetch('/status').then(r=>r.json()).then(showStatus).then(s=>{"
      "tech.textContent='Modus '+s.wifiMode+' · Station '+s.wifiStationState+' · Status '+s.wifiLastConnectStatus+' · Grund '+s.wifiLastDisconnectReason+(s.wifiStationIp?' · IP '+s.wifiStationIp:'');"
      "if(s.wifiStationState==='connecting'){statusBox.textContent='Verbinde mit '+chosen+' ... das kann bis zu 30 Sekunden dauern.';setTimeout(poll,1000);}"
      "else if(s.wifiStationState==='connected'){statusBox.textContent='Verbunden mit '+chosen+'.'+(s.wifiStationIp?' Das Board ist jetzt unter '+s.wifiStationIp+' in deinem WLAN erreichbar.':'')+' Dieses Setup-WLAN schaltet sich gleich ab.';}"
      "else if(s.wifiStationState==='failed'){statusBox.textContent='Die Verbindung hat nicht geklappt. '+reasonHint(s.wifiLastDisconnectReason)+' Du kannst es gleich noch einmal versuchen.';}"
      "}).catch(()=>{});}"
      "document.querySelector('form').addEventListener('submit',e=>{"
      "e.preventDefault();chosen=e.target.ssid.value||chosen;statusBox.textContent='Speichere die Zugangsdaten auf dem Board ...';"
      "fetch('/wifi',{method:'POST',body:new URLSearchParams(new FormData(e.target))})"
      ".then(()=>{statusBox.textContent='Gespeichert. Das Board verbindet sich jetzt mit '+chosen+' ...';setTimeout(poll,1000);})"
      ".catch(()=>{statusBox.textContent='Das Board antwortet gerade nicht. Es wechselt vermutlich schon in dein WLAN; warte kurz und lade die Seite neu.';});"
      "});"
      "</script>"
      "</body>"
      "</html>";

  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_type(request, "text/html; charset=utf-8");
  return httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
}

esp_err_t rootHandler(httpd_req_t *request) {
#if defined(GERNETIX_COMMUNICATION_DEVICE_ACCESS_POINT) && GERNETIX_COMMUNICATION_DEVICE_ACCESS_POINT == 1 \
    && defined(GERNETIX_COMMUNICATION_ROLE_HOST) && GERNETIX_COMMUNICATION_ROLE_HOST == 1
  if (const char *projectPage = projectRootPageHtml(); projectPage != nullptr) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, projectPage, HTTPD_RESP_USE_STRLEN);
  }
#endif
  return sendPortalPage(request);
}

esp_err_t healthHandler(httpd_req_t *request) {
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  return httpd_resp_sendstr(request, "ok\n");
}

esp_err_t projectStatusHandler(httpd_req_t *request) {
  char body[512] = {};
  if (!writeProjectStatusJson(body, sizeof(body))) {
    std::snprintf(body, sizeof(body), "{\"available\":false}");
  }
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_type(request, "application/json");
  return httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
}

esp_err_t captivePortalHandler(httpd_req_t *request) {
  return sendPortalPage(request);
}

bool isPersistentProjectAccessPoint() {
#if defined(GERNETIX_COMMUNICATION_DEVICE_ACCESS_POINT) && GERNETIX_COMMUNICATION_DEVICE_ACCESS_POINT == 1 \
    && defined(GERNETIX_COMMUNICATION_ROLE_HOST) && GERNETIX_COMMUNICATION_ROLE_HOST == 1
  return true;
#else
  return false;
#endif
}

esp_err_t connectivityProbeHandler(httpd_req_t *request) {
  if (!isPersistentProjectAccessPoint()) return sendPortalPage(request);

  if (std::strcmp(request->uri, "/generate_204") == 0
      || std::strcmp(request->uri, "/gen_204") == 0) {
    httpd_resp_set_status(request, "204 No Content");
    return httpd_resp_send(request, "", 0);
  }
  if (std::strcmp(request->uri, "/connecttest.txt") == 0) {
    httpd_resp_set_type(request, "text/plain");
    return httpd_resp_sendstr(request, "Microsoft Connect Test");
  }
  if (std::strcmp(request->uri, "/ncsi.txt") == 0) {
    httpd_resp_set_type(request, "text/plain");
    return httpd_resp_sendstr(request, "Microsoft NCSI");
  }
  httpd_resp_set_type(request, "text/html");
  return httpd_resp_sendstr(
      request,
      "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
}

esp_err_t statusHandler(httpd_req_t *request) {
  char *provisioningJson = static_cast<char *>(std::calloc(4096, 1));
  char *runtimeResources = static_cast<char *>(std::calloc(6144, 1));
  char *body = static_cast<char *>(std::calloc(18432, 1));
  if (provisioningJson == nullptr || runtimeResources == nullptr || body == nullptr) {
    std::free(provisioningJson);
    std::free(runtimeResources);
    std::free(body);
    httpd_resp_set_status(request, "500 Internal Server Error");
    return httpd_resp_sendstr(request, "{\"error\":\"status_memory_allocation_failed\"}\n");
  }
  writeProvisioningStatusJson(provisioningJson, 4096);
  char hostname[32] = {};
  writeProvisioningHostname(hostname, sizeof(hostname));
  char otaJson[256] = {};
  writeOtaStatusJson(otaJson, sizeof(otaJson));
  char mqttJson[256] = {};
  writeMqttOtaStatusJson(mqttJson, sizeof(mqttJson));
  char buildId[65] = {};
  char crashReport[1024] = {};
  writeFirmwareBuildId(buildId, sizeof(buildId));
  if (!writeCrashDiagnosticsJson(crashReport, sizeof(crashReport))) std::snprintf(crashReport, sizeof(crashReport), "null");
  if (!writeRuntimeResourceDiagnosticsJson(runtimeResources, 6144)) std::snprintf(runtimeResources, 6144, "null");

  const long long uptimeMs =
      static_cast<long long>(esp_timer_get_time() / 1000);

  std::snprintf(
      body,
      18432,
      "{"
      "\"device\":\"%s\","
      "\"runtime\":\"%s\","
      "\"runtimeVersion\":\"%s\","
      "\"basissoftwareVersion\":\"%s\","
      "\"basissoftwareVariant\":\"%s\","
      "\"build_id\":\"%s\","
      "\"wifiMode\":\"%s\","
      "\"setupApSsid\":\"%s\","
      "\"setupApChannel\":%u,"
      "\"wifiStationState\":\"%s\","
      "\"wifiStationIp\":\"%s\","
      "\"wifiLastConnectStatus\":%d,"
      "\"wifiLastDisconnectReason\":%d,"
      "\"uptimeMs\":%lld,"
      "\"reset_reason\":\"%s\","
      "\"free_heap_bytes\":%u,"
      "\"minimum_free_heap_bytes\":%u,"
      "\"crash_report\":%s,"
      "\"diagnostics\":%s,"
      "%s,"
      "%s,"
      "%s"
      "}\n",
      hostname,
      GERNETIX_RUNTIME_NAME,
      GERNETIX_RUNTIME_VERSION,
      GERNETIX_BASISSOFTWARE_VERSION,
      GERNETIX_BASISSOFTWARE_VARIANT,
      buildId,
      wifiRuntimeModeName(),
      WIFI_SETUP_AP_SSID,
      WIFI_SETUP_AP_CHANNEL,
      wifiStationStateName(),
      wifiStationIpv4(),
      wifiLastConnectStatus(),
      wifiLastDisconnectReason(),
      uptimeMs,
      resetReasonName(esp_reset_reason()),
      static_cast<unsigned>(esp_get_free_heap_size()),
      static_cast<unsigned>(esp_get_minimum_free_heap_size()),
      crashReport,
      runtimeResources,
      provisioningJson,
      otaJson,
      mqttJson);

  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_type(request, "application/json");
  const esp_err_t status = httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
  std::free(provisioningJson);
  std::free(runtimeResources);
  std::free(body);
  return status;
}

char hexToNibble(char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  return 0;
}

void urlDecode(char *value) {
  char *read = value;
  char *write = value;
  while (*read != '\0') {
    if (*read == '+') {
      *write++ = ' ';
      read++;
      continue;
    }
    if (*read == '%' && read[1] != '\0' && read[2] != '\0') {
      *write++ = static_cast<char>((hexToNibble(read[1]) << 4) | hexToNibble(read[2]));
      read += 3;
      continue;
    }
    *write++ = *read++;
  }
  *write = '\0';
}

void findFormValue(const char *body, const char *key, char *target, size_t targetSize) {
  if (target == nullptr || targetSize == 0) {
    return;
  }
  target[0] = '\0';

  const size_t keyLength = std::strlen(key);
  const char *cursor = body;
  while (cursor != nullptr && *cursor != '\0') {
    if (std::strncmp(cursor, key, keyLength) == 0 && cursor[keyLength] == '=') {
      cursor += keyLength + 1;
      size_t copied = 0;
      while (*cursor != '\0' && *cursor != '&' && copied + 1 < targetSize) {
        target[copied++] = *cursor++;
      }
      target[copied] = '\0';
      urlDecode(target);
      return;
    }
    cursor = std::strchr(cursor, '&');
    if (cursor != nullptr) {
      cursor++;
    }
  }
}

esp_err_t readRequestBody(httpd_req_t *request, char *body, size_t bodySize, size_t maxLength) {
  if (body == nullptr || bodySize == 0 || request->content_len <= 0 || request->content_len > maxLength || request->content_len >= bodySize) {
    feedbackWarning(TAG, "Rejected request body: length=%d max=%u", request->content_len, static_cast<unsigned>(maxLength));
    httpd_resp_set_status(request, "413 Payload Too Large");
    return httpd_resp_sendstr(request, "{\"error\":\"payload_too_large\"}\n");
  }

  int received = 0;
  while (received < request->content_len) {
    const int chunk = httpd_req_recv(
        request,
        body + received,
        request->content_len - received);
    if (chunk <= 0) {
      feedbackWarning(TAG, "Request body read failed after %d bytes", received);
      httpd_resp_set_status(request, "400 Bad Request");
      return httpd_resp_sendstr(request, "{\"error\":\"request_read_failed\"}\n");
    }
    received += chunk;
  }
  body[received] = '\0';
  return ESP_OK;
}

esp_err_t provisioningHandler(httpd_req_t *request) {
  // Die Puffer dieses Handlers (Payload, Statusdokument, Antwort) und die
  // anschliessend geladene ProvisioningConfig ueberschritten zusammen den
  // Stack des Webserver-Tasks; die Korruption traf den Nachbartask ipc0 und
  // endete in einem Panic. Grosse Puffer liegen deshalb auf dem Heap.
  constexpr size_t BODY_BYTES = 4097;
  constexpr size_t STATUS_BYTES = 4096;
  constexpr size_t RESPONSE_BYTES = 4200;
  std::unique_ptr<char[]> bodyBuffer(new (std::nothrow) char[BODY_BYTES]());
  std::unique_ptr<char[]> statusBuffer(new (std::nothrow) char[STATUS_BYTES]());
  std::unique_ptr<char[]> responseBuffer(new (std::nothrow) char[RESPONSE_BYTES]());
  if (!bodyBuffer || !statusBuffer || !responseBuffer) {
    httpd_resp_set_status(request, "503 Service Unavailable");
    return httpd_resp_sendstr(request, "{\"error\":\"out_of_memory\"}\n");
  }
  char *body = bodyBuffer.get();
  char *provisioningJson = statusBuffer.get();
  char *response = responseBuffer.get();
  const esp_err_t readStatus = readRequestBody(request, body, BODY_BYTES, 4096);
  if (readStatus != ESP_OK) {
    return readStatus;
  }

  const esp_err_t status = saveProvisioningPayload(body, std::strlen(body));
  if (status != ESP_OK) {
    httpd_resp_set_status(request, "422 Unprocessable Entity");
    return httpd_resp_sendstr(request, "{\"error\":\"invalid_provisioning_payload\"}\n");
  }

  const esp_err_t mqttStatus = startMqttOtaSubscriber();
  if (mqttStatus != ESP_OK && mqttStatus != ESP_ERR_NOT_FOUND) {
    feedbackWarning(TAG, "MQTT OTA client could not start after provisioning: %d", mqttStatus);
  }

  writeProvisioningStatusJson(provisioningJson, STATUS_BYTES);
  std::snprintf(response, RESPONSE_BYTES, "{%s}\n", provisioningJson);
  httpd_resp_set_type(request, "application/json");
  return httpd_resp_send(request, response, HTTPD_RESP_USE_STRLEN);
}

esp_err_t challengeHandler(httpd_req_t *request) {
  char body[1025] = {};
  const esp_err_t readStatus = readRequestBody(request, body, sizeof(body), 1024);
  if (readStatus != ESP_OK) {
    return readStatus;
  }

  char proof[768] = {};
  const esp_err_t proofStatus = writeChallengeProofJson(body, std::strlen(body), proof, sizeof(proof));
  if (proofStatus == ESP_ERR_INVALID_STATE) {
    httpd_resp_set_status(request, "409 Conflict");
    return httpd_resp_sendstr(request, "{\"error\":\"device_private_key_missing\"}\n");
  }
  if (proofStatus != ESP_OK) {
    httpd_resp_set_status(request, "422 Unprocessable Entity");
    return httpd_resp_sendstr(request, "{\"error\":\"invalid_challenge_payload\"}\n");
  }

  char response[800] = {};
  std::snprintf(response, sizeof(response), "{%s}\n", proof);
  httpd_resp_set_type(request, "application/json");
  return httpd_resp_send(request, response, HTTPD_RESP_USE_STRLEN);
}

esp_err_t otaHandler(httpd_req_t *request) {
  char body[2049] = {};
  const esp_err_t readStatus = readRequestBody(request, body, sizeof(body), 2048);
  if (readStatus != ESP_OK) return readStatus;

  const esp_err_t status = scheduleOtaUpdate(body, std::strlen(body));
  httpd_resp_set_type(request, "application/json");
  if (status == ESP_ERR_INVALID_RESPONSE) {
    httpd_resp_set_status(request, "401 Unauthorized");
    return httpd_resp_sendstr(request, "{\"error\":\"invalid_ota_authorization\"}\n");
  }
  if (status == ESP_ERR_INVALID_STATE) {
    httpd_resp_set_status(request, "409 Conflict");
    return httpd_resp_sendstr(request, "{\"error\":\"ota_busy_or_replayed\"}\n");
  }
  if (status != ESP_OK) {
    httpd_resp_set_status(request, "422 Unprocessable Entity");
    return httpd_resp_sendstr(request, "{\"error\":\"invalid_ota_command\"}\n");
  }
  httpd_resp_set_status(request, "202 Accepted");
  return httpd_resp_sendstr(request, "{\"status\":\"ota_queued\"}\n");
}

esp_err_t wifiScanHandler(httpd_req_t *request) {
  char *body = static_cast<char *>(std::malloc(WIFI_SCAN_RESPONSE_SIZE));
  if (body == nullptr) {
    httpd_resp_set_status(request, "500 Internal Server Error");
    return httpd_resp_sendstr(request, "{\"error\":\"scan_response_allocation_failed\"}\n");
  }

  const esp_err_t status = scanWifiNetworksJson(body, WIFI_SCAN_RESPONSE_SIZE);
  httpd_resp_set_type(request, "application/json");
  if (status != ESP_OK) {
    feedbackWarning(TAG, "WiFi scan request failed: status=%d", status);
    httpd_resp_set_status(request, "503 Service Unavailable");
  }
  const esp_err_t responseStatus = httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
  std::free(body);
  return responseStatus;
}

esp_err_t wifiConnectHandler(httpd_req_t *request) {
  char body[256] = {};
  const esp_err_t readStatus = readRequestBody(request, body, sizeof(body), 255);
  if (readStatus != ESP_OK) {
    return readStatus;
  }

  char ssid[33] = {};
  char password[65] = {};
  findFormValue(body, "ssid", ssid, sizeof(ssid));
  findFormValue(body, "password", password, sizeof(password));

  if (saveWifiStationCredentials(ssid, password) != ESP_OK) {
    feedbackWarning(TAG, "Rejected WiFi credentials: ssid length=%u", static_cast<unsigned>(std::strlen(ssid)));
    httpd_resp_set_status(request, "422 Unprocessable Entity");
    return httpd_resp_sendstr(request, "WLAN-Daten konnten nicht gespeichert werden.\n");
  }

  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  const esp_err_t responseStatus = httpd_resp_sendstr(
      request,
      "WLAN-Daten gespeichert. Verbindung wird im Hintergrund gestartet. Wenn sie klappt, verschwindet der Setup-AP.\n");
  const esp_err_t connectStatus = requestWifiStationConnectFromSavedCredentials();
  if (connectStatus != ESP_OK) {
    feedbackWarning(TAG, "WiFi connect task could not be scheduled: %d", connectStatus);
  }
  return responseStatus;
}

esp_err_t logsHandler(httpd_req_t *request) {
  char *body = static_cast<char *>(std::malloc(LOG_RESPONSE_SIZE));
  if (body == nullptr) {
    feedbackWarning(TAG, "Log response allocation failed: bytes=%u", static_cast<unsigned>(LOG_RESPONSE_SIZE));
    httpd_resp_set_status(request, "500 Internal Server Error");
    return httpd_resp_sendstr(request, "log buffer allocation failed\n");
  }
  copyFeedbackLog(body, LOG_RESPONSE_SIZE);

  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  const esp_err_t status = httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
  std::free(body);
  return status;
}

void registerUri(const char *uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t *)) {
  httpd_uri_t config = {};
  config.uri = uri;
  config.method = method;
  config.handler = handler;
  config.user_ctx = nullptr;

  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &config));
}
}

void startDeviceWebServer() {
  if (server != nullptr) {
    return;
  }

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
#if defined(GERNETIX_DIAGNOSTIC_MINIMAL_HTTP_SERVER)
  // Deliberately use the ESP-IDF defaults without GerNetiX routes, custom
  // stack sizing, core affinity or wildcard matching. This is a controlled
  // baseline for the S3 HTTP task itself.
  feedbackInfo(TAG, "Starting minimal HTTP diagnostic server with ESP-IDF defaults");
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  registerUri("/health", HTTP_GET, healthHandler);
  feedbackInfo(TAG, "Minimal HTTP diagnostic server started on port 80");
  return;
#else
  config.server_port = DEVICE_WEB_SERVER_PORT;
  config.ctrl_port = DEVICE_WEB_SERVER_CONTROL_PORT;
  // 20 KiB: Handler mit Provisioning-Payload, Statusdokument und MQTT-Start.
  config.stack_size = 20480;
  // WiFi and its event handlers are pinned to Core 0 on ESP32-S3.  Run the
  // device UI independently on Core 1 instead of letting the HTTP task race
  // the WiFi startup on the same core.
  config.core_id = 1;
  config.max_uri_handlers = 18;
  config.lru_purge_enable = true;
  config.uri_match_fn = httpd_uri_match_wildcard;

  feedbackInfo(TAG, "Starting device web server on Core 1");
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  feedbackInfo(TAG, "Device web server task started; registering routes");
  registerUri("/", HTTP_GET, rootHandler);
  registerUri("/project/status", HTTP_GET, projectStatusHandler);
  registerUri("/hotspot-detect.html", HTTP_GET, connectivityProbeHandler);
  registerUri("/library/test/success.html", HTTP_GET, connectivityProbeHandler);
  registerUri("/generate_204", HTTP_GET, connectivityProbeHandler);
  registerUri("/gen_204", HTTP_GET, connectivityProbeHandler);
  registerUri("/connecttest.txt", HTTP_GET, connectivityProbeHandler);
  registerUri("/ncsi.txt", HTTP_GET, connectivityProbeHandler);
  registerUri("/status", HTTP_GET, statusHandler);
  registerUri("/logs", HTTP_GET, logsHandler);
  registerUri("/wifi/scan", HTTP_GET, wifiScanHandler);
  registerUri("/wifi", HTTP_POST, wifiConnectHandler);
  registerUri("/provisioning", HTTP_POST, provisioningHandler);
  registerUri("/auth/challenge", HTTP_POST, challengeHandler);
  registerUri("/ota", HTTP_POST, otaHandler);
  registerUri("/*", HTTP_GET, captivePortalHandler);

  feedbackInfo(TAG, "Device web server started on port %u", DEVICE_WEB_SERVER_PORT);
#endif
}
