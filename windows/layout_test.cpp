#include "ui.h"
#include <cassert>
#include <cstdio>
struct Test{
 void box(float x,float y,float w,float h,float r,int){assert(x>=0&&x+w<=W&&y>=0&&y+h<=H&&r<=w/2&&r<=h/2);}
 void label(int x,int cy,int w,const wstring& s,int sz,int,int,bool){assert(x>=0&&x+w<=W&&cy>=sz&&cy+sz<=H);assert(!s.empty());}
 void line(float a,float b,float x,float y,float,int){assert(a>=0&&b>=0&&x>=0&&y>=0&&a<=W&&b<=H&&x<=W&&y<=H);}
 void logo(int x,int y,int n){assert(x+n<=W&&y+n<=H);}
};
int main(){
 Test c;int n=0;
 for(bool en:{false,true}) for(int dpi:{96,120,144,168,192,240,288}){
    english=en;
    auto u=[&](int v){return int(std::round(v*dpi/96.));};
    for(auto page:{Page::home,Page::settings,Page::help,Page::wire}){
        ViewState s;s.page=page;
        s.add({L"1",L"1.png",L"10:01",false,100});
        s.add({L"2",L"2.mp4",L"10:02",true,102});
        s.add({L"3",L"3.png",L"10:03",false,101});
        assert(s.recent[0].path==L"2"&&s.recent[1].path==L"3");
        for(auto a:controls){
            assert(u(a.x+a.w)<=u(W)&&u(a.y+a.h)<=u(H));
            for(auto b:controls)if(a.id!=b.id&&visibleControl(a.id,s)&&visibleControl(b.id,s))
                assert(u(a.x+a.w)<=u(b.x)||u(b.x+b.w)<=u(a.x)||u(a.y+a.h)<=u(b.y)||u(b.y+b.h)<=u(a.y));
        }
        for(int mask=0;mask<128;mask++)for(int d:{300,400,500,700}){
            s.lockWindow=mask&32;s.delay=d;s.busy=mask&1;s.saving=s.busy&&(mask&2);
            s.sound=mask&4;s.paused=mask&8;s.dark=mask&16;s.status=L"00:05";s.online=mask&64;
            s.wireEnabled=s.online||s.paused;s.theme=mask%3;
            assert(allowedControl(Help,s)&&allowedControl(HideApp,s));
            assert(allowedControl(MainToggle,s)==!s.saving);
            assert(allowedControl(AudioSwitch,s)==(!s.saving&&page==Page::settings));
            for(int id:{WindowMode,RegionMode,DelayStart+indexForDelay(d)})
                assert(allowedControl(id,s)==(!s.busy&&page==Page::settings));
            assert(allowedControl(QuickSound,s)==!s.saving);
            assert(allowedControl(QuickMode,s)==!s.busy);
            assert(allowedControl(QuickWire,s));
            assert(allowedControl(Lang,s)==!s.busy);
            assert(visibleControl(OpenMovies,s)==(page==Page::home));
            assert(allowedControl(RecordOnce,s)==(!s.saving&&page==Page::home));
            assert(allowedControl(CaptureOnce,s)==(!s.busy&&page==Page::home));
            assert(allowedControl(WirePing,s)==(s.online&&page==Page::wire));
            for(auto a:controls)if(visibleControl(a.id,s)){s.hover=a.id;s.focus=a.id;scene(c,s);n++;}
        }
    }
 }
 printf("Geometry and enabled-state checks passed: %d configurations\n",n);
}
