#include "../src/CinemaAudio.h"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    using namespace cinema_ce;
    assert(argc==2);
    FILE* f=fopen(argv[1],"rb"); assert(f);
    uint8_t h[wavHeader];assert(fread(h,1,sizeof(h),f)==sizeof(h));
    fseek(f,0,SEEK_END); auto size=ftell(f);fclose(f);
    auto n=audioLength(90,15);
    assert(n==6*bytesPerSecond && wavValid(h,size,n));
    assert(!wavValid(h,size-1,n));assert(!wavValid(h,size,n-2));
    h[22]=2;assert(!wavValid(h,size,n));h[22]=1;
    makeWav(h,88200*5);assert(wavValid(h,88200*5+44,88200*5));
    assert(frameFromAudio(88200*2,15)==30);
    assert(seekFraction(45,90)==32768);
    puts("TCV/WAV size, clock, seek and sample header checks passed");
}
