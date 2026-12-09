#include "board_adapter.h"

#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdio>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <driver/gpio.h>
#include "board_i2c.h"
#include "es3c28p_panel.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {
constexpr int pin_mosi = 11;
constexpr int pin_miso = 13;
constexpr int pin_sclk = 12;
constexpr int pin_cs = 10;
constexpr int pin_dc = 46;
constexpr int pin_backlight = 45;
constexpr int pin_touch_reset = 18;
constexpr uint8_t touch_address = 0x38;

class Es3c28pDisplay : public lgfx::LGFX_Device {
  Es3c28pPanel panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM backlight_;

 public:
  Es3c28pDisplay() {
    auto busConfig = bus_.config();
    busConfig.spi_host = SPI2_HOST;
    busConfig.spi_mode = 0;
    busConfig.freq_write = 27000000;
    busConfig.freq_read = 16000000;
    busConfig.spi_3wire = false;
    busConfig.use_lock = true;
    busConfig.dma_channel = SPI_DMA_CH_AUTO;
    busConfig.pin_sclk = pin_sclk;
    busConfig.pin_mosi = pin_mosi;
    busConfig.pin_miso = pin_miso;
    busConfig.pin_dc = pin_dc;
    bus_.config(busConfig);
    panel_.setBus(&bus_);

    auto panelConfig = panel_.config();
    panelConfig.pin_cs = pin_cs;
    panelConfig.pin_rst = -1;
    panelConfig.pin_busy = -1;
    panelConfig.memory_width = BoardGeometry::nativeWidth;
    panelConfig.memory_height = BoardGeometry::nativeHeight;
    panelConfig.panel_width = BoardGeometry::nativeWidth;
    panelConfig.panel_height = BoardGeometry::nativeHeight;
    panelConfig.offset_x = 0;
    panelConfig.offset_y = 0;
    panelConfig.offset_rotation = Es3c28pPanel::nativeRotationOffset;
    panelConfig.readable = false;
    // This ES3C28P panel presents normal RGB565 values as their visual
    // negative unless display inversion is enabled. Calibrating it here keeps
    // BoardAdapter::red, ::yellow, etc. true to their names everywhere else.
    panelConfig.invert = true;
    panelConfig.rgb_order = false;
    panelConfig.dlen_16bit = false;
    panelConfig.bus_shared = true;
    panel_.config(panelConfig);

    auto lightConfig = backlight_.config();
    lightConfig.pin_bl = pin_backlight;
    lightConfig.invert = false;
    lightConfig.freq = 44100;
    lightConfig.pwm_channel = 7;
    backlight_.config(lightConfig);
    panel_.setLight(&backlight_);
    setPanel(&panel_);
  }
};

Es3c28pDisplay display;
lgfx::LGFX_Sprite frameBuffer(&display);
bool frameBufferReady = false;

}  // namespace

