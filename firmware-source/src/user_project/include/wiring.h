#pragma once

#include <cstdint>

namespace Wiring {
// PCA9685 shares the ES3C28P display board's I2C0 bus at SDA 16 / SCL 15.
constexpr uint8_t pwmAddress = 0x40;

// Head button to GND, internal pull-up, active LOW.
constexpr int buttonPin = 14;

// SG90 signal; wag endpoints are 1200..1800 us around a 1500 us center.
constexpr int servoPin = 21;

constexpr int radarTx = 43;
constexpr int radarRx = 44;
constexpr int radarBaud = 115200;
}
