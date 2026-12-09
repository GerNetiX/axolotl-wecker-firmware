#pragma once

#include <cstddef>

// TM-02: Schmale Telemetrie-Schnittstelle fuer Projektcode. Das Projekt meldet
// benannte Messwerte; die Basissoftware sendet sie periodisch auf dem
// GerNetiX-Telemetriekanal des Geraets (gernetix/devices/<id>/telemetry), sobald
// der Build eine Projekt-ID traegt (GERNETIX_PROJECT_ID) und die Telemetrie in
// der geschuetzten Projektkonfiguration aktiviert ist (GERNETIX_TELEMETRY_ENABLED).
// Broker, Topic und Geraeteidentitaet kommen aus dem Provisioning, nicht aus dem
// Projekt. Der Telemetry Server nimmt die Nachricht nur an, wenn das Geraet im
// Inventar fuer Projekt-MQTT freigegeben und diesem Projekt zugeordnet ist.
void projectTelemetryPublishMeasurement(const char *metricId, double value, const char *unit);

// Aus dem Runtime-Task aufgerufen: sendet hoechstens alle
// GERNETIX_TELEMETRY_INTERVAL_SECONDS einen Batch mit allen seit dem letzten
// Versand gemeldeten Messgroessen.
void projectTelemetryTick();

// Haengt "telemetry":{...} fuer das Status-JSON an (Zustand, Zaehler).
size_t writeProjectTelemetryStatusJson(char *target, size_t targetSize);
