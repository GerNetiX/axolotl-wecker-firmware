#include "sound_driver.h"

#include <algorithm>
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include <driver/gpio.h>
#include "board_i2c.h"
#if __has_include(<driver/i2s_std.h>)
#include <driver/i2s_std.h>
#define GERNETIX_STANDARD_I2S 1
#else
#include <driver/i2s.h>
#define GERNETIX_STANDARD_I2S 0
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {
constexpr uint32_t sampleRate = 44100;
constexpr int audioEnablePin = 1;
constexpr int i2sMclkPin = 4;
constexpr int i2sBclkPin = 5;
constexpr int i2sDataPin = 8;
constexpr int i2sLrclkPin = 7;
constexpr uint8_t codecAddress = 0x18;
constexpr size_t framesPerBuffer = 96;
// One 320x240 RGB565 frame takes at least 45.5 ms at the board's 27-MHz SPI.
// Keep >120 ms of usable DMA reserve for display transfers plus UI/synthesis.
// The driver retains one descriptor, so four buffers provided only ~35 ms.
constexpr unsigned dmaBuffers = 12;
constexpr unsigned dmaFrames = 512;
#if GERNETIX_STANDARD_I2S
i2s_chan_handle_t audioChannel = nullptr;
i2s_chan_handle_t microphoneChannel = nullptr;
#else
constexpr i2s_port_t audioPort = I2S_NUM_0;
#endif

int16_t* alarmPcm = nullptr;
size_t alarmCapacity = 0;
void releaseAudio() {
  if (alarmPcm) { heap_caps_free(alarmPcm); alarmPcm = nullptr; alarmCapacity = 0; }
#if GERNETIX_STANDARD_I2S
  if (microphoneChannel != nullptr) {
    i2s_channel_disable(microphoneChannel); i2s_del_channel(microphoneChannel);
    microphoneChannel = nullptr;
  }
  if (audioChannel != nullptr) {
    i2s_channel_disable(audioChannel);
    i2s_del_channel(audioChannel);
    audioChannel = nullptr;
  }
#else
  i2s_driver_uninstall(audioPort);
#endif
}

constexpr SoundDriver::Note startNotes[] = {{523, 55}, {659, 55}, {784, 80}};
constexpr SoundDriver::Note moveNotes[] = {{520, 18}};
constexpr SoundDriver::Note collectNotes[] = {{880, 42}, {1320, 55}};
constexpr SoundDriver::Note hitNotes[] = {{180, 85}};
constexpr SoundDriver::Note brickNotes[] = {{1080, 24}};
constexpr SoundDriver::Note paddleNotes[] = {{620, 18}};
constexpr SoundDriver::Note lifeLostNotes[] = {{260, 90}, {190, 110}};
constexpr SoundDriver::Note gameOverNotes[] = {{220, 130}, {165, 180}};

struct SoundSequence { const SoundDriver::Note* notes; uint8_t count; };

SoundSequence sequenceFor(SoundEffect effect) {
  switch (effect) {
    case SoundEffect::gameStart: return {startNotes, 3};
    case SoundEffect::move: return {moveNotes, 1};
    case SoundEffect::collect: return {collectNotes, 2};
    case SoundEffect::hit: return {hitNotes, 1};
    case SoundEffect::brick: return {brickNotes, 1};
    case SoundEffect::paddle: return {paddleNotes, 1};
    case SoundEffect::lifeLost: return {lifeLostNotes, 2};
    case SoundEffect::gameOver: return {gameOverNotes, 2};
  }
  return {nullptr, 0};
}
}  // namespace

bool SoundDriver::writeCodecRegister(uint8_t reg, uint8_t value) {
  const uint8_t payload[] = {reg, value};
  return BoardI2c::write(codecAddress, payload, sizeof(payload));
}

