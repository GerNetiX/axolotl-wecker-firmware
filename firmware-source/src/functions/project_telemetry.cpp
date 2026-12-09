#include "basissoftware/project_telemetry.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

#include "basissoftware/feedback.h"
#include "basissoftware/mqtt_ota.h"
#include "basissoftware/project_dashboard.h"

// Die Werte kommen aus include/gernetix_basissoftware_configuration.h, den der
// Project Server pro Build erzeugt und per -include einbindet. Ein Build ohne
// diesen Header (lokale Entwicklung, Factory-Firmware) sendet keine Telemetrie.
#ifndef GERNETIX_TELEMETRY_ENABLED
#define GERNETIX_TELEMETRY_ENABLED 0
#endif
#ifndef GERNETIX_TELEMETRY_INTERVAL_SECONDS
#define GERNETIX_TELEMETRY_INTERVAL_SECONDS 60
#endif
#ifndef GERNETIX_PROJECT_ID
#define GERNETIX_PROJECT_ID ""
#endif

namespace {
constexpr const char *TAG = "projectTelemetry";
constexpr size_t METRIC_CAPACITY = 8;
constexpr size_t METRIC_ID_SIZE = 81;
constexpr size_t UNIT_SIZE = 25;
constexpr size_t PAYLOAD_SIZE = 1024;
constexpr int64_t INTERVAL_US = static_cast<int64_t>(GERNETIX_TELEMETRY_INTERVAL_SECONDS) * 1000 * 1000;

struct Metric {
  char id[METRIC_ID_SIZE];
  double value;
  char unit[UNIT_SIZE];
  bool pending;
};

portMUX_TYPE telemetryLock = portMUX_INITIALIZER_UNLOCKED;
Metric metrics[METRIC_CAPACITY] = {};
size_t metricCount = 0;
int64_t nextSendUs = 0;
unsigned sentBatches = 0;
unsigned failedBatches = 0;
unsigned droppedMetrics = 0;
// Nur aus dem Runtime-Task benutzt; bleibt statisch, weil dessen Stack klein ist.
char payload[PAYLOAD_SIZE] = {};

bool validMetricId(const char *metricId) {
  if (metricId == nullptr || metricId[0] == '\0') return false;
  size_t length = 0;
  for (const char *cursor = metricId; *cursor != '\0'; ++cursor, ++length) {
    const char c = *cursor;
    const bool lower = c >= 'a' && c <= 'z';
    const bool digit = c >= '0' && c <= '9';
    if (!(lower || digit || c == '_') || (length == 0 && !lower)) return false;
  }
  return length < METRIC_ID_SIZE;
}

void appendJsonString(char *target, size_t targetSize, size_t &written, const char *value) {
  for (const char *cursor = value; *cursor != '\0' && written + 2 < targetSize; ++cursor) {
    const unsigned char c = static_cast<unsigned char>(*cursor);
    if (c == '"' || c == '\\') target[written++] = '\\';
    target[written++] = (c < 0x20) ? ' ' : static_cast<char>(c);
  }
  target[written] = '\0';
}
}

void projectTelemetryPublishMeasurement(const char *metricId, double value, const char *unit) {
  if (!validMetricId(metricId) || !std::isfinite(value)) return;
  portENTER_CRITICAL(&telemetryLock);
  size_t index = metricCount;
  for (size_t i = 0; i < metricCount; ++i) {
    if (std::strcmp(metrics[i].id, metricId) == 0) { index = i; break; }
  }
  if (index == metricCount) {
    if (metricCount >= METRIC_CAPACITY) {
      droppedMetrics += 1;
      portEXIT_CRITICAL(&telemetryLock);
      return;
    }
    std::snprintf(metrics[index].id, sizeof(metrics[index].id), "%s", metricId);
    metricCount += 1;
  }
  metrics[index].value = value;
  std::snprintf(metrics[index].unit, sizeof(metrics[index].unit), "%s", unit == nullptr ? "" : unit);
  metrics[index].pending = true;
  portEXIT_CRITICAL(&telemetryLock);
  // Die erste Messgroesse bleibt zusaetzlich im lokalen Projekt-Dashboard sichtbar.
  if (index == 0) projectDashboardPublishMeasurement(static_cast<int>(std::lround(value)));
}

