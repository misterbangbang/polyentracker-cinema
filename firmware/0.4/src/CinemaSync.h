#pragma once
#include <cstdint>
namespace cinema_sync {
inline uint32_t frameAt(uint32_t bytes,uint32_t rate,uint16_t fps,uint32_t frames){
    if(!rate || !frames || !fps) return 0;
    uint64_t frame=uint64_t(bytes)*fps/rate;
    return frame>=frames?frames-1:static_cast<uint32_t>(frame);
}
inline bool videoEnded(uint32_t bytes,uint32_t rate,uint16_t fps,uint32_t frames){
    return rate && fps && uint64_t(bytes)*fps>=uint64_t(rate)*frames;
}
inline bool nearEnd(uint32_t bytes,uint32_t total,uint32_t rate){
    return uint64_t(bytes)+rate/10>=total;
}
inline bool seek(uint32_t frame,uint32_t rate,uint16_t fps,uint32_t total,uint16_t& fraction){
    if(!rate || !fps || !total) return false;
    uint64_t target=uint64_t(frame)*rate/fps;
    if(target>=total) return false;
    uint64_t part=target*65535u/total;
    fraction=static_cast<uint16_t>(part);
    return fraction<65535;
}
}