void SoundDriver::begin(bool microphone) {
  if (ready_) return;
  gpio_config_t enableConfig = {};
  enableConfig.pin_bit_mask = 1ULL << audioEnablePin;
  enableConfig.mode = GPIO_MODE_OUTPUT;
  gpio_config(&enableConfig);
  gpio_set_level(static_cast<gpio_num_t>(audioEnablePin), 0);
  vTaskDelay(pdMS_TO_TICKS(20));

#if GERNETIX_STANDARD_I2S
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.dma_desc_num = dmaBuffers;
  channel.dma_frame_num = dmaFrames;
  channel.auto_clear = true;
  if (i2s_new_channel(&channel, &audioChannel, microphone ? &microphoneChannel : nullptr) != ESP_OK) {
    // A missing RX resource must never take away the existing alarm output.
    audioChannel=nullptr; microphoneChannel=nullptr;
    if (!microphone || i2s_new_channel(&channel,&audioChannel,nullptr)!=ESP_OK) return;
  }
  i2s_std_config_t standard = {};
  standard.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sampleRate);
  standard.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  standard.gpio_cfg.mclk = static_cast<gpio_num_t>(i2sMclkPin);
  standard.gpio_cfg.bclk = static_cast<gpio_num_t>(i2sBclkPin);
  standard.gpio_cfg.ws = static_cast<gpio_num_t>(i2sLrclkPin);
  standard.gpio_cfg.dout = static_cast<gpio_num_t>(i2sDataPin);
  standard.gpio_cfg.din = microphoneChannel ? static_cast<gpio_num_t>(6) : I2S_GPIO_UNUSED;
  if (i2s_channel_init_std_mode(audioChannel, &standard) != ESP_OK || i2s_channel_enable(audioChannel) != ESP_OK) {
    releaseAudio();
    return;
  }
  if (microphoneChannel &&
      (i2s_channel_init_std_mode(microphoneChannel,&standard)!=ESP_OK ||
       i2s_channel_enable(microphoneChannel)!=ESP_OK)) {
    i2s_channel_disable(microphoneChannel); i2s_del_channel(microphoneChannel);
    microphoneChannel=nullptr;
  }
#else
  (void)microphone;
  i2s_config_t driverConfig = {};
  driverConfig.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
  driverConfig.sample_rate = sampleRate;
  driverConfig.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  driverConfig.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  driverConfig.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  driverConfig.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  driverConfig.dma_buf_count = dmaBuffers;
  driverConfig.dma_buf_len = dmaFrames;
  driverConfig.use_apll = false;
  driverConfig.tx_desc_auto_clear = true;
  driverConfig.fixed_mclk = 0;
  driverConfig.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  driverConfig.bits_per_chan = I2S_BITS_PER_CHAN_DEFAULT;
  if (i2s_driver_install(audioPort, &driverConfig, 0, nullptr) != ESP_OK) return;

  i2s_pin_config_t pinConfig = {};
  pinConfig.mck_io_num = i2sMclkPin;
  pinConfig.bck_io_num = i2sBclkPin;
  pinConfig.ws_io_num = i2sLrclkPin;
  pinConfig.data_out_num = i2sDataPin;
  pinConfig.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(audioPort, &pinConfig) != ESP_OK) {
    i2s_driver_uninstall(audioPort);
    return;
  }

#endif

  // Vollständige ES8311-Initialisierung aus dem funktionierenden
  // ES3C28P-Referenzprojekt. Der Codec erwartet MCLK, Philips-I2S und
  // anschließend den aktivierten DAC-Pfad.
  bool codecReady =
      writeCodecRegister(0x01, 0x30) && writeCodecRegister(0x02, 0x00) &&
      writeCodecRegister(0x03, 0x10) && writeCodecRegister(0x16, 0x24) &&
      writeCodecRegister(0x04, 0x10) && writeCodecRegister(0x05, 0x00) &&
      writeCodecRegister(0x0B, 0x00) && writeCodecRegister(0x0C, 0x00) &&
      writeCodecRegister(0x10, 0x1F) && writeCodecRegister(0x11, 0x7F) &&
      writeCodecRegister(0x00, 0x80);
  vTaskDelay(pdMS_TO_TICKS(10));
  codecReady = codecReady &&
      writeCodecRegister(0x01, 0x3F) && writeCodecRegister(0x02, 0x00) &&
      writeCodecRegister(0x05, 0x00) && writeCodecRegister(0x03, 0x10) &&
      writeCodecRegister(0x04, 0x10) && writeCodecRegister(0x06, 0x03) &&
      writeCodecRegister(0x07, 0x00) && writeCodecRegister(0x08, 0xFF) &&
      writeCodecRegister(0x09, 0x0C) && writeCodecRegister(0x0A, 0x4C) &&
      writeCodecRegister(0x13, 0x10) && writeCodecRegister(0x1B, 0x0A) &&
      writeCodecRegister(0x1C, 0x6A) && writeCodecRegister(0x17, 0xBF) &&
      writeCodecRegister(0x0E, 0x02) && writeCodecRegister(0x12, 0x00) &&
      writeCodecRegister(0x14, 0x1A) && writeCodecRegister(0x0D, 0x01) &&
      writeCodecRegister(0x15, 0x40) && writeCodecRegister(0x31, 0x00) &&
      writeCodecRegister(0x32, 0xBF) && writeCodecRegister(0x37, 0x48) &&
      writeCodecRegister(0x45, 0x00) && writeCodecRegister(0x44, 0x50);