void projectTelemetryTick() {
#if GERNETIX_TELEMETRY_ENABLED
  static bool announced = false;
  if (!announced) {
    announced = true;
    feedbackInfo(TAG, "Project telemetry enabled for project %.63s every %d s", GERNETIX_PROJECT_ID, GERNETIX_TELEMETRY_INTERVAL_SECONDS);
  }
  if (GERNETIX_PROJECT_ID[0] == '\0') return;
  const int64_t now = esp_timer_get_time();
  if (now < nextSendUs) return;
  const char *deviceId = mqttDeviceId();
  if (deviceId == nullptr || deviceId[0] == '\0' || !mqttProjectTelemetryReady()) return;

  Metric batch[METRIC_CAPACITY] = {};
  size_t batchCount = 0;
  portENTER_CRITICAL(&telemetryLock);
  for (size_t i = 0; i < metricCount; ++i) {
    if (metrics[i].pending) batch[batchCount++] = metrics[i];
  }
  portEXIT_CRITICAL(&telemetryLock);
  if (batchCount == 0) return;
  nextSendUs = now + INTERVAL_US;

  size_t written = 0;
  written += std::snprintf(payload + written, sizeof(payload) - written, "{\"device_id\":\"");
  appendJsonString(payload, sizeof(payload), written, deviceId);
  written += std::snprintf(payload + written, sizeof(payload) - written, "\",\"project_id\":\"");
  appendJsonString(payload, sizeof(payload), written, GERNETIX_PROJECT_ID);
  written += std::snprintf(payload + written, sizeof(payload) - written, "\",\"measurements\":[");
  for (size_t i = 0; i < batchCount && written + 1 < sizeof(payload); ++i) {
    written += std::snprintf(payload + written, sizeof(payload) - written, "%s{\"metric\":\"%s\",\"value\":%.6g,\"unit\":\"",
                             i == 0 ? "" : ",", batch[i].id, batch[i].value);
    if (written >= sizeof(payload)) break;
    appendJsonString(payload, sizeof(payload), written, batch[i].unit);
    written += std::snprintf(payload + written, sizeof(payload) - written, "\"}");
  }
  if (written + 3 >= sizeof(payload)) {
    failedBatches += 1;
    feedbackWarning(TAG, "Telemetry payload too large; batch dropped");
    return;
  }
  written += std::snprintf(payload + written, sizeof(payload) - written, "]}");

  if (!publishMqttProjectTelemetry(payload, written)) {
    failedBatches += 1;
    return;
  }
  sentBatches += 1;
  portENTER_CRITICAL(&telemetryLock);
  for (size_t i = 0; i < metricCount; ++i) metrics[i].pending = false;
  portEXIT_CRITICAL(&telemetryLock);
#endif
}

size_t writeProjectTelemetryStatusJson(char *target, size_t targetSize) {
  if (target == nullptr || targetSize == 0) return 0;
  const int written = std::snprintf(
      target, targetSize,
      "\"telemetry\":{\"enabled\":%s,\"project_id\":\"%.63s\",\"interval_s\":%d,\"metrics\":%u,\"sent\":%u,\"failed\":%u,\"dropped\":%u}",
      GERNETIX_TELEMETRY_ENABLED ? "true" : "false", GERNETIX_PROJECT_ID, GERNETIX_TELEMETRY_INTERVAL_SECONDS,
      static_cast<unsigned>(metricCount), sentBatches, failedBatches, droppedMetrics);
  if (written < 0) return 0;
  return static_cast<size_t>(written) < targetSize ? static_cast<size_t>(written) : targetSize - 1;
}
