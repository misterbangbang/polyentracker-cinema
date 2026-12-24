#pragma once
#include "CinemaAvi.h"
namespace cinema_capture {
inline uint32_t position(uint32_t bytes,uint32_t total){
    return std::min(bytes,total)&~1u;
}
struct Range {
    uint32_t begin=0,end=0;
    bool valid() const { return !(begin&1) && !(end&1) && end>begin && end-begin<=0x7fffffffu-44; }
};
// Seek incrementally: no full-film scan inside a UI event.
struct Export {
    cinema_avi::AudioCursor cursor{};
    uint32_t skip=0,left=0;
    bool init(const cinema_avi::Clip& clip,Range range){
        if(!range.valid() || range.end>clip.audioBytes || !clip.audioId) return false;
        cursor={clip.movi,0,0};skip=range.begin;left=range.end-range.begin;return true;
    }
    template<class Read> bool step(Read& read,const cinema_avi::Clip& clip,uint8_t* buf,uint32_t capacity,uint32_t& written){
        written=0;
        if(!left) return true;
        if(skip){
            // One PCM chunk per tick, without reading discarded PCM data.
            if(!cursor.left && !cinema_avi::audioChunk(read,clip,cursor)) return false;
            uint32_t n=std::min(skip,cursor.left);
            cursor.offset+=n;cursor.left-=n;skip-=n;return true;
        }
        uint32_t n=std::min(left,capacity&~1u);
        if(!n || cinema_avi::audioRead(read,clip,cursor,buf,n)!=n) return false;
        written=n;left-=n;return true;
    }
};
}
