#include "../src/CinemaAvi.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <vector>
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)),{});
    auto read=[&](uint32_t off,void* p,uint32_t n){
        if(uint64_t(off)+n>file.size())return false;
        memcpy(p,file.data()+off,n);return true;
    };
    cinema_avi::Clip c{};
    assert(cinema_avi::parse(read,file.size(),c));
    printf("AVI %u frames / %u fps / %u PCM bytes\n",c.frames,c.fps,c.audioBytes);
    assert(c.frames==120 && c.fps==15 && c.audioBytes==705600);
    cinema_avi::VideoCursor cursor{};
    cinema_avi::Chunk ch{};
    for(uint32_t i=0;i<c.frames;i++){
        assert(cinema_avi::frame(read,c,cursor,i,ch));
        if(!cinema_avi::jpeg(file.data()+ch.data,ch.size)){printf("bad jpeg %u %u\n",i,ch.size);return 1;}
    }
    assert(cinema_avi::frame(read,c,cursor,40,ch));
    assert(cinema_avi::jpeg(file.data()+ch.data,ch.size));
    cinema_avi::AudioCursor ac{};
    assert(cinema_avi::audioSeek(read,c,ac,0));
    std::vector<uint8_t> pcm(c.audioBytes);
    assert(cinema_avi::audioRead(read,c,ac,pcm.data(),pcm.size())==pcm.size());
    assert(cinema_avi::audioSeek(read,c,ac,88200*3));
    uint8_t sample[256];
    assert(cinema_avi::audioRead(read,c,ac,sample,sizeof(sample))==sizeof(sample));
    assert(!memcmp(sample,pcm.data()+88200*3,sizeof(sample)));
    FILE* out=fopen("/tmp/avi05-pcm.raw","wb");assert(out);fwrite(pcm.data(),1,pcm.size(),out);fclose(out);
    auto broken=file;broken[0]=0;
    auto bad=[&](uint32_t off,void* p,uint32_t n){if(uint64_t(off)+n>broken.size())return false;memcpy(p,broken.data()+off,n);return true;};
    assert(!cinema_avi::parse(bad,broken.size(),c));
    puts("PASS frames, JPEG validation, PCM demux, seek, invalid RIFF");
}
