#pragma once
#include <cstddef>
#include <cstdint>

// Stable persisted IDs. Keep existing values when adding sounds.
enum class AlarmTone : uint8_t { noteBlock = 0, experience = 1, amethyst = 2, redstone = 3, sunrise = 4, glockenspiel = 5, softWaves = 6, birdsong = 7 };
namespace AlarmTones {
constexpr size_t count = 8;
constexpr uint32_t sampleRate = 44100;
constexpr int16_t pcmAmplitude = 24000;
int16_t blockSample(uint16_t frequency, uint32_t frame, uint8_t volumePercent);
constexpr bool valid(AlarmTone tone) { return static_cast<uint8_t>(tone) < count; }
const char* name(AlarmTone tone);
uint32_t frameCount(AlarmTone tone);
// Hardware-free PCM source shared by the ES8311 driver and laptop previews.
int16_t sample(AlarmTone tone, uint32_t frame, uint8_t volumePercent);
// Render at full scale before starting DMA. Callback allows interrupting preparation.
bool render(AlarmTone tone, int16_t* pcm, size_t capacity,
            bool (*keepGoing)(void*) = nullptr, void* context = nullptr);
}