#if GERNETIX_STANDARD_I2S
  // ES8311 SDPOUT: Philips 16-bit, ADC output unmuted; DAC remains unchanged.
  if (codecReady && microphoneChannel) {
    if (writeCodecRegister(0x0A,0x0C)) microphoneReady_=true;
    else {
      i2s_channel_disable(microphoneChannel); i2s_del_channel(microphoneChannel);
      microphoneChannel=nullptr;
    }
  }
#endif
  if (!codecReady) {
    releaseAudio();
    return;
  }
  for (unsigned i=0;i<AlarmTones::count;++i)
    alarmCapacity = std::max<size_t>(alarmCapacity,AlarmTones::frameCount(static_cast<AlarmTone>(i)));
  alarmPcm = static_cast<int16_t*>(heap_caps_malloc(alarmCapacity*sizeof(int16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if (!alarmPcm) { ESP_LOGE("game-audio", "Alarm PCM allocation failed"); releaseAudio(); return; }
  cachedTone_ = static_cast<AlarmTone>(255);
  ESP_LOGI("game-audio", "Alarm PCM cache ready: %u bytes in PSRAM",unsigned(alarmCapacity*sizeof(int16_t)));
  ready_ = true;
  const unsigned stack=microphoneReady_ ? 6144 : 4096;
  if (background_ && xTaskCreate(audioTask, "game-audio", stack, this, 3, nullptr) != pdPASS) {
    ready_ = false; releaseAudio();
    ESP_LOGE("game-audio", "Shared audio worker could not start");
  } else if (background_) ESP_LOGI("game-audio", "Shared audio worker ready: stack %u, priority 3; one PCM writer, global volume; microphone %u",stack,unsigned(microphoneReady_.load()));
}

void SoundDriver::post(uint8_t code) {
  // Only the UI publishes requests; the audio worker reads them atomically.
  command_.store(((command_.load() + 0x100u) & 0xffffff00u) | code);
}
void SoundDriver::play(SoundEffect effect) {
  if (ready_ && static_cast<unsigned>(effect) <= static_cast<unsigned>(SoundEffect::gameOver))
    post(0x10 | static_cast<uint8_t>(effect));
}
void SoundDriver::setVolumePercent(uint8_t percent) {
  volumePercent_.store(percent > 100 ? 100 : percent);
}
void SoundDriver::playAlarmTone(AlarmTone tone) {
  if (!ready_ || !AlarmTones::valid(tone)) return;
  const uint8_t code = 0x80 | static_cast<uint8_t>(tone);
  // A periodic alarm request must not continually cancel slow first preparation.
  if (alarmTonePlaying() && (command_.load() & 0xff)==code) return;
  post(code);
}
void SoundDriver::stopAlarmTone() {
  if (command_.load() & 0x80) post(0);
}
bool SoundDriver::writePcm(const int16_t* samples, size_t frames) {
  const size_t bytes = frames * 2 * sizeof(int16_t);
  size_t sent = 0;
  while (sent < bytes) {
    size_t written = 0;
    const auto* data = reinterpret_cast<const uint8_t*>(samples) + sent;
#if GERNETIX_STANDARD_I2S
    const esp_err_t result = i2s_channel_write(audioChannel, data, bytes-sent, &written, 1000);
#else
    const esp_err_t result = i2s_write(audioPort, data, bytes-sent, &written, pdMS_TO_TICKS(1000));
#endif
    if ((result != ESP_OK && result != ESP_ERR_TIMEOUT) || written == 0 || written > bytes-sent) {
      ready_ = false; releaseAudio(); return false;
    }
    sent += written;
  }
  return true;
}
bool SoundDriver::prepareTone(AlarmTone tone, uint32_t request) {
  if (cachedTone_ == tone) return true;
  cachedTone_ = static_cast<AlarmTone>(255);
  struct Context { SoundDriver* driver; uint32_t request; unsigned checks = 0; } context{this,request};
  const auto active = [](void* value) {
    auto& ctx = *static_cast<Context*>(value);
    if (ctx.driver->background_ && (++ctx.checks % 16)==0) vTaskDelay(1);
    return ctx.driver->command_.load() == ctx.request;
  };
  const auto started = esp_timer_get_time();
  if (!AlarmTones::render(tone,alarmPcm,alarmCapacity,active,&context)) return false;
  cachedTone_ = tone;
  ESP_LOGI("game-audio", "Alarm PCM prepared: tone %u, frames %u, preparation %llu us; playback from cache",
           unsigned(tone),unsigned(AlarmTones::frameCount(tone)),
           static_cast<unsigned long long>(esp_timer_get_time()-started));
  return true;
}
bool SoundDriver::serviceAudio() {
  if (!ready_) return false;
  const auto request = command_.load();
  if (request != current_) { current_ = request; frame_ = 0; }
  if (request == completed_.load()) return false;
  const uint8_t code = request & 0xff;
  if (!code) { completed_.store(request); return false; }
  const bool alarm = (code & 0x80) != 0;
  const auto tone = static_cast<AlarmTone>(code & 0x0f);
  const auto effect = sequenceFor(static_cast<SoundEffect>(code & 0x0f));
  uint32_t total = alarm ? AlarmTones::frameCount(tone) : 0;
  if (!alarm) for (unsigned i=0;i<effect.count;++i) total += sampleRate*effect.notes[i].durationMs/1000;
  if (alarm && !prepareTone(tone,request)) return false;
  if (frame_ >= total) { completed_.store(request); return false; }
  const size_t frames = std::min<size_t>(framesPerBuffer,total-frame_);
  int16_t samples[framesPerBuffer*2];
  const auto level = volumePercent();
  for (size_t i=0;i<frames;++i,++frame_) {
    int16_t pcm = 0;
    if (alarm) pcm = int32_t(alarmPcm[frame_])*level/100;
    else {
      uint32_t position = frame_;
      for (unsigned n=0;n<effect.count;++n) {
        const auto note = effect.notes[n];
        const auto length = sampleRate*note.durationMs/1000;
        if (position >= length) { position -= length; continue; }
        if (note.frequency) {
          pcm = AlarmTones::blockSample(note.frequency,position,level);
        }
        break;
      }
    }
    samples[i*2] = samples[i*2+1] = pcm;
  }
  // Effects, preview and alarms all use this same proven blocking writer.
  // Only the audio worker waits for DMA; display and touch never wait here.
  return writePcm(samples,frames);
}
void SoundDriver::audioTask(void* context) {
  auto& driver = *static_cast<SoundDriver*>(context);
  driver.prepareTone(AlarmTone::noteBlock,driver.command_.load()); // Silent warm-up.
  while (true) {
    const bool playing=driver.serviceAudio();
    driver.serviceMicrophone();
    if (!playing) vTaskDelay(std::max<TickType_t>(1,pdMS_TO_TICKS(2)));
  }
}
void SoundDriver::serviceMicrophone() {
#if GERNETIX_STANDARD_I2S
  if (!ready_ || !microphoneReady_ || !microphoneChannel) return;
  int16_t stereo[882]; size_t bytes=0;
  const auto result=i2s_channel_read(microphoneChannel,stereo,sizeof(stereo),&bytes,0);
  if ((result!=ESP_OK && result!=ESP_ERR_TIMEOUT) || bytes>sizeof(stereo) || bytes%4) {
    microphoneReady_=false;
    ESP_LOGE("game-audio","Microphone read failed; playback remains active");
    return;
  }
  if (!bytes) return;
  const size_t frames=bytes/4;
  for (size_t i=0;i<frames;++i) stereo[i]=stereo[i*2];
  const uint64_t now=static_cast<uint64_t>(esp_timer_get_time()/1000);
  const bool active=command_.load()!=completed_.load();
  if (active) speakerQuietUntilMs_=now+400;
  if (clapDetector_.process(stereo,frames,now,active || now<speakerQuietUntilMs_)) clap_=true;
#endif
}
void SoundDriver::tick() { if (!background_) { serviceAudio(); serviceMicrophone(); } }
