#include "../src/CinemaFormat.h"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    using namespace cinema_ce;
    assert(argc==2);
    auto* f=std::fopen(argv[1],"rb"); assert(f);
    uint8_t h[header]; assert(std::fread(h,1,header,f)==header);
    std::fseek(f,0,SEEK_END); auto size=std::ftell(f); std::fclose(f);
    Clip c;
    assert(parse(h,size,c)); assert(c.frames==90 && c.fps==15);
    assert(offset(c.frames-1)+bytes==size);
    assert(!parse(h,size-1,c)); assert(!parse(h,size+1,c));
    h[8]=16; assert(!parse(h,size,c));h[8]=15;
    h[10]=1;assert(!parse(h,size,c));h[10]=0;
    h[15]=255;assert(!parse(h,size,c));h[15]=0;
    h[0]='X';assert(!parse(h,size,c));
    std::puts("CE Cinema TCV parser checks passed");
}
