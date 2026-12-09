#include "alarm_tones.h"
#include <algorithm>


namespace {
struct Step { uint16_t frequency, durationMs; };
// Original short motifs and timbres inspired by a block world; no game recordings.
constexpr Step blocks[] = {{392, 140}, {494, 140}, {587, 180}, {784, 220}};
constexpr Step xp[] = {{659, 65}, {784, 65}, {988, 65}, {1175, 85}, {1568, 180}};
constexpr Step crystals[] = {{880, 200}, {1175, 200}, {1319, 280}};
constexpr Step circuit[] = {{330, 80}, {0, 45}, {330, 80}, {0, 45}, {494, 110}, {659, 200}};
constexpr Step morning[] = {{262, 180}, {330, 180}, {392, 180}, {523, 280}};
constexpr Step bells[] = {{784, 180}, {659, 180}, {880, 220}, {1047, 320}};
constexpr Step waves[] = {{392, 260}, {523, 300}, {440, 260}, {587, 360}};
constexpr Step birds[] = {{1047, 100}, {1319, 130}, {1175, 110}, {1568, 250}, {1319, 300}};
struct Sequence { const Step* steps; size_t count; };
Sequence sequence(AlarmTone tone) {
  switch (tone) {
    case AlarmTone::noteBlock: return {blocks, 4};
    case AlarmTone::experience: return {xp, 5};
    case AlarmTone::amethyst: return {crystals, 3};
    case AlarmTone::redstone: return {circuit, 6};
    case AlarmTone::sunrise: return {morning, 4};
    case AlarmTone::glockenspiel: return {bells, 4};
    case AlarmTone::softWaves: return {waves, 4};
    case AlarmTone::birdsong: return {birds, 5};
  }
  return {nullptr, 0};
}
}

const char* AlarmTones::name(AlarmTone tone) {
  switch (tone) {
    case AlarmTone::noteBlock: return "Notenblock";
    case AlarmTone::experience: return "Erfahrung";
    case AlarmTone::amethyst: return "Amethyst";
    case AlarmTone::redstone: return "Redstone";
    case AlarmTone::sunrise: return "Sonnenaufgang";
    case AlarmTone::glockenspiel: return "Glockenspiel";
    case AlarmTone::softWaves: return "Sanfte Wellen";
    case AlarmTone::birdsong: return "Vogelmorgen";
  }
  return "Ungueltig";
}

uint32_t AlarmTones::frameCount(AlarmTone tone) {
  uint32_t total = 0;
  const auto melody = sequence(tone);
  for (size_t i = 0; i < melody.count; ++i) total += sampleRate * melody.steps[i].durationMs / 1000;
  return total;
}

int16_t AlarmTones::blockSample(uint16_t frequency, uint32_t frame, uint8_t volumePercent) {
  if (!frequency || frequency > sampleRate/2) return 0;
  const auto halfPeriod = sampleRate/(frequency*2);
  const int16_t amplitude = int32_t(pcmAmplitude)*std::min<unsigned>(volumePercent,100)/100;
  return (frame/halfPeriod)&1 ? amplitude : -amplitude;
}
int16_t AlarmTones::sample(AlarmTone tone, uint32_t frame, uint8_t volumePercent) {
  const auto melody = sequence(tone);
  for (size_t i=0;i<melody.count;++i) {
    const auto step = melody.steps[i];
    const uint32_t frames = sampleRate*step.durationMs/1000;
    if (frame>=frames) { frame-=frames; continue; }
    const uint32_t attackFrames = sampleRate*((tone==AlarmTone::sunrise || tone==AlarmTone::softWaves || tone==AlarmTone::birdsong) ? 30 : 4)/1000;
    const uint32_t releaseFrames = sampleRate*12/1000;
    const auto attack = std::min<uint32_t>(frame,attackFrames);
    const auto release = std::min<uint32_t>(frames-1-frame,releaseFrames);
    const int64_t voice = blockSample(step.frequency,frame,volumePercent);
    // Same full-bodied game voice, with short click-free note edges.
    return voice*attack*release/(attackFrames*releaseFrames);
  }
  return 0;
}
bool AlarmTones::render(AlarmTone tone, int16_t* pcm, size_t capacity,
                        bool (*keepGoing)(void*), void* context) {
  const auto frames = frameCount(tone);
  if (!pcm || !frames || capacity<frames) return false;
  for(uint32_t i=0;i<frames;++i) {
    if ((i%256)==0 && keepGoing && !keepGoing(context)) return false;
    pcm[i] = sample(tone,i,100);
  }
  return !keepGoing || keepGoing(context);
}
