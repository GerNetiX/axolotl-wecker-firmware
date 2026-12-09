#include "basissoftware/mqtt_ota.h"

#include <cstdio>
#include <cstring>

#include "esp_crt_bundle.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "mqtt_client.h"

#include "basissoftware/config.h"
#include "basissoftware/feedback.h"
#include "basissoftware/ota_update.h"
#include "basissoftware/project_messages.h"
#include "basissoftware/provisioning_config.h"

#ifndef GERNETIX_PROJECT_MESSAGES_ENABLED
#define GERNETIX_PROJECT_MESSAGES_ENABLED 0
#endif

namespace {
constexpr const char *TAG = "mqttOta";
constexpr size_t MAX_OTA_MESSAGE = 2048;
// TLS, ECDSA validation and the OTA callback share the MQTT task stack.
// ESP-MQTT's 6 KiB default is too small for this authenticated deploy path and
// caused a reboot loop as soon as a retained OTA command was delivered.
constexpr int MQTT_TASK_STACK_SIZE = 12 * 1024;
// Lebenszeichen auf dem GerNetiX-Statuskanal (Basisstufe der Device-ACL): einmal
// direkt nach dem Verbinden, danach periodisch. Keine Projektdaten, kein Telemetrie-
// Topic -- das bleibt der ausdruecklich freigegebenen Projekt-Firmware vorbehalten.
constexpr uint32_t MQTT_HEARTBEAT_INTERVAL_MS = 60 * 1000;

esp_mqtt_client_handle_t client = nullptr;
char subscriptionTopic[160] = {};
// esp-mqtt kopiert Zertifikat- und Schluesselpuffer nicht, sondern merkt sich nur
// die Zeiger. Die Konfiguration muss den Client deshalb ueberleben; eine lokale
// Kopie auf dem Stack fuehrte zu MBEDTLS_ERR_X509_INVALID_FORMAT beim Verbinden.
ProvisioningConfig mqttProvisioningConfig = {};
char heartbeatTopic[192] = {};
char telemetryTopic[192] = {};
// Projekt-Nachrichtenkanal (Projektstufe der Device-ACL), nur bei aktiviertem Build.
char projectInboxTopic[192] = {};
char projectOutboxTopic[192] = {};
char heartbeatDeviceId[64] = {};
volatile bool mqttConnected = false;
int64_t lastHeartbeatAt = 0;
char messageBuffer[MAX_OTA_MESSAGE + 1] = {};
int messageLength = 0;
char mqttState[24] = "not_configured";
portMUX_TYPE stateMux = portMUX_INITIALIZER_UNLOCKED;

bool isPrivateIpv4MqttUrl(const char *url) {
  constexpr char PREFIX[] = "mqtt://";
  if (url == nullptr || std::strncmp(url, PREFIX, sizeof(PREFIX) - 1) != 0) return false;
  const char *host = url + sizeof(PREFIX) - 1;
  const char *hostEnd = std::strchr(host, ':');
  if (hostEnd == nullptr) hostEnd = host + std::strlen(host);
  if (hostEnd == host || std::strchr(hostEnd, '/') != nullptr) return false;
  if (*hostEnd == ':') {
    unsigned port = 0;
    int consumed = 0;
    if (std::sscanf(hostEnd + 1, "%u%n", &port, &consumed) != 1 || port == 0 || port > 65535 || hostEnd[1 + consumed] != '\0') return false;
  }
  unsigned a = 0, b = 0, c = 0, d = 0;
  int consumed = 0;
  if (std::sscanf(host, "%u.%u.%u.%u%n", &a, &b, &c, &d, &consumed) != 4 ||
      host + consumed != hostEnd || a > 255 || b > 255 || c > 255 || d > 255) return false;
  return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168);
}

void setState(const char *state) {
  portENTER_CRITICAL(&stateMux);
  std::snprintf(mqttState, sizeof(mqttState), "%s", state == nullptr ? "unknown" : state);
  portEXIT_CRITICAL(&stateMux);
}

