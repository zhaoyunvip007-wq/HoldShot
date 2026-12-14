#include "engine.h"
#include <cassert>
#include <cstdio>
int main(){
    for(auto cls:{L"CabinetWClass",L"ExploreWClass",L"Progman",L"WorkerW",L"#32770",L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L""}){
        assert(nativePress(cls,true,false));
        assert(!nativePress(cls,true,true));
        assert(!nativePress(cls,false,false));
    }
    assert(!nativePress(L"Chrome_WidgetWin_1",true,false));
    assert(!nativePress(L"Notepad",true,false));
    for(auto cls:{L"CabinetWClass",L"ExploreWClass",L"Progman",L"WorkerW"})assert(fileSurface(cls));
    for(auto cls:{L"#32770",L"Shell_TrayWnd",L"Chrome_WidgetWin_1",L""})assert(!fileSurface(cls));
    BlankSample spot{1,2,-70,180,200,7};
    assert(spot.matches(1,2,-70,180,250,7));
    assert(!spot.matches(1,2,-70,180,421,7));
    assert(!spot.matches(1,2,-71,180,250,7));
    assert(!spot.matches(1,2,-70,180,250,8));
    assert(!spot.matches(1,3,-70,180,250,7));
    assert(!spot.matches(3,2,-70,180,250,7));
    assert(!BlankSample{}.matches(0,0,0,0,0,0));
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
    for(int dpi:{96,120,144,192,240,288}){
        const int slop=holdSlop(dpi);
        assert(slop>=10&&slop<=30);
        g.start(50,50,100,400,slop);
        assert(g.move(50+slop-1,54,240)==Gesture::held);
        assert(g.tick(500)==Gesture::photo);
        assert(g.move(70,70,495)==Gesture::photo);
        assert(g.move(200,100,1600,true)==Gesture::photo);
        g.start(10,10,90,400,slop);
        assert(g.move(10+slop,11,180)==Gesture::replay);
    }
    g.start(-150,70,0xffffff00u,400,10);
    assert(g.tick(0xfffffff0u)==Gesture::held);
    assert(g.tick(144)==Gesture::photo);
    assert(g.tick(944)==Gesture::video);
    assert(g.move(-40,210,940,true)==Gesture::video);
    g.start(0,0,200,400,10);assert(g.tick(199)==Gesture::held);
    assert(g.move(80,90,605,true)==Gesture::photo);
    MouseHealth health;
    assert(!health.check(10,10,true));
    assert(!health.check(20,20,true));
    health.seen=true;assert(!health.check(30,30,true));
    assert(!health.check(40,40,true));
    assert(!health.check(50,50,false));
    assert(!health.check(60,60,true));
    assert(health.check(70,70,true));
    assert(!health.check(70,70,true));
    // Resume and shell restart should wait for gestures to finish.
    health.reconnect=true;
    assert(!health.check(70,70,false));
    assert(!health.check(70,70,true,true));
    assert(health.check(70,70,true));
    assert(!health.check(70,70,true));
    assert(!health.check(80,70,true,true));
    assert(health.check(90,70,true,true));

    for(int ms:{300,400,500,700}){
        Gesture input;
        assert(!input.begin(45,20,100,ms,10,true,false));
        assert(!input.begin(45,20,100,ms,10,false,true));
        assert(!input.pending);
        assert(input.begin(-300,20,100,ms,10,false,false));
        assert(input.tick(100+ms)==Gesture::photo);
        assert(input.move(-410,80,140+ms,true)==Gesture::photo);
        assert(input.begin(45,20,2000,ms,10,false,false));
        assert(input.move(66,55,2010)==Gesture::replay);
    }
    uint8_t rgb[16]={},yuv[6]={};nv12(rgb,yuv,2,2);
    assert(yuv[0]==16&&yuv[4]==128&&yuv[5]==128);
    std::fill(rgb,rgb+16,255);nv12(rgb,yuv,2,2);assert(yuv[3]==235);
    Mix m;int16_t o[4];m.add(1,.25f,.25f);m.add(1,.25f,.5f);m.get(o,2);
    assert(o[0]==0&&o[1]==0&&o[2]>11790&&o[3]>17690);
    m.add(2,1,-1);m.add(2,1,-1);m.get(o,1);assert(o[0]==32767&&o[1]==-32767);
    puts("gesture, delay, lock, cancellation, NV12 and audio mix passed");
}
