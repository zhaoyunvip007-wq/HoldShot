#include "lang.h"
#pragma once
#ifdef HOLDSHOT_RC
#define HS_RC_LABEL(n) L" RC" #n
#define HS_RC_EXPAND(n) HS_RC_LABEL(n)
#define HOLDSHOT_SUFFIX HS_RC_EXPAND(HOLDSHOT_RC)
#else
#define HOLDSHOT_SUFFIX L""
#endif
#include <string>
#include <cmath>
#include <vector>
using std::wstring;
struct ViewState {
    int delay=400,hover=-1,down=-1,focus=-1;
    bool lockWindow=true,paused=false,sound=false,help=false,busy=false,saving=false;
    wstring status,wire=L"Wire 已关闭",rtt=L"—",shortcut=L"Alt+Q";
    bool online=false,wireEnabled=false;
};
struct Hit {int id,x,y,w,h;const wchar_t *name;};
constexpr int CaptureOnce=812;
constexpr int Help=201,MainToggle=202,DelayStart=210,AudioSwitch=214,OpenMovies=215,ExitApp=216,HideApp=217,Lang=218,WindowMode=219,RegionMode=220,LocalShots=221,Inbox=222;
constexpr int W=440,H=444,WireSwitch=223,WirePing=224;
const Hit controls[]={
 {WireSwitch,322,86,84,42,L"Wire"},
 {WirePing,32,86,278,42,L"RTT"},
 {MainToggle,297,18,107,44,tr(L"手势",L"Gestures")},
 {DelayStart,160,169,60,34,tr(L"截图等待 0.3 秒",L"Capture after 0.3 s")},
 {DelayStart+1,220,169,60,34,tr(L"截图等待 0.4 秒",L"Capture after 0.4 s")},
 {DelayStart+2,280,169,60,34,tr(L"截图等待 0.5 秒",L"Capture after 0.5 s")},
 {DelayStart+3,340,169,60,34,tr(L"截图等待 0.7 秒",L"Capture after 0.7 s")},
 {WindowMode,160,223,90,34,tr(L"锁定窗口",L"Window")},
 {RegionMode,250,223,90,34,tr(L"屏幕区域",L"Region")},
 {AudioSwitch,28,279,384,48,tr(L"系统声音和麦克风",L"System audio & mic")},
 {LocalShots,151,335,79,44,tr(L"本机截图",L"Images")},
 {OpenMovies,231,335,87,44,tr(L"本机录屏",L"Movies")},
 {Inbox,319,335,89,44,tr(L"收件箱",L"Inbox")},
 {Help,20,395,40,40,tr(L"使用帮助",L"Help")},
 {Lang,66,397,72,36,L"English"},
 {CaptureOnce,140,397,82,36,tr(L"立即截图",L"Capture")},
 {ExitApp,226,397,82,36,tr(L"退出",L"Quit")},
 {HideApp,318,397,102,36,tr(L"收起到任务栏",L"Hide to tray")}};
