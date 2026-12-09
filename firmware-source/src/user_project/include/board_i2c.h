#pragma once
#include <cstddef>
#include <cstdint>

// Touch and codec share one bus, owned by the project's single hardware task.
namespace BoardI2c {
bool begin();
bool write(uint8_t address, const uint8_t* bytes, size_t size);
bool readRegisters(uint8_t address, uint8_t reg, uint8_t* values, size_t size);
bool readRegister(uint8_t address, uint8_t reg, uint8_t& value);
}
