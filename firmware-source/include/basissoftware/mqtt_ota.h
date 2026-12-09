#pragma once

#include <cstddef>

#include "esp_err.h"

// Starts one MQTT client for device-specific OTA notifications. Calling the
// function again is harmless. A missing broker configuration disables MQTT.
esp_err_t startMqttOtaSubscriber();

// Appends one JSON member: "mqtt":{"state":"...","topic":"..."}
size_t writeMqttOtaStatusJson(char *target, size_t targetSize);
void publishMqttOtaStatus(const char *state, const char *deployId, const char *error);
// Lebenszeichen auf gernetix/devices/<id>/status/heartbeat: sofort nach dem
// Verbinden (force) und danach alle 60 s aus dem Runtime-Task.
void publishMqttHeartbeat(bool force = false);
// TM-02: Projekt-Telemetrie auf gernetix/devices/<id>/telemetry (Projektstufe der
// Device-ACL). Liefert false, solange der Client nicht verbunden ist oder der
// Broker die Nachricht nicht annimmt.
bool mqttProjectTelemetryReady();
bool publishMqttProjectTelemetry(const char *payload, size_t length);
// Provisionierte Device-ID des MQTT-Clients, leer ohne Konfiguration.
const char *mqttDeviceId();
// Projekt-Nachrichtenkanal auf gernetix/devices/<id>/project/outbox (Projektstufe
// der Device-ACL). Nur bei GERNETIX_PROJECT_MESSAGES_ENABLED=1 konfiguriert.
bool mqttProjectMessagesReady();
bool publishMqttProjectMessage(const char *payload, size_t length);