constexpr int indexForDelay(int ms){return ms==300?0:ms==400?1:ms==500?2:3;}
inline bool visibleControl(int id,const ViewState& s){
    if(id==CaptureOnce)return !s.busy&&!s.help;
    if(id==Lang)return !s.busy;
    return !s.help||id==Help||id==HideApp||id==MainToggle;
}
inline bool allowedControl(int id,const ViewState& s){
    if(!visibleControl(id,s))return false;
    if(id==MainToggle)return !s.saving;
    if(id==AudioSwitch)return !s.saving;
    if(s.busy && (id==WindowMode||id==RegionMode|| (id>=DelayStart&&id<DelayStart+4)))return false;
    return true;
}
template<class Canvas>void scene(Canvas& c,const ViewState& s){
    constexpr int paper=0x11151B,ink=0xF4F8FB,muted=0xA7B6C5,blue=0x22E3B5,white=0x202832,divider=0x33414E;
    int dy=0;
    auto box=[&](float x,float y,float w,float h,float rad,int color){c.box(x,y+dy,w,h,rad,color);};
    auto txt=[&](int x,int cy,int w,const wstring &value,int size=15,int color=0xF4F8FB,int align=0,bool bold=false){
        c.label(x,cy+dy,w,value,size,color,align,bold);
    };
    auto line=[&](float x,float y,float a,float b,float width,int color){c.line(x,y+dy,a,b+dy,width,color);};
    auto card=[&](int y,int h){box(20,y+1,400,h,15,0x0A1015);box(20,y,400,h,15,white);};
    auto toggle=[&](int cy,bool on,int id){
        int fill=on?0x22E3B5:0x5C6976;
        if(s.hover==id)fill=on?0x28B64E:0xC7C8CE;
        if(s.saving)fill=on?0x91DFA4:0xE4E5E9;
        box(360,cy-12,42,24,12,fill);
        int thumb=on?380:362;
        box(thumb,cy-9,20,20,10,on?0x27AF49:0xB9BBC0);
        box(thumb,cy-10,20,20,10,white);
    };
    box(0,0,W,H,0,paper);
    c.logo(18,14,50);
    txt(76,39,220,s.help?tr(L"手势帮助",L"Gestures"):L"HoldShot",22,ink,0,true);
    if(!s.help)txt(192,41,84,L"3.1.0" HOLDSHOT_SUFFIX,12,muted);
    if(s.busy){
        box(302,23,100,32,16,0xFFE4E3);
        txt(302,39,100,s.saving?tr(L"保存中",L"Saving"):tr(L"停止录屏",L"Stop"),14,0xBF272D,1,true);
    }else{
        txt(280,39,70,s.paused?tr(L"已暂停",L"Paused"):s.shortcut,13,muted,2);
        toggle(39,!s.paused,MainToggle);
    }
    if(!s.help){
        box(20,74,400,69,15,s.online?0x123029:0x1B2933);
        box(38,94,8,8,4,s.online?0x22E3B5:0x8296AC);
        txt(56,99,248,L"HoldShot Wire   /   "+s.rtt,15,ink,0,true);
        txt(38,122,270,s.wire,13,muted);
        box(322,91,84,34,12,s.wireEnabled?0x30424E:0x22E3B5);
        txt(322,108,84,s.wireEnabled?tr(L"断开",L"Disable"):tr(L"开启",L"Enable"),14,s.wireEnabled?ink:paper,1,true);
    }
    dy=80;
    if(!s.help){
        card(79,108);card(196,108);
        if(s.hover==AudioSwitch)box(25,199,390,48,11,0x2E3844);
        line(72,133,401,133,1,divider);line(72,250,401,250,1,divider);
        int mint=0x22E3B5;
        for(int i:{-1,1})for(int j:{-1,1}){
            line(47+i*9,106+j*4,47+i*9,106+j*8,2,mint);
            line(47+i*9,106+j*8,47+i*4,106+j*8,2,mint);
        }
        box(44,103,6,6,3,mint);
        txt(72,106,87,tr(L"截图",L"Screenshot"),english?14:15);
        box(160,90,240,32,9,0x121A22);
        int selected=indexForDelay(s.delay);
        for(int i=1;i<4;i++)if(i!=selected&&i!=selected+1)
            line(160+i*60,99,160+i*60,113,1,0x394853);
        const wchar_t* times[]={tr(L"0.3 秒",L"0.3 s"),tr(L"0.4 秒",L"0.4 s"),tr(L"0.5 秒",L"0.5 s"),tr(L"0.7 秒",L"0.7 s")};
        for(int i=0;i<4;i++){
            int x=160+60*i;
            if(i==selected){
                box(x+2,93,56,27,7,0x304052);
                box(x+2,92,56,27,7,white);
            }else if(s.hover==DelayStart+i)box(x+2,92,56,27,7,0x314354);
            txt(x,106,60,times[i],13,i==selected?ink:0xAFBFCE,1,i==selected);
        }
        box(37,150,20,20,10,0xFF453A);box(39,152,16,16,8,white);box(42,155,10,10,5,0xFF453A);
        txt(72,160,85,tr(L"录屏",L"Record"));
        box(160,144,180,32,9,0x121A22);
        for(int i=0;i<2;i++){
            int x=160+90*i;
            bool on=s.lockWindow==(i==0);
            if(on){
                box(x+2,147,86,27,7,0x304052);
                box(x+2,146,86,27,7,white);
            }else if(s.hover==WindowMode+i)box(x+2,146,86,27,7,0x314354);
            txt(x,160,90,i?tr(L"屏幕区域",L"Region"):tr(L"锁定窗口",L"Window"),13,on?ink:muted,1,on);
        }
        txt(345,160,54,tr(L"1.2 秒",L"1.2 s"),14,muted,2);
        int bars[]={3,6,10,5,8,3};
        for(int i=0;i<6;i++)line(37+i*4,223-bars[i],37+i*4,223+bars[i],2,0x9357DE);
        txt(72,223,253,tr(L"系统声音和麦克风",L"System audio & mic"));toggle(223,s.sound,AudioSwitch);
        box(36,268,11,9,2.5,0x329CFA);box(36,271,22,14,3,0x329CFA);
        line(38,274,56,274,1.4,white);
        txt(72,277,76,tr(L"文件",L"Files"));
        auto link=[&](int id,int x,int w,const wchar_t* label){
            box(x,261,w,32,9,s.hover==id?0x214B4C:0x123029);
            txt(x,277,w,label,14,blue,1,true);
        };
        link(LocalShots,154,72,tr(L"截图",L"Images"));
        link(OpenMovies,234,80,tr(L"录屏",L"Movies"));
        link(Inbox,322,82,tr(L"收件箱",L"Inbox"));
    }else{
        card(79,225);
        auto helpRow=[&](int y,const wchar_t* label,const wstring& body){
            txt(38,y,86,label,14,ink,0,true);txt(124,y,285,body,14,muted);
        };
        helpRow(102,tr(L"开始",L"Start"),s.shortcut+tr(L" 直接拖动，或单击托盘图标。",L" to drag, or click tray."));
        helpRow(146,tr(L"截图",L"Screenshot"),tr(L"按住 0.",L"Hold 0.")+std::to_wstring(s.delay/100)+tr(L" 秒，见绿色十字再拖动。",L" s, then drag on green."));
        helpRow(191,tr(L"录屏",L"Record"),tr(L"按住 1.2 秒，见红色十字再拖动。",L"Hold 1.2 s, then drag on red."));
        helpRow(236,tr(L"取消",L"Cancel"),tr(L"按 Esc、点右键，或在倒计时点取消。",L"Esc, right-click or cancel countdown."));
        helpRow(281,tr(L"设置",L"Settings"),tr(L"右键托盘图标，选择手势与设置。",L"Right-click the tray icon."));
        for(int y:{124,169,214,259})line(38,y,402,y,1,divider);
    }
    box(26,322,27,27,13.5,0x11151B);box(26,321,27,27,13.5,s.hover==Help?0x34424B:white);
    if(s.help){
        line(42,329,36,335,1.8,blue);line(36,335,42,341,1.8,blue);
    }else txt(26,335,27,L"?",16,muted,1,true);
    if(!s.help){
        if(!s.busy){
            box(140,318,82,33,16.5,s.hover==CaptureOnce?0x214B4C:0x123029);
            txt(140,335,82,tr(L"截图",L"Capture"),14,blue,1,true);
        }
        box(226,319,82,33,16.5,0x11151B);box(226,318,82,33,16.5,s.hover==ExitApp?0x34424B:white);
        txt(226,335,82,tr(L"退出",L"Quit"),14,ink,1);
    }
    box(318,318,102,33,16.5,s.down==HideApp?0x0058BE:s.hover==HideApp?0x006FE8:blue);
    txt(318,335,102,s.help?tr(L"返回",L"Back"):tr(L"收起",L"Hide"),14,white,1,true);
    if(!s.busy)txt(66,335,72,english?L"中文":L"EN",14,blue,1,true);
    if(s.busy&&!s.help)txt(64,335,155,s.status,12,0xAF3442);
    dy=0;
    for(auto a:controls)if(s.focus==a.id&&visibleControl(a.id,s))
        line(a.x+6,a.y+a.h-1,a.x+a.w-6,a.y+a.h-1,2,blue);
}