bool topicEquals(const esp_mqtt_event_handle_t event, const char *expected) {
  const size_t expectedLength = std::strlen(expected);
  return expectedLength > 0 && event->topic != nullptr && event->topic_len == static_cast<int>(expectedLength) &&
      std::memcmp(event->topic, expected, expectedLength) == 0;
}

bool topicMatches(const esp_mqtt_event_handle_t event) {
  return topicEquals(event, subscriptionTopic);
}

// Eine Projektnachricht muss in einem Stueck ankommen und die feste Groesse einhalten;
// alles andere wird verworfen, ohne den OTA-Puffer zu beruehren.
void receiveProjectMessage(const esp_mqtt_event_handle_t event) {
  if (event->current_data_offset != 0 || event->total_data_len <= 0 ||
      event->data_len != event->total_data_len ||
      event->total_data_len > static_cast<int>(GERNETIX_PROJECT_MESSAGE_MAX_BYTES)) {
    feedbackWarning(TAG, "Rejected project message: framing or size invalid");
    return;
  }
  projectMessageEnqueue(event->data, static_cast<size_t>(event->data_len));
}

void receiveOtaMessage(const esp_mqtt_event_handle_t event) {
  if ((event->current_data_offset == 0 && !topicMatches(event)) ||
      event->total_data_len <= 0 || event->total_data_len > static_cast<int>(MAX_OTA_MESSAGE) ||
      event->current_data_offset < 0 || event->data_len < 0 ||
      event->current_data_offset + event->data_len > event->total_data_len) {
    feedbackWarning(TAG, "Rejected MQTT OTA message: topic or payload framing invalid");
    messageLength = 0;
    return;
  }
  if (event->current_data_offset == 0) {
    messageLength = event->total_data_len;
    std::memset(messageBuffer, 0, sizeof(messageBuffer));
  }
  if (messageLength != event->total_data_len) {
    messageLength = 0;
    return;
  }
  std::memcpy(messageBuffer + event->current_data_offset, event->data, event->data_len);
  if (event->current_data_offset + event->data_len != event->total_data_len) return;

  messageBuffer[messageLength] = '\0';
  const esp_err_t status = scheduleOtaUpdate(messageBuffer, static_cast<size_t>(messageLength));
  if (status == ESP_OK) {
    feedbackInfo(TAG, "Authenticated OTA deploy received via MQTT");
  } else {
    feedbackWarning(TAG, "MQTT OTA deploy rejected: %d", status);
  }
  messageLength = 0;
}

void mqttEventHandler(void *, esp_event_base_t, int32_t eventId, void *eventData) {
  const esp_mqtt_event_handle_t event = static_cast<esp_mqtt_event_handle_t>(eventData);
  switch (static_cast<esp_mqtt_event_id_t>(eventId)) {
    case MQTT_EVENT_CONNECTED: {
      const int messageId = esp_mqtt_client_subscribe(client, subscriptionTopic, 1);
      setState(messageId >= 0 ? "subscribing" : "subscribe_failed");
      feedbackInfo(TAG, "MQTT connected; subscribing to %s with QoS 1", subscriptionTopic);
#if GERNETIX_PROJECT_MESSAGES_ENABLED
      if (projectInboxTopic[0] != '\0') {
        if (esp_mqtt_client_subscribe(client, projectInboxTopic, 1) < 0) {
          feedbackWarning(TAG, "Project message inbox subscription failed");
        }
      }
#endif
      mqttConnected = true;
      publishMqttHeartbeat(true);
      break;
    }
    case MQTT_EVENT_SUBSCRIBED:
      setState("subscribed");
      feedbackInfo(TAG, "MQTT OTA subscription active");
      break;
    case MQTT_EVENT_DATA:
      if (event->current_data_offset == 0 && topicEquals(event, projectInboxTopic)) {
        receiveProjectMessage(event);
      } else {
        receiveOtaMessage(event);
      }
      break;
    case MQTT_EVENT_DISCONNECTED:
      mqttConnected = false;
      setState("disconnected");
      break;
    case MQTT_EVENT_ERROR:
      setState("error");
      feedbackWarning(TAG, "MQTT transport error");
      break;
    default:
      break;
  }
}
}

