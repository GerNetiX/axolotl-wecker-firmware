#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace Bringup {
// MODE2 INVRT=1, OUTDRV=0: full ON sinks current, full OFF releases.
// A channel outside 0..15 switches every LED off.
constexpr std::array<uint8_t, 65> ledChannel(int activeChannel) {
  std::array<uint8_t, 65> registers{};
  registers[0] = 0x06;
  for (int channel = 0; channel < 16; ++channel) {
    const unsigned base = 1 + 4 * channel;
    registers[base + (channel == activeChannel ? 1 : 3)] = 0x10;
  }
  return registers;
}

struct Rgb { unsigned red, green, blue; };
// Six continuous ramps, 12 seconds per revolution at 512 units/second.
constexpr Rgb rainbow(unsigned phase) {
  phase %= 6144;
  const unsigned up = phase % 1024;
  const unsigned down = 1024 - up;
  switch (phase / 1024) {
    case 0: return {1024, up, 0};
    case 1: return {down, 1024, 0};
    case 2: return {0, 1024, up};
    case 3: return {0, down, 1024};
    case 4: return {up, 0, 1024};
    default: return {1024, 0, down};
  }
}

constexpr std::array<uint8_t, 65> colorPwm(Rgb rgb) {
  std::array<uint8_t, 65> registers{};
  registers[0] = 0x06;
  for (unsigned channel = 0; channel < 16; ++channel) {
    // PCA channels follow the verified physical map. Both bottom LEDs share red/blue.
    constexpr unsigned blueChannels[]={0,1,2,3,4};
    constexpr unsigned greenChannels[]={5,6,7,8,9,10};
    constexpr unsigned redChannels[]={11,12,13,14,15};
    unsigned level=0;
    for(unsigned value:blueChannels) if(channel==value) level=rgb.blue;
    for(unsigned value:greenChannels) if(channel==value) level=rgb.green;
    for(unsigned value:redChannels) if(channel==value) level=rgb.red;
    // Gamma 2 for softer perceived fades; cap at 50% PWM.
    const unsigned ticks = (level * level * 2048u) / (1024u * 1024u);
    const unsigned base = 1 + 4 * channel;
    registers[base + 2] = ticks & 0xff;
    registers[base + 3] = ticks ? (ticks >> 8) : 0x10;
  }
  return registers;
}

constexpr std::array<uint8_t, 65> rainbowPwm(unsigned phase) { return colorPwm(rainbow(phase)); }
constexpr std::array<uint8_t,65> singleChannelPwm(unsigned channel) {
  std::array<uint8_t,65> registers{};registers[0]=0x06;
  for(unsigned i=0;i<16;++i){const unsigned base=1+4*i;registers[base+(i==channel?2:3)]=i==channel?0xff:0x10;if(i==channel)registers[base+3]=0x07;}
  return registers;
}
constexpr Rgb mix(Rgb a,Rgb b,unsigned weight){return {(a.red*(1024-weight)+b.red*weight)/1024,(a.green*(1024-weight)+b.green*weight)/1024,(a.blue*(1024-weight)+b.blue*weight)/1024};}
constexpr Rgb palette(unsigned scheme,unsigned phase){
 constexpr Rgb palettes[5][4]={
  {{70,120,650},{120,700,800},{400,600,900},{100,450,650}},
  {{850,250,420},{900,420,240},{180,650,650},{650,250,500}},
  {{180,800,450},{150,400,900},{600,180,900},{250,700,600}},
  {{900,700,180},{950,350,70},{850,220,450},{450,150,650}},
  {{800,420,550},{400,550,850},{400,800,600},{650,400,850}}
 };
 const unsigned scaled=(phase%6144)*4;
 const unsigned segment=scaled/6144,weight=(scaled%6144)*1024/6144;
 return mix(palettes[scheme-6][segment],palettes[scheme-6][(segment+1)%4],weight);
}
constexpr std::array<uint8_t, 65> lightScheme(unsigned scheme, unsigned phase) {
  switch(scheme) {
    case 1:return colorPwm({800,300,450});
    case 2:return ledChannel(-1);
    case 3:return colorPwm({280,430,800});
    case 4:return colorPwm({300,750,500});
    case 5:return colorPwm({800,650,430});
    case 6:case 7:case 8:case 9:case 10:return colorPwm(palette(scheme,phase));
    case 11:return colorPwm({900,700,240});
    default:return rainbowPwm(phase);
  }
}

