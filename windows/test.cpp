#include "engine.h"
#include <cassert>
#include <cstdio>
int main(){
    for(int i=0;i<8;i++)assert(canStart(i&1,i&2,i&4)==(i==1));
    HoldObserver h;
    auto sample=[&](bool down,int x,unsigned time,bool allowed=true){
        return h.sample(down,allowed,x,10,time,400,4);
    };
    using H=HoldObserver;
    assert(sample(true,0,20)==H::none);
    assert(sample(false,0,40)==H::none);
    assert(sample(true,0,50)==H::pressed);
    assert(sample(false,0,70)==H::none);
    assert(sample(true,0,80)==H::pressed);
    assert(sample(true,10,120)==H::none);
    assert(sample(true,10,1610)==H::none);
    assert(sample(false,10,1620)==H::none);
    assert(sample(true,10,1630)==H::pressed);
    assert(sample(true,12,2029)==H::none);
    assert(sample(true,12,2030)==H::activate);
    assert(sample(true,20,2070)==H::move);
    assert(sample(false,20,2100)==H::finish);
    assert(sample(true,0,2110)==H::pressed);
    assert(sample(true,0,2510)==H::activate);
    assert(sample(true,0,2530,false)==H::abort);
    assert(sample(true,0,3120)==H::none);
    assert(sample(false,0,3260)==H::none);
    assert(sample(true,0,3270,false)==H::none);
    assert(sample(true,0,3800)==H::none);
    puts("passive hold, normal clicks, jitter, drag, modifiers and cancel passed");
    Gesture g;
    for(auto intent:{Gesture::photo,Gesture::video}){
        g.direct(20,40,10,5,intent);
        assert(g.tick(4000)==intent && g.move(400,500,4010,true)==intent);
        g.direct(30,30,100,8,intent);
        assert(g.move(31,31,200,true)==Gesture::cancel);
    }
    g.direct(50,10,100,8,Gesture::held);
    assert(g.tick(100)==Gesture::photo&&g.tick(1350)==Gesture::video);
    puts("Explicit photo, video and tray gestures passed");
    for(int d:{300,400,500,700}){
        auto press=[&](){g.start(-500,80,100,d,5);};
        press();assert(g.move(-498,84,120,true)==Gesture::cancel);
        press();assert(g.move(-495,80,125)==Gesture::photo);
        assert(g.move(-400,230,2400,true)==Gesture::photo);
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
    for(int dpi:{96,120,144,192,240,288}){
        const int slop=holdSlop(dpi);
        assert(slop>=10&&slop<=30);
        g.start(50,50,100,400,slop);
        assert(g.move(50+slop-1,54,240)==Gesture::held);
        assert(g.tick(500)==Gesture::photo);
        assert(g.move(70,70,495)==Gesture::photo);
        assert(g.move(200,100,1600,true)==Gesture::photo);
        g.start(10,10,90,400,slop);
        assert(g.move(10+slop,11,180)==Gesture::photo);
    }
    g.start(-150,70,0xffffff00u,400,10);
    assert(g.tick(0xfffffff0u)==Gesture::held);
    assert(g.tick(144)==Gesture::photo);
    assert(g.tick(944)==Gesture::video);
    assert(g.move(-40,210,940,true)==Gesture::video);
    g.start(0,0,200,400,10);assert(g.tick(199)==Gesture::held);
    assert(g.move(80,90,605,true)==Gesture::photo);
    for(int ms:{300,400,500,700}){
        Gesture input;
        assert(!input.begin(45,20,100,ms,10,true,false));
        assert(!input.begin(45,20,100,ms,10,false,true));
        assert(!input.pending);
        assert(input.begin(-300,20,100,ms,10,false,false));
        assert(input.tick(100+ms)==Gesture::photo);
        assert(input.move(-410,80,140+ms,true)==Gesture::photo);
        assert(input.begin(45,20,2000,ms,10,false,false));
        assert(input.move(66,55,2010)==Gesture::photo);
    }
    uint8_t rgb[16]={},yuv[6]={};nv12(rgb,yuv,2,2);
    assert(yuv[0]==16&&yuv[4]==128&&yuv[5]==128);
    std::fill(rgb,rgb+16,255);nv12(rgb,yuv,2,2);assert(yuv[3]==235);
    Mix m;int16_t o[4];m.add(1,.25f,.25f);m.add(1,.25f,.5f);m.get(o,2);
    assert(o[0]==0&&o[1]==0&&o[2]>11790&&o[3]>17690);
    m.add(2,1,-1);m.add(2,1,-1);m.get(o,1);assert(o[0]==32767&&o[1]==-32767);
    puts("gesture, delay, lock, cancellation, NV12 and audio mix passed");
}
