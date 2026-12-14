#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <vector>
using std::min;
using std::max;
// Event timestamps are 32-bit millisecond counts. A late pointer event
// must not move a timer-confirmed gesture backwards, even at rollover.
#include <cwchar>
// Leave both halves of a shell click or drag to Windows.
inline bool shellSurface(const wchar_t* cls){
    for(auto name:{L"CabinetWClass",L"ExploreWClass",L"Progman",L"WorkerW",
                   L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"#32770"})
        if(std::wcscmp(cls,name)==0)return true;
    return false;
}
inline bool nativePress(const wchar_t* cls,bool protect,bool once){
    return protect&&!once&&(!*cls||shellSurface(cls));
}
inline bool fileSurface(const wchar_t* cls){
    return !std::wcscmp(cls,L"CabinetWClass")||!std::wcscmp(cls,L"ExploreWClass")||
           !std::wcscmp(cls,L"Progman")||!std::wcscmp(cls,L"WorkerW");
}
struct BlankSample {
    uintptr_t root=0,leaf=0;
    int x=0,y=0;
    uint64_t stamp=0,epoch=0;
    bool matches(uintptr_t r,uintptr_t h,int px,int py,uint64_t now,uint64_t serial)const{
        return root&&leaf&&root==r&&leaf==h&&px==x&&py==y&&epoch==serial&&now-stamp<=220;
    }
};
struct Gesture {
    enum Result { pass, held, replay, photo, video, cancel };
    int x=0,y=0,threshold=5,delay=400;
    uint32_t origin=0;
    bool pending=false,locked=false;
    Result mode=pass;
    // Window classes and recording targets are deliberately not inputs.
    // A screenshot needs only a position on the interactive desktop.
    bool begin(int a,int b,uint32_t t,int d,int slop,bool modified,bool ownControl) {
        if(modified||ownControl)return false;
        start(a,b,t,d,slop);
        return true;
    }
    void start(int a,int b,uint32_t t,int d,int slop) {
        x=a;y=b;origin=t;delay=d;threshold=slop;pending=true;locked=false;mode=held;
    }
    Result tick(uint32_t now) {
        if(!pending) return pass;
        if(!locked) {
            uint32_t dt=now-origin;
            if(dt<0x80000000u){
                if(dt>=1200)mode=video;
                else if(mode==held&&dt>=uint32_t(delay))mode=photo;
            }
        }
        return mode;
    }
    Result move(int a,int b,uint32_t now,bool up=false) {
        if(!pending)return pass;
        tick(now);
        int w=std::abs(a-x),h=std::abs(b-y);
        // The larger pre-hold tolerance should never force a longer
        // drag to lock a screenshot once the green crosshair is visible.
        int slop=mode==held?threshold:min(threshold,6);
        if(max(w,h)>=slop)locked=true;
        if(mode==held && (up||locked)){pending=false;return replay;}
        if(up) {
            pending=false;
            if(w<6||h<6)return cancel;
        }
        return mode;
    }
};
// Treat small finger shifts as jitter until the crosshair appears.
inline int holdSlop(int dpi){return std::clamp((10*dpi+48)/96,8,30);}

// A stalled GUI thread can lose its low-level hook. Only retry after two
// idle checks with actual cursor movement but no mouse callbacks.
struct MouseHealth {
    bool reconnect=false;
    bool refresh(bool safe){
        if(!safe||!reconnect)return false;
        reconnect=false;
        return true;
    }
    bool sampled=false,seen=false;
    int x=0,y=0,misses=0;
    bool check(int px,int py,bool idle,bool pending=false){
        bool moved=sampled&&(x!=px||y!=py);
        x=px;y=py;sampled=true;
        if(seen||!idle)misses=0;
        else if(moved)++misses;
        seen=false;
        // A lost hook may leave a pending drag with no button-up.
        if(misses>=2){misses=0;reconnect=false;return true;}
        return refresh(idle&&!pending);
    }
};
inline int even(int dim,double factor){return max(2,int(dim*factor/2)*2);}
inline void nv12(const uint8_t* src,uint8_t* dst,int w,int h) {
    auto uv=dst+w*h;
    for(int y=0;y<h;y+=2)for(int x=0;x<w;x+=2) {
        int r=0,g=0,b=0;
        for(int j=0;j<2;j++)for(int i=0;i<2;i++){
            int p=(y+j)*w+x+i;
            auto s=src+p*4;
            int R=s[2],G=s[1],B=s[0];
            dst[p]=16+((66*R+129*G+25*B+128)>>8);
            r+=R;g+=G;b+=B;
        }
        *uv++=128+((-38*r-74*g+112*b+512)>>10);
        *uv++=128+((112*r-94*g-18*b+512)>>10);
    }
}
// Both WASAPI sources use the same system performance clock.
struct Mix {
    static constexpr int frames=48000*3;
    std::vector<float> v=std::vector<float>(frames*2);
    int64_t out=0;
    void add(int64_t at,float l,float r) {
        if(at<out||at>=out+frames)return;
        int i=int(at%frames)*2;v[i]+=l;v[i+1]+=r;
    }
    void get(int16_t *data,int n) {
        for(int i=0;i<n;i++,out++)for(int ch=0;ch<2;ch++) {
            auto& a=v[(out%frames)*2+ch];
            *data++=int16_t(std::clamp(a*0.72f,-1.f,1.f)*32767); a=0;
        }
    }
};
