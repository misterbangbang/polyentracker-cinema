#pragma once
#include <cstdint>
#include <cstddef>
namespace cinema_ce {
constexpr uint32_t width=320, height=180, bytes=width*height, header=16;
struct Clip { uint32_t frames=0; uint16_t fps=0; };
inline uint16_t u16(const uint8_t* b) { return uint16_t(b[0]) | uint16_t(b[1])<<8; }
inline uint32_t u32(const uint8_t* b) {
    return uint32_t(b[0]) | uint32_t(b[1])<<8 | uint32_t(b[2])<<16 | uint32_t(b[3])<<24;
}
inline bool parse(const uint8_t* h,size_t size,Clip& c) {
    if(size<header || size>0x7fffffffu || h[0]!='T'||h[1]!='C'||h[2]!='V'||h[3]!='1') return false;
    const auto fps=u16(h+8); const auto count=u32(h+12);
    if(u16(h+4)!=width || u16(h+6)!=height || !fps || fps>15 || u16(h+10)!=0 || !count) return false;
    if(uint64_t(count)*bytes+header!=size) return false;
    c={count,fps}; return true;
}
inline uint32_t offset(uint32_t frame) { return header+frame*bytes; }
}
