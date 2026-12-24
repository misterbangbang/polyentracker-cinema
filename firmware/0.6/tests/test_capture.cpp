#include "../src/CinemaCapture.h"
#include "CinemaAudio.h"
#include <cassert>
#include <fstream>
#include <vector>
#include <iostream>
using namespace cinema_avi;
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)),{});
    auto read=[&](uint32_t off,void* p,uint32_t n){
        if(uint64_t(off)+n>file.size())return false;
        memcpy(p,file.data()+off,n);return true;
    };
    Clip c{}; assert(parse(read,file.size(),c)); assert(c.audioBytes>6*rate);
    AudioCursor ac{}; assert(audioSeek(read,c,ac,0));
    std::vector<uint8_t> pcm(c.audioBytes);
    assert(audioRead(read,c,ac,pcm.data(),pcm.size())==pcm.size());
    assert(cinema_capture::position(11,100)==10);
    assert(cinema_capture::position(501,100)==100);
    cinema_capture::Export ex;
    assert(!ex.init(c,{10,10}));
    assert(!ex.init(c,{11,20}));
    assert(!ex.init(c,{0,c.audioBytes+2}));
    auto noAudio=c;noAudio.audioId=0;assert(!ex.init(noAudio,{0,20}));
    for(auto range:{cinema_capture::Range{0,88200*6},cinema_capture::Range{22222,c.audioBytes},cinema_capture::Range{c.audioBytes-2,c.audioBytes}}){
        assert(ex.init(c,range));
        std::vector<uint8_t> bytes(44);
        cinema_ce::makeWav(bytes.data(),range.end-range.begin);
        uint8_t buf[4096]; unsigned ticks=0;
        while(ex.left){
            uint32_t n=0;assert(ex.step(read,c,buf,sizeof(buf),n));assert(n<=sizeof(buf));assert(++ticks<100000);
            bytes.insert(bytes.end(),buf,buf+n);
        }
        assert(cinema_ce::wavValid(bytes.data(),bytes.size(),range.end-range.begin));
        assert(!memcmp(bytes.data()+44,pcm.data()+range.begin,range.end-range.begin));
        std::cout<<"PASS exact PCM "<<(range.end-range.begin)<<" bytes; "<<ticks<<" steps\n";
    }
    assert(ex.init(c,{0,100}));
    auto bad=[](uint32_t,void*,uint32_t){return false;};
    uint8_t tmp[4096];uint32_t n=0;assert(!ex.step(bad,c,tmp,sizeof(tmp),n));assert(n==0);
    puts("PASS WAV header, zero/malformed bounds, muted AVI, read failure");
}
