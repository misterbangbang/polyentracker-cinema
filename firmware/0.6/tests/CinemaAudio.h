#pragma once
#include "CinemaFormat.h"
#include <cstring>
namespace cinema_ce {
constexpr uint32_t audioRate=44100, bytesPerSecond=audioRate*2, wavHeader=44;
inline void put16(uint8_t* p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline void put32(uint8_t* p,uint32_t v){for(int i=0;i<4;i++)p[i]=uint8_t(v>>(i*8));}
inline bool wavValid(const uint8_t* h,size_t size,uint32_t expected){
    return expected>0 && expected<=0x7fffffffu-wavHeader && !(expected&1) &&
      size==size_t(expected)+wavHeader && !memcmp(h,"RIFF",4) &&
      u32(h+4)==expected+36 && !memcmp(h+8,"WAVEfmt ",8) && u32(h+16)==16 &&
      u16(h+20)==1 && u16(h+22)==1 && u32(h+24)==audioRate &&
      u32(h+28)==bytesPerSecond && u16(h+32)==2 && u16(h+34)==16 &&
      !memcmp(h+36,"data",4) && u32(h+40)==expected;
}
inline uint32_t audioLength(uint32_t frames,uint16_t fps){
    return uint32_t((uint64_t(frames)*audioRate/fps)*2);
}
inline uint32_t frameFromAudio(uint32_t bytesPlayed,uint16_t fps){
    return uint32_t(uint64_t(bytesPlayed)*fps/bytesPerSecond);
}
inline uint16_t seekFraction(uint32_t frame,uint32_t frames){
    return uint16_t((uint64_t(frame)*65535+frames/2)/frames);
}
inline void makeWav(uint8_t* h,uint32_t bytes){
    memcpy(h,"RIFF",4); put32(h+4,bytes+36); memcpy(h+8,"WAVEfmt ",8);
    put32(h+16,16); put16(h+20,1); put16(h+22,1); put32(h+24,audioRate);
    put32(h+28,bytesPerSecond); put16(h+32,2); put16(h+34,16);
    memcpy(h+36,"data",4); put32(h+40,bytes);
}
}