constexpr std::array<uint8_t,65> alarmFlash(uint64_t elapsedMs) {
  return (elapsedMs/125)%2 ? ledChannel(-1) : rainbowPwm(unsigned((elapsedMs/250)%6)*1024);
}
constexpr uint64_t servoWagHalfPeriodMs=700;
constexpr uint64_t servoSoftReturnMs=800;
constexpr unsigned alarmTailPulse(uint64_t elapsedMs,unsigned restPulse=1500) {
  return elapsedMs<servoWagHalfPeriodMs ? restPulse
      : (elapsedMs/servoWagHalfPeriodMs)%2 ? 1200 : 1800;
}
constexpr unsigned hourlyTailPulse(uint64_t elapsedMs,unsigned cycles,unsigned restPulse=1500) {
  if(elapsedMs>=uint64_t(cycles)*2*servoWagHalfPeriodMs)return restPulse;
  return (elapsedMs/servoWagHalfPeriodMs)%2 ? 1800 : 1200;
}
constexpr unsigned servoCalibrationTestPulse(uint64_t elapsedMs,unsigned returnPulse) {
  if(elapsedMs<servoWagHalfPeriodMs)return 1200;
  if(elapsedMs<2*servoWagHalfPeriodMs)return 1800;
  if(elapsedMs<3*servoWagHalfPeriodMs)return 1200;
  if(elapsedMs<3*servoWagHalfPeriodMs+servoSoftReturnMs)
    return 1200+(int(returnPulse)-1200)*int(elapsedMs-3*servoWagHalfPeriodMs)/int(servoSoftReturnMs);
  return returnPulse;
}
constexpr std::array<uint8_t,65> dimPwm(std::array<uint8_t,65> registers,unsigned percent) {
  if(percent>100)percent=100;
  for(unsigned ch=0;ch<16;++ch) {
    const unsigned base=1+4*ch;
    const unsigned ticks=((registers[base+3]&15)*256+registers[base+2])*percent/100;
    registers[base+2]=ticks&255;registers[base+3]=ticks ? ticks>>8 : 0x10;
  }
  return registers;
}

// Physical order: top left/right, middle right, bottom right/left, middle left.
// Both bottom LEDs share red channel 13 and blue channel 4.
constexpr unsigned ringChannels[6][3]={{11,7,0},{13,8,2},{14,9,3},{15,10,4},{15,5,4},{12,6,1}};
constexpr std::array<uint8_t,65> sequencePwm(std::array<uint8_t,65> base,uint64_t nowMs){
 constexpr unsigned map[6][3]={{11,7,0},{13,8,2},{12,6,1},{14,9,3},{15,5,4},{15,10,4}};
 const unsigned step=(nowMs/400)%12,count=step<6?step+1:11-step;unsigned strength[16]{};
 for(unsigned led=0;led<count;++led)for(unsigned c=0;c<3;++c)strength[map[led][c]]=1000;
 for(unsigned c=0;c<16;++c){const unsigned o=1+4*c,ticks=(base[o+2]+((base[o+3]&15)<<8))*strength[c]/1000;base[o+2]=ticks&255;base[o+3]=ticks?ticks>>8:0x10;}
 return base;
}
constexpr std::array<uint8_t,65> spatialPwm(std::array<uint8_t,65> base,uint64_t nowMs,bool fireflies){
 unsigned strengths[16]{};
 for(unsigned led=0;led<6;++led){
  unsigned strength=0;
  if(fireflies){
   const uint64_t shifted=nowMs+(led==4 ? 3 : led)*257;const unsigned part=shifted%1800;
   uint32_t hash=uint32_t(shifted/1800)*747796405u+(led==4 ? 3 : led)*2891336453u+277803737u;
   hash=(hash^(hash>>16))*2246822519u;
   if(hash%3==0)strength=(part<900 ? part : 1800-part)*1000/900;
  }else{
   const unsigned row=(led<2 ? 0 : (led==2 || led==5 ? 1 : 2));
   const unsigned phase=nowMs%3000;
   const unsigned part=phase%1000;
   strength=phase/1000==row ? (part<500 ? part : 1000-part)*2 : 0;
  }
  for(unsigned color=0;color<3;++color){auto channel=ringChannels[led][color];if(strength>strengths[channel])strengths[channel]=strength;}
 }
 for(unsigned channel=0;channel<16;++channel){unsigned o=1+4*channel;unsigned ticks=(base[o+2]+((base[o+3]&15)<<8))*strengths[channel]/1000;base[o+2]=ticks&255;base[o+3]=ticks ? ticks>>8 : 0x10;}
 return base;
}
constexpr std::array<uint8_t,65> wavePwm(std::array<uint8_t,65> base,unsigned phase){
 unsigned rowStrength[3]{};
 phase%=4000;
 if(phase<1000){rowStrength[0]=1000-phase;rowStrength[1]=phase;}
 else if(phase<2000){rowStrength[1]=2000-phase;rowStrength[2]=phase-1000;}
 else if(phase<3000){rowStrength[1]=phase-2000;rowStrength[2]=3000-phase;}
 else {rowStrength[0]=phase-3000;rowStrength[1]=4000-phase;}
 unsigned strengths[16]{};
 for(unsigned led=0;led<6;++led){
  const unsigned row=led<2 ? 0 : (led==2 || led==5 ? 1 : 2);
  for(unsigned color=0;color<3;++color){
   const unsigned channel=ringChannels[led][color];
   if(rowStrength[row]>strengths[channel])strengths[channel]=rowStrength[row];
  }
 }
 for(unsigned channel=0;channel<16;++channel){
  const unsigned offset=1+4*channel;
  const unsigned original=base[offset+2]+((base[offset+3]&15)<<8);
  const unsigned ticks=original*strengths[channel]/1000;
  base[offset+2]=ticks&255;
  base[offset+3]=ticks ? ticks>>8 : 0x10;
 }
 return base;
}
constexpr std::array<uint8_t,65> ambientPwm(unsigned scheme,unsigned style,unsigned phase,uint64_t nowMs,unsigned rowPhase){
 auto base=lightScheme(scheme,phase);
 if(scheme==11)base=spatialPwm(base,nowMs,true);
 if(style==3)base=spatialPwm(base,rowPhase,false);
 if(style==4)base=sequencePwm(base,nowMs);
 if(style==5)base=wavePwm(base,rowPhase);
 return base;
}

