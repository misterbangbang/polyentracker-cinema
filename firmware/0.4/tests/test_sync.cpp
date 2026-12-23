#include "../src/CinemaSync.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace cinema_sync;
    uint16_t pos=0;
    assert(seek(0,88200,15,529200,pos)&&pos==0);
    assert(seek(45,88200,15,529200,pos)&&pos==32767);
    assert(seek(45,176400,15,1058400,pos)&&pos==32767);
    assert(!seek(90,88200,15,529200,pos));
    assert(!seek(0,0,15,529200,pos));
    assert(frameAt(176400,88200,15,90)==30);
    assert(frameAt(352800,176400,15,90)==30);
    assert(frameAt(529200,88200,15,90)==89);
    assert(videoEnded(529200,88200,15,90));
    assert(!videoEnded(529199,88200,15,90));
    assert(nearEnd(525000,529200,88200));
    assert(!nearEnd(500000,529200,88200));
    puts("Cinema sync: mono/stereo clock, seek and bounds OK");
}
