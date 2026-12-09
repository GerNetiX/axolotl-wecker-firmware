#pragma once
#include <cstdint>
namespace LedModes {
inline constexpr const char* colors[]={"Regenbogen","Sanftes Rosa","Aus","Sanftes Blau","Mint","Warmweiss","Meereswellen","Korallenriff","Nordlicht","Sonnenuntergang","Pastellwechsel","Gluehwuermchen"};
inline constexpr const char* styles[]={"Gleichmaessig","Pulsieren","Langsam blinken","Oben nach unten","Nacheinander an/aus","Welle auf und ab"};
inline constexpr unsigned colorCount=12,styleCount=6;
// Preserve persisted numeric IDs while presenting Aus last in the carousel.
constexpr uint8_t nextColor(uint8_t value,int direction) {
  constexpr uint8_t order[]={0,1,3,4,5,6,7,8,9,10,11,2};
  for(int i=0;i<12;++i)if(order[i]==value)return order[(i+direction+12)%12];
  return 0;
}
inline constexpr uint8_t defaultTempo=50;

constexpr unsigned rowDurationMs(unsigned tempo) {
  return tempo <= 50 ? 2000 - 20 * tempo : 1000 - 15 * (tempo - 50);
}

// Track position in the three-row cycle while changing its rate.
class RowPulse {
 public:
  unsigned advance(uint64_t elapsedMs, unsigned tempo, unsigned cycleRows=3) {
    const unsigned cycle=cycleRows==4 ? 4000000 : 3000000;
    phase_ = (phase_ + elapsedMs * 1000000 / rowDurationMs(tempo)) % cycle;
    return phase_ / 1000;
  }
 private:
  unsigned phase_=0;
};

constexpr unsigned level(unsigned style,uint64_t nowMs) {
  if(style==1) {const unsigned t=nowMs%4000;return 20+(t<2000 ? t : 4000-t)*80/2000;}
  if(style==2)return (nowMs/750)%2 ? 0 : 100;
  return 100;
}
}