esp_err_t startMqttOtaSubscriber() {
  if (client != nullptr) return ESP_OK;
  mqttProvisioningConfig = loadProvisioningConfig();
  const ProvisioningConfig &config = mqttProvisioningConfig;
  if (!config.provisioned || config.deviceId[0] == '\0' || config.mqttBrokerUrl[0] == '\0') {
    setState("not_configured");
    return ESP_ERR_NOT_FOUND;
  }
  const bool secureBroker = std::strncmp(config.mqttBrokerUrl, "mqtts://", 8) == 0;
  if ((!secureBroker && !isPrivateIpv4MqttUrl(config.mqttBrokerUrl)) ||
      (secureBroker && (!config.hasDevicePrivateKey || !config.hasMqttClientCertificate))) {
    setState("invalid_config");
    return ESP_ERR_INVALID_ARG;
  }
  const int topicLength = std::snprintf(
      subscriptionTopic, sizeof(subscriptionTopic), "gernetix/devices/%s/ota", config.deviceId);
  if (topicLength <= 0 || static_cast<size_t>(topicLength) >= sizeof(subscriptionTopic)) {
    setState("invalid_config");
    return ESP_ERR_INVALID_ARG;
  }
  std::snprintf(heartbeatDeviceId, sizeof(heartbeatDeviceId), "%.63s", config.deviceId);
  const int heartbeatLength = std::snprintf(
      heartbeatTopic, sizeof(heartbeatTopic), "gernetix/devices/%s/status/heartbeat", config.deviceId);
  if (heartbeatLength <= 0 || static_cast<size_t>(heartbeatLength) >= sizeof(heartbeatTopic)) {
    setState("invalid_config");
    return ESP_ERR_INVALID_ARG;
  }
  const int telemetryLength = std::snprintf(
      telemetryTopic, sizeof(telemetryTopic), "gernetix/devices/%s/telemetry", config.deviceId);
  if (telemetryLength <= 0 || static_cast<size_t>(telemetryLength) >= sizeof(telemetryTopic)) {
    setState("invalid_config");
    return ESP_ERR_INVALID_ARG;
  }
#if GERNETIX_PROJECT_MESSAGES_ENABLED
  const int inboxLength = std::snprintf(
      projectInboxTopic, sizeof(projectInboxTopic), "gernetix/devices/%s/project/inbox", config.deviceId);
  const int outboxLength = std::snprintf(
      projectOutboxTopic, sizeof(projectOutboxTopic), "gernetix/devices/%s/project/outbox", config.deviceId);
  if (inboxLength <= 0 || static_cast<size_t>(inboxLength) >= sizeof(projectInboxTopic) ||
      outboxLength <= 0 || static_cast<size_t>(outboxLength) >= sizeof(projectOutboxTopic)) {
    setState("invalid_config");
    return ESP_ERR_INVALID_ARG;
  }
#endif

  esp_mqtt_client_config_t mqttConfig = {};
  mqttConfig.broker.address.uri = config.mqttBrokerUrl;
  if (secureBroker) {
    mqttConfig.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    mqttConfig.credentials.username = config.deviceId;
    mqttConfig.credentials.authentication.certificate = config.mqttClientCertificatePem;
    mqttConfig.credentials.authentication.key = config.devicePrivateKeyPem;
  }
  mqttConfig.credentials.client_id = config.deviceId;
  mqttConfig.session.keepalive = 60;
  mqttConfig.network.reconnect_timeout_ms = 5000;
  mqttConfig.task.stack_size = MQTT_TASK_STACK_SIZE;

  client = esp_mqtt_client_init(&mqttConfig);
  if (client == nullptr) {
    setState("init_failed");
    return ESP_ERR_NO_MEM;
  }
  esp_err_t status = esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, mqttEventHandler, nullptr);
  if (status == ESP_OK) status = esp_mqtt_client_start(client);
  if (status != ESP_OK) {
    esp_mqtt_client_destroy(client);
    client = nullptr;
    setState("start_failed");
    return status;
  }
  setState("connecting");
  feedbackInfo(TAG, "MQTT OTA client started for %s", config.deviceId);
  return ESP_OK;
}