class DebouncedButton {
 public:
  // Returns true only once per stable press; holding never repeats.
  bool update(bool pressed, int64_t nowUs) {
    if (pressed != candidate_) {
      candidate_ = pressed;
      changedAt_ = nowUs;
    }
    if (candidate_ != stable_ && nowUs - changedAt_ >= 40000) {
      stable_ = candidate_;
      return stable_;
    }
    return false;
  }
  bool pressed() const { return stable_; }
 private:
  bool candidate_ = false, stable_ = false;
  int64_t changedAt_ = 0;
};

class PresenceTransition {
 public:
  bool update(bool presence, int64_t nowUs) {
    const bool changed = known_ && nowUs - lastValidUs_ < 2000000 && presence != presence_;
    presence_ = presence;
    lastValidUs_ = nowUs;
    known_ = true;
    return changed;
  }
 private:
  bool known_ = false, presence_ = false;
  int64_t lastValidUs_ = 0;
};

class RadarFrames {
 public:
  bool push(uint8_t byte) {
    if (used_ < header.size()) {
      used_ = byte == header[used_] ? used_ + 1 : (byte == header[0] ? 1 : 0);
      return false;
    }

    frame_[used_++ - header.size()] = byte;
    if (used_ == 6) {
      length_ = frame_[0] | (static_cast<unsigned>(frame_[1]) << 8);
      if (length_ < 11 || length_ > frame_.size() - 6) used_ = 0;
      return false;
    }
    if (used_ < 10 + length_) return false;

    used_ = 0;
    for (std::size_t i = 0; i < footer.size(); ++i) {
      if (frame_[2 + length_ + i] != footer[i]) return false;
    }
    if ((frame_[2] != 0x01 && frame_[2] != 0x02) ||
        frame_[3] != 0xaa || frame_[4] > 3 ||
        frame_[length_] != 0x55 || frame_[length_ + 1] != 0) return false;
    presence_ = frame_[4] != 0;
    return true;
  }

  bool presence() const { return presence_; }

 private:
  static constexpr std::array<uint8_t, 4> header{0xf4, 0xf3, 0xf2, 0xf1};
  static constexpr std::array<uint8_t, 4> footer{0xf8, 0xf7, 0xf6, 0xf5};
  std::array<uint8_t, 70> frame_{};
  std::size_t used_ = 0;
  unsigned length_ = 0;
  bool presence_ = false;
};
}
