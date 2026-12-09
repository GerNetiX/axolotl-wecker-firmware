#include "board_i2c.h"
#if __has_include(<driver/i2c_master.h>)
#include <driver/i2c_master.h>

namespace {
i2c_master_bus_handle_t bus = nullptr;
i2c_master_dev_handle_t touch = nullptr, codec = nullptr;
i2c_master_dev_handle_t device(uint8_t address) {
  if (!BoardI2c::begin()) return nullptr;
  if (address != 0x38 && address != 0x18) return nullptr;
  auto& handle = address == 0x38 ? touch : codec;
  if (handle != nullptr) return handle;
  i2c_device_config_t config{};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address = address;
  config.scl_speed_hz = 400000;
  if (i2c_master_bus_add_device(bus, &config, &handle) != ESP_OK) handle = nullptr;
  return handle;
}
}

bool BoardI2c::begin() {
  if (bus != nullptr) return true;
  i2c_master_bus_config_t config{};
  config.i2c_port = I2C_NUM_0;
  config.sda_io_num = static_cast<gpio_num_t>(16);
  config.scl_io_num = static_cast<gpio_num_t>(15);
  config.clk_source = I2C_CLK_SRC_DEFAULT;
  config.glitch_ignore_cnt = 7;
  config.flags.enable_internal_pullup = true;
  if (i2c_new_master_bus(&config, &bus) != ESP_OK) { bus = nullptr; return false; }
  return true;
}
bool BoardI2c::write(uint8_t address, const uint8_t* bytes, size_t size) {
  const auto handle = device(address);
  return handle != nullptr && i2c_master_transmit(handle, bytes, size, 50) == ESP_OK;
}
bool BoardI2c::readRegisters(uint8_t address, uint8_t reg, uint8_t* values, size_t size) {
  if (values == nullptr || size == 0) return false;
  const auto handle = device(address);
  return handle != nullptr && i2c_master_transmit_receive(handle, &reg, 1, values, size, 50) == ESP_OK;
}
bool BoardI2c::readRegister(uint8_t address, uint8_t reg, uint8_t& value) {
  return readRegisters(address, reg, &value, 1);
}
#else
#include <driver/i2c.h>
#include <freertos/FreeRTOS.h>
namespace { bool initialized = false; }
bool BoardI2c::begin() {
  if (initialized) return true;
  i2c_config_t config{};
  config.mode = I2C_MODE_MASTER;
  config.sda_io_num = static_cast<gpio_num_t>(16);
  config.scl_io_num = static_cast<gpio_num_t>(15);
  config.sda_pullup_en = GPIO_PULLUP_ENABLE;
  config.scl_pullup_en = GPIO_PULLUP_ENABLE;
  config.master.clk_speed = 400000;
  if (i2c_param_config(I2C_NUM_0, &config) != ESP_OK) return false;
  initialized = i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0) == ESP_OK;
  return initialized;
}
bool BoardI2c::write(uint8_t address, const uint8_t* bytes, size_t size) {
  return begin() && i2c_master_write_to_device(I2C_NUM_0, address, bytes, size, pdMS_TO_TICKS(50)) == ESP_OK;
}
bool BoardI2c::readRegisters(uint8_t address, uint8_t reg, uint8_t* values, size_t size) {
  return values != nullptr && size != 0 && begin() &&
      i2c_master_write_read_device(I2C_NUM_0, address, &reg, 1, values, size, pdMS_TO_TICKS(50)) == ESP_OK;
}
bool BoardI2c::readRegister(uint8_t address, uint8_t reg, uint8_t& value) {
  return readRegisters(address, reg, &value, 1);
}
#endif