void BoardAdapter::begin() {
  gpio_config_t resetConfig = {};
  resetConfig.pin_bit_mask = 1ULL << pin_touch_reset;
  resetConfig.mode = GPIO_MODE_OUTPUT;
  gpio_config(&resetConfig);
  gpio_set_level(static_cast<gpio_num_t>(pin_touch_reset), 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(static_cast<gpio_num_t>(pin_touch_reset), 1);
  vTaskDelay(pdMS_TO_TICKS(120));

  if (!BoardI2c::begin()) return;

  display.init();
  display.setRotation(BoardGeometry::rotation);
  display.setBrightness(255);
#if defined(ESP_PLATFORM)
  bool keyboardGlyphs = true;
  for (uint16_t code : {0x00E4,0x00F6,0x00FC,0x00C4,0x00D6,0x00DC,0x00DF,0x20AC,0x00A7,0x00B0}) {
    lgfx::FontMetrics metrics{};
    keyboardGlyphs &= lgfx::fonts::efontJA_12.updateFontMetric(&metrics,code);
  }
  ESP_LOGI("game-display", "WiFi keyboard glyphs ready: %u",static_cast<unsigned>(keyboardGlyphs));
#endif
  // Render every frame in RAM first. Drawing each rectangle directly to the
  // LCD exposed intermediate frames and visibly flickered during gameplay.
  // WiFi/basis services can leave less than one 153,600-byte DMA block.
  // Sprites default to internal DMA RAM; explicitly prefer the board's PSRAM.
  const size_t largestDmaBlock = heap_caps_get_largest_free_block(MALLOC_CAP_DMA);
  frameBuffer.setPsram(true);
  frameBuffer.setColorDepth(16);
  frameBufferReady = frameBuffer.createSprite(width, height) != nullptr;
  if (frameBufferReady) {
    ESP_LOGI("game-display", "Buffered display ready: %u bytes, largest internal DMA block %u bytes, %ux%u rotation %u panel offset %u",
             static_cast<unsigned>(width * height * 2), static_cast<unsigned>(largestDmaBlock),
             static_cast<unsigned>(width), static_cast<unsigned>(height), static_cast<unsigned>(BoardGeometry::rotation),
             static_cast<unsigned>(Es3c28pPanel::nativeRotationOffset));
    frameBuffer.fillScreen(black);
    frameBuffer.pushSprite(0, 0);
  } else {
    ESP_LOGE("game-display", "Frame buffer allocation failed; direct drawing may flicker");
    display.fillScreen(black);
  }
}

TouchPoint BoardAdapter::readTouch() {
  // Read count and both coordinates in one transaction. Separate register
  // reads can combine different controller reports during finger movement.
  uint8_t report[5]{};
  if (!BoardI2c::readRegisters(touch_address, 0x02, report, sizeof(report))) return {false, 0, 0};
  const uint8_t contacts = report[0] & 0x0F;
  const uint8_t event = report[1] >> 6;
  if (contacts != 1 || (event != 0 && event != 2)) return {false, 0, 0};
  const int rawX = ((report[1] & 0x0F) << 8) | report[2];
  const int rawY = ((report[3] & 0x0F) << 8) | report[4];
  if (rawX >= BoardGeometry::nativeWidth || rawY >= BoardGeometry::nativeHeight) return {false, 0, 0};
  const auto point = BoardGeometry::fromRaw(rawX, rawY);
  return {true, point.x, point.y};
}

void BoardAdapter::clear(uint16_t color) {
  if (frameBufferReady) frameBuffer.fillScreen(color); else display.fillScreen(color);
}
void BoardAdapter::rectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (frameBufferReady) frameBuffer.fillRect(x, y, w, h, color); else display.fillRect(x, y, w, h, color);
}
void BoardAdapter::line(int16_t startX, int16_t startY, int16_t endX, int16_t endY, uint16_t color) {
  if (frameBufferReady) frameBuffer.drawLine(startX, startY, endX, endY, color); else display.drawLine(startX, startY, endX, endY, color);
}
void BoardAdapter::roundedRectangle(int16_t x, int16_t y, int16_t w, int16_t h, int16_t radius, uint16_t color) {
  if (frameBufferReady) frameBuffer.fillRoundRect(x, y, w, h, radius, color); else display.fillRoundRect(x, y, w, h, radius, color);
}
void BoardAdapter::circle(int16_t x, int16_t y, int16_t radius, uint16_t color) {
  if (frameBufferReady) frameBuffer.fillCircle(x, y, radius, color); else display.fillCircle(x, y, radius, color);
}
void BoardAdapter::text(const char* value, int16_t x, int16_t y, uint16_t color, uint8_t size) {
  auto& target = frameBufferReady ? static_cast<lgfx::LGFXBase&>(frameBuffer) : static_cast<lgfx::LGFXBase&>(display);
  target.setTextColor(color);
  target.setTextSize(size);
  target.drawString(value, x, y);
}
void BoardAdapter::unicodeText(const char* value, int16_t x, int16_t y, uint16_t color) {
  auto& target = frameBufferReady ? static_cast<lgfx::LGFXBase&>(frameBuffer) : static_cast<lgfx::LGFXBase&>(display);
  const auto* previous = target.getFont();
  target.setFont(&lgfx::fonts::efontJA_12);
  target.setTextColor(color); target.setTextSize(1); target.drawString(value, x, y);
  target.setFont(previous);
}
void BoardAdapter::present() { if (frameBufferReady && !backlightSleeping_) frameBuffer.pushSprite(0, 0); }
void BoardAdapter::setBrightness(uint8_t brightness) {
  requestedBrightness_ = brightness;
  display.setBrightness(backlightSleeping_ ? 0 : brightness);
}
void BoardAdapter::setBacklightSleeping(bool sleeping) {
  if (sleeping == backlightSleeping_) return;
  backlightSleeping_ = sleeping;
  display.setBrightness(sleeping ? 0 : requestedBrightness_);
  if (!sleeping) present();
}
void BoardAdapter::drawBatteryStatus(int16_t x, int16_t y) {
  if (!battery_.monitoring) return;
  const uint16_t color = battery_.voltageValid && battery_.percent <= 15 ? red : white;
  rectangle(x,y,24,12,color); rectangle(x+2,y+2,20,8,black); rectangle(x+24,y+4,2,4,color);
  if (battery_.voltageValid && battery_.percent) rectangle(x+3,y+3,18*battery_.percent/100,6,color);
  char label[12];
  if (battery_.voltageValid) std::snprintf(label,sizeof(label),"~%u%%",unsigned(battery_.percent));
  else std::snprintf(label,sizeof(label),"--%%");
  text(label,x+30,y+2,color,1);
  text(battery_.charge == BatteryCharge::charging ? "Laden" :
       battery_.charge == BatteryCharge::notCharging ? "Laden: aus" : "Laden ?",x,y+18,white,1);
}
void BoardAdapter::titleBar(uint16_t color) { rectangle(0, 0, width, 36, color); }
void BoardAdapter::menuCard(int16_t y, uint16_t color, bool selected) {
  rectangle(18, y, width - 36, 52, selected ? white : color);
  rectangle(24, y + 6, width - 48, 40, color);
}
