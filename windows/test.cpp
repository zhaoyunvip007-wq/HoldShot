#include "engine.h"
#include <cassert>
#include <cstdio>
int main(){
    Gesture g;
    for(int d:{300,400,500,700}){
        auto press=[&](){g.start(-500,80,100,d,5);};
        press();assert(g.move(-498,84,120,true)==Gesture::replay);
        press();assert(g.move(-495,80,125)==Gesture::replay);
        assert(g.move(-400,230,2400,true)==Gesture::pass);
        press();assert(g.tick(100+d-1)==Gesture::held);
        assert(g.tick(100+d)==Gesture::photo);
        assert(g.move(-460,80,1000)==Gesture::photo);
        assert(g.tick(1600)==Gesture::photo);
        assert(g.move(-450,140,2100,true)==Gesture::photo);
        press();assert(g.tick(1299)==Gesture::photo);assert(g.tick(1300)==Gesture::video);
        assert(g.move(-570,40,1350,true)==Gesture::video);
        press();assert(g.move(-500,80,1500,true)==Gesture::cancel);
        press();assert(g.move(-500,80,1100,true)==Gesture::cancel);
    }
    uint8_t rgb[16]={},yuv[6]={};nv12(rgb,yuv,2,2);
    assert(yuv[0]==16&&yuv[4]==128&&yuv[5]==128);
    std::fill(rgb,rgb+16,255);nv12(rgb,yuv,2,2);assert(yuv[3]==235);
    Mix m;int16_t o[4];m.add(1,.25f,.25f);m.add(1,.25f,.5f);m.get(o,2);
    assert(o[0]==0&&o[1]==0&&o[2]>11790&&o[3]>17690);
    m.add(2,1,-1);m.add(2,1,-1);m.get(o,1);assert(o[0]==32767&&o[1]==-32767);
    puts("gesture, delay, lock, cancellation, NV12 and audio mix passed");
}
