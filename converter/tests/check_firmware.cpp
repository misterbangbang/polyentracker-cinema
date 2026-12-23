#include "CinemaAvi.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <cstdio>
int main(int argc,char**argv){
 for(int i=1;i<argc;i++){
  std::ifstream f(argv[i],std::ios::binary);
  std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});
  auto read=[&](uint32_t off,void* p,uint32_t n){if(uint64_t(off)+n>data.size())return false;memcpy(p,data.data()+off,n);return true;};
  cinema_avi::Clip c{}; assert(cinema_avi::parse(read,data.size(),c));
  cinema_avi::VideoCursor cursor{};cinema_avi::Chunk ch{};
  for(uint32_t n=0;n<c.frames;n++){assert(cinema_avi::frame(read,c,cursor,n,ch));assert(cinema_avi::jpeg(data.data()+ch.data,ch.size));}
  if(c.audioBytes){cinema_avi::AudioCursor ac{};assert(cinema_avi::audioSeek(read,c,ac,0));std::vector<uint8_t> pcm(c.audioBytes);assert(cinema_avi::audioRead(read,c,ac,pcm.data(),pcm.size())==pcm.size());}
  printf("%s: %u frames, %u FPS, %u PCM bytes: PASS\n",argv[i],c.frames,c.fps,c.audioBytes);
 }
}
