#pragma once

#include <cstdint>

constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr uint8_t STATUS_LED_PIN = 2;
constexpr uint32_t STATUS_INTERVAL_MS = 1000;

constexpr char GERNETIX_RUNTIME_NAME[] = "basissoftware/esp32";
constexpr char GERNETIX_FIRMWARE_BASIS[] = "gernetix-runtime-basissoftware";
// Erhöht sich bei jeder ausgelieferten Factory-Firmware. Die ESP-ROM-
// Chiprevision (z. B. v0.2) ist davon unabhängig und nicht veränderbar.
constexpr char GERNETIX_BASISSOFTWARE_VERSION[] = "0.4.0";
#if defined(GERNETIX_BASISSOFTWARE_PROFILE_MEDIUM)
constexpr char GERNETIX_BASISSOFTWARE_VARIANT[] = "medium";
#elif defined(GERNETIX_BASISSOFTWARE_PROFILE_LOW)
constexpr char GERNETIX_BASISSOFTWARE_VARIANT[] = "low";
#else
constexpr char GERNETIX_BASISSOFTWARE_VARIANT[] = "full";
#endif
constexpr const char *GERNETIX_RUNTIME_VERSION = GERNETIX_BASISSOFTWARE_VERSION;

constexpr char WIFI_SETUP_AP_SSID[] = "GerNetiX-Setup";
constexpr char WIFI_SETUP_AP_PASSWORD[] = "";
constexpr char WIFI_STATION_HOSTNAME[] = "gernetix-esp32";
constexpr uint8_t WIFI_SETUP_AP_CHANNEL = 6;
constexpr uint8_t WIFI_SETUP_AP_MAX_CONNECTIONS = 4;
#ifndef GERNETIX_ACCESS_POINT_IPV4_ADDRESS
#define GERNETIX_ACCESS_POINT_IPV4_ADDRESS "192.168.4.1"
#endif
#ifndef GERNETIX_ACCESS_POINT_SUBNET_MASK
#define GERNETIX_ACCESS_POINT_SUBNET_MASK "255.255.255.0"
#endif
#ifndef GERNETIX_ACCESS_POINT_DHCP_START
#define GERNETIX_ACCESS_POINT_DHCP_START "192.168.4.100"
#endif
#ifndef GERNETIX_ACCESS_POINT_DHCP_END
#define GERNETIX_ACCESS_POINT_DHCP_END "192.168.4.199"
#endif
constexpr char CAPTIVE_PORTAL_AP_IP[] = GERNETIX_ACCESS_POINT_IPV4_ADDRESS;
constexpr uint16_t CAPTIVE_PORTAL_DNS_PORT = 53;
constexpr uint16_t DEVICE_WEB_SERVER_PORT = 80;
constexpr uint16_t DEVICE_WEB_SERVER_CONTROL_PORT = 32768;