size_t writeMqttOtaStatusJson(char *target, size_t targetSize) {
  if (target == nullptr || targetSize == 0) return 0;
  char state[sizeof(mqttState)] = {};
  portENTER_CRITICAL(&stateMux);
  std::snprintf(state, sizeof(state), "%s", mqttState);
  portEXIT_CRITICAL(&stateMux);
  const int written = std::snprintf(
      target, targetSize, "\"mqtt\":{\"state\":\"%s\",\"topic\":\"%s\"}", state, subscriptionTopic);
  if (written < 0) return 0;
  return static_cast<size_t>(written) < targetSize ? static_cast<size_t>(written) : targetSize - 1;
}

void publishMqttHeartbeat(bool force) {
  if (client == nullptr || !mqttConnected || heartbeatTopic[0] == '\0') return;
  const int64_t now = esp_timer_get_time() / 1000;
  if (!force && lastHeartbeatAt != 0 && now - lastHeartbeatAt < static_cast<int64_t>(MQTT_HEARTBEAT_INTERVAL_MS)) return;
  lastHeartbeatAt = now;
  char state[sizeof(mqttState)] = {};
  portENTER_CRITICAL(&stateMux);
  std::snprintf(state, sizeof(state), "%s", mqttState);
  portEXIT_CRITICAL(&stateMux);
  char payload[320] = {};
  const int payloadLength = std::snprintf(
      payload, sizeof(payload),
      "{\"device_id\":\"%s\",\"firmware\":\"%s\",\"variant\":\"%s\",\"uptime_s\":%lld,\"free_heap\":%u,\"mqtt\":\"%s\"}",
      heartbeatDeviceId, GERNETIX_BASISSOFTWARE_VERSION, GERNETIX_BASISSOFTWARE_VARIANT,
      static_cast<long long>(now / 1000), static_cast<unsigned>(esp_get_free_heap_size()), state);
  if (payloadLength <= 0 || static_cast<size_t>(payloadLength) >= sizeof(payload)) return;
  esp_mqtt_client_publish(client, heartbeatTopic, payload, payloadLength, 1, 0);
}

bool mqttProjectTelemetryReady() {
  return client != nullptr && mqttConnected && telemetryTopic[0] != '\0';
}

bool publishMqttProjectTelemetry(const char *payload, size_t length) {
  if (!mqttProjectTelemetryReady() || payload == nullptr || length == 0) return false;
  return esp_mqtt_client_publish(client, telemetryTopic, payload, static_cast<int>(length), 1, 0) >= 0;
}

const char *mqttDeviceId() {
  return heartbeatDeviceId;
}

bool mqttProjectMessagesReady() {
  return client != nullptr && mqttConnected && projectOutboxTopic[0] != '\0';
}

bool publishMqttProjectMessage(const char *payload, size_t length) {
  if (!mqttProjectMessagesReady() || payload == nullptr || length == 0 ||
      length > GERNETIX_PROJECT_MESSAGE_MAX_BYTES) {
    return false;
  }
  return esp_mqtt_client_publish(client, projectOutboxTopic, payload, static_cast<int>(length), 1, 0) >= 0;
}

void publishMqttOtaStatus(const char *state, const char *deployId, const char *error) {
  if (client == nullptr || subscriptionTopic[0] == '\0') return;
  char topic[192] = {};
  const ProvisioningConfig config = loadProvisioningConfig();
  if (config.deviceId[0] == '\0') return;
  const int topicLength = std::snprintf(topic, sizeof(topic), "gernetix/devices/%s/status/deployment", config.deviceId);
  if (topicLength <= 0 || static_cast<size_t>(topicLength) >= sizeof(topic)) return;
  char payload[384] = {};
  const int payloadLength = std::snprintf(
      payload, sizeof(payload),
      "{\"device_id\":\"%s\",\"deploy_id\":\"%s\",\"status\":\"%s\",\"error\":\"%s\"}",
      config.deviceId, deployId == nullptr ? "" : deployId, state == nullptr ? "unknown" : state,
      error == nullptr ? "" : error);
  if (payloadLength <= 0 || static_cast<size_t>(payloadLength) >= sizeof(payload)) return;
  esp_mqtt_client_publish(client, topic, payload, payloadLength, 1, 0);
}
