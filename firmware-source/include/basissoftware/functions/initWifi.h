#pragma once

#include "basissoftware/wifi_manager.h"

void initWifi();
// Zuletzt erhaltene Station-IPv4 als Text, leer solange nicht verbunden.
const char *wifiStationIpv4();
