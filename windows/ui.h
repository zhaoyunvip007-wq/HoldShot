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
enum class Page { home, settings, help, wire };
struct Recent {
    wstring path,name,time;
    bool video=false;
    uint64_t stamp=0;
};
struct ViewState {
    int delay=400,hover=-1,down=-1,focus=-1,theme=0;
    bool lockWindow=true,paused=false,sound=false,busy=false,saving=false,dark=false;
    wstring status,wire=L"Wire 已关闭",rtt=L"—",shortcut=L"Alt+Q";
    bool floating=true,login=false;
    bool online=false,wireEnabled=false;
    Page page=Page::home;
    Recent recent[2];
    void add(Recent item){
        if(item.stamp>recent[0].stamp){recent[1]=recent[0];recent[0]=item;}
        else if(item.stamp>recent[1].stamp)recent[1]=item;
    }
};
struct Hit {int id,x,y,w,h;const wchar_t *name;};
constexpr int W=560,H=450,CaptureOnce=812,RecordOnce=814;
constexpr int Help=201,MainToggle=202,DelayStart=210,AudioSwitch=214,OpenMovies=215,ExitApp=216,HideApp=217,Lang=218,WindowMode=219,RegionMode=220,LocalShots=221,Inbox=222;
constexpr int WireSwitch=223,WirePing=224,Prefs=225,RecentFirst=226,WirePanel=228,BackHome=229,ThemeStart=230,CheckVersion=233,QuickSound=234,QuickMode=235,QuickWire=236,FloatControl=840,LoginControl=841;
const Hit controls[]={
 {MainToggle,370,7,146,32,L"手势"},{HideApp,519,7,34,32,L"收起"},
 {CaptureOnce,95,145,115,37,L"立即截图"},{RecordOnce,220,145,115,37,L"开始录屏"},
 {WirePanel,345,145,120,37,L"Wire"},
 {RecentFirst,40,272,480,28,L"最近捕获"},{RecentFirst+1,40,300,480,28,L"最近捕获"},
 {LocalShots,39,361,139,35,L"截图文件夹"},{OpenMovies,180,361,138,35,L"录屏文件夹"},
 {Inbox,320,361,156,35,L"Wire 收件箱"},
 {Prefs,10,416,36,32,L"设置"},{Help,47,416,36,32,L"帮助"},{Lang,84,416,42,32,L"English"},
 {QuickSound,218,416,90,32,L"收音"},{QuickMode,312,416,101,32,L"录屏范围"},{QuickWire,417,416,143,32,L"Wire"},
 {FloatControl,121,192,152,32,L"悬浮球"},{LoginControl,287,192,152,32,L"登录时启动"},
 {BackHome,12,7,86,32,L"返回"},
 {DelayStart,247,97,68,36,L"0.3 s"},{DelayStart+1,315,97,68,36,L"0.4 s"},
 {DelayStart+2,383,97,68,36,L"0.5 s"},{DelayStart+3,451,97,68,36,L"0.7 s"},
 {WindowMode,247,158,136,36,L"锁定窗口"},{RegionMode,383,158,136,36,L"屏幕区域"},
 {AudioSwitch,41,213,478,48,L"系统声音和麦克风"},
 {ThemeStart,247,280,90,36,L"系统"},{ThemeStart+1,337,280,91,36,L"浅色"},{ThemeStart+2,428,280,91,36,L"深色"},
 {ExitApp,419,350,100,38,L"退出"},{CheckVersion,41,350,165,38,L"检查更新"},
 {WireSwitch,78,237,194,40,L"Wire"},{WirePing,288,237,194,40,L"测速"}
};
constexpr int indexForDelay(int ms){return ms==300?0:ms==400?1:ms==500?2:3;}
inline bool visibleControl(int id,const ViewState& s){
    switch(id){
    case MainToggle:case HideApp:case Prefs:case Lang:case Help:case QuickSound:case QuickMode:case QuickWire:return true;
    case FloatControl:case LoginControl:return s.paused&&s.page==Page::home;
    case BackHome:return s.page!=Page::home;
    case WireSwitch:case WirePing:return s.page==Page::wire;
    case RecentFirst:case RecentFirst+1:return s.page==Page::home&&!s.recent[id-RecentFirst].path.empty();
    case CaptureOnce:case RecordOnce:case WirePanel:case LocalShots:case OpenMovies:case Inbox:return s.page==Page::home;
    default:return s.page==Page::settings;
    }
}
inline bool allowedControl(int id,const ViewState& s){
    if(!visibleControl(id,s))return false;
    if(id==WirePing)return s.online;
    if(id==MainToggle||id==QuickSound||id==AudioSwitch||id==RecordOnce)return !s.saving;
    if(s.busy&&(id==QuickMode||id==CaptureOnce||id==Lang||id==WindowMode||id==RegionMode||(id>=DelayStart&&id<DelayStart+4)))return false;
    return true;
}
template<class Canvas>void scene(Canvas& c,const ViewState& s){
    const bool dark=s.dark;
    const int paper=dark?0x1C1C1E:0xF5F5F7,ink=dark?0xF5F5F7:0x1D1D1F,muted=dark?0xB2B2B8:0x68686D;
    const int accent=dark?0x65AEFF:0x0066CC,button=dark?0x323235:0xFFFFFF,edge=dark?0x414146:0xE2E2E5;
    const int hover=dark?0x304561:0xE0EDFD,subtle=dark?0x29292C:0xEAEAEC;
    const int red=dark?0xFF746E:0xC13330,green=dark?0x30D158:0x29BC52,wireDot=s.online?green:s.wireEnabled?0xF4A632:0x909096;
    auto text=[&](int x,int y,int w,const wstring& str,int size,int color,int align=0,bool bold=false){
        c.label(x,y,w,str,size,color,align,bold);
    };
    auto center=[&](int y,const wstring& str,int size,int color,bool bold=false){text(24,y,W-48,str,size,color,1,bold);};
    auto highlight=[&](int id){return s.hover==id&&allowedControl(id,s);};
    auto surface=[&](int id,int x,int y,int w,int h){
        c.box(x,y,w,h,9,highlight(id)?accent:edge);
        c.box(x+1,y+1,w-2,h-2,8,highlight(id)?hover:button);
    };
    auto symbol=[&](int x,int y,bool video,int color){
        if(video){
            c.box(x-6,y-6,12,12,6,color);c.box(x-5,y-5,10,10,5,button);c.box(x-2,y-2,4,4,2,color);
        }else for(int i:{-1,1})for(int j:{-1,1}){
            c.line(x+i*5,y+j*2,x+i*5,y+j*5,1.4,color);
            c.line(x+i*5,y+j*5,x+i*2,y+j*5,1.4,color);
        }
    };
    c.box(0,0,W,H,0,paper);
    const wstring sec=L"0."+std::to_wstring(s.delay/100);
    const auto ready=s.paused?tr(L"手势已暂停",L"Paused"):tr(L"手势已就绪",L"Gestures ready");
    const auto wire=s.online?tr(L"Wire 已连接",L"Wire online"):s.wireEnabled?tr(L"Wire 等待连接",L"Wire waiting"):tr(L"Wire 已关",L"Wire off");
    if(highlight(MainToggle))c.box(370,8,146,30,9,hover);
    c.box(392,20,6,6,3,s.busy?red:s.paused?muted:green);
    text(404,23,110,s.saving?tr(L"保存中",L"Saving"):s.busy?tr(L"停止录屏",L"Stop recording"):ready,12,muted);
    if(highlight(HideApp))c.box(520,8,32,30,9,edge);
    c.line(531,18,541,28,1.3,muted);c.line(531,28,541,18,1.3,muted);
    if(s.page!=Page::home)text(22,23,73,tr(L"‹  返回",L"‹  Back"),13,accent);
    if(s.page==Page::home){
        center(83,L"HoldShot",25,ink,true);
        center(115,s.busy?s.status:s.paused&&!s.floating?tr(L"全局手势与快捷键已暂停，可使用下方按钮。",L"Hotkeys are off. Use the buttons below."):s.paused?tr(L"点悬浮球截图，长按松开录屏。全局快捷键已释放。",L"Click the bubble to capture, hold for video. Hotkeys off."):
            tr(L"空白处按住 ",L"Hold for ")+sec+tr(L" 秒截图，按住 1.2 秒录屏。",L" s for a screenshot, 1.2 s to record."),13,muted);
        surface(CaptureOnce,95,145,115,37);surface(RecordOnce,220,145,115,37);surface(WirePanel,345,145,120,37);
        symbol(115,163,false,s.busy?muted:accent);symbol(241,163,true,s.busy?red:accent);
        text(126,163,78,tr(L"立即截图",L"Capture"),13,s.busy?muted:ink,1,true);
        text(252,163,76,s.saving?tr(L"保存中",L"Saving"):s.busy?tr(L"停止录屏",L"Stop"):tr(L"开始录屏",L"Record"),13,s.busy?red:ink,1,true);
        c.box(361,160,6,6,3,wireDot);
        text(372,163,87,s.online?tr(L"Wire 测速",L"Test Wire"):tr(L"Wire 配对…",L"Pair Wire…"),13,ink,1,true);
        auto key=[&](int x,int w,const wstring& keys,const wchar_t* name){
            c.box(x,197,w,22,5,edge);c.box(x+1,198,w-2,20,4,subtle);
            text(x,208,w,keys,11,muted,1);text(x+w+6,208,91,name,12,muted);
        };
        if(!s.paused){key(53,80,s.shortcut,tr(L"截图",L"Capture"));key(201,78,tr(L"按住 1.2s",L"Hold 1.2s"),tr(L"录屏",L"Record"));
        key(340,80,L"Ctrl+Alt+S",tr(L"发送剪贴板",L"Send clipboard"));}else {
            auto option=[&](int id,int x,bool on,const wchar_t* label){
                if(highlight(id))c.box(x,192,152,32,8,hover);
                c.box(x+10,200,28,16,8,on?accent:0x87878D);
                c.box(x+(on?24:12),202,12,12,6,0xffffff);
                text(x+46,208,106,label,12,ink);
            };
            option(FloatControl,121,s.floating,tr(L"悬浮球",L"Floating button"));
            option(LoginControl,287,s.login,tr(L"登录时启动",L"Launch at login"));
        }
        text(48,257,300,tr(L"最近捕获",L"Recent captures"),12,muted,0,true);
        if(s.recent[0].path.empty())text(48,286,464,tr(L"截图和录屏保存后会显示在这里。",L"Saved screenshots and recordings will appear here."),12,muted);
        for(int i=0;i<2;i++){
            const auto& file=s.recent[i];if(file.path.empty())continue;
            int y=286+28*i;
            if(highlight(RecentFirst+i))c.box(40,y-14,480,28,7,hover);
            symbol(55,y,file.video,muted);
            text(70,y,267,file.name,12,ink);text(341,y,98,file.video?tr(L"录屏文件夹",L"Videos"):tr(L"截图文件夹",L"Pictures"),11,muted);
            text(440,y,72,file.time,11,muted,2);
        }
        text(48,350,300,tr(L"快捷位置",L"Quick access"),12,muted,0,true);
        auto folderLink=[&](int id,int x,const wchar_t* name){
            int color=highlight(id)?accent:muted;
            c.box(x,373,7,5,1,color);c.box(x,375,14,10,2,color);c.box(x+1,376,12,8,1,paper);
            text(x+22,379,112,name,12,color);
        };
        folderLink(LocalShots,49,tr(L"截图文件夹",L"Screenshots"));folderLink(OpenMovies,190,tr(L"录屏文件夹",L"Recordings"));
        folderLink(Inbox,330,tr(L"Wire 收件箱",L"Wire inbox"));
    }else if(s.page==Page::settings){
        center(62,tr(L"设置",L"Settings"),20,ink,true);
        auto row=[&](int y,const wchar_t* label){
            text(48,y,197,label,13,ink,0,true);
            if(y<298)c.line(46,y+30,514,y+30,1,edge);
        };
        auto segment=[&](int id,int x,int y,int w,const wchar_t* label,bool selected){
            c.box(x,y-18,w,36,0,subtle);
            if(selected||highlight(id))c.box(x+2,y-16,w-4,32,7,selected?button:hover);
            text(x,y,w,label,12,selected?accent:muted,1,selected);
        };
        row(115,tr(L"截图等待时间",L"Screenshot delay"));
        const wchar_t* times[]={L"0.3 s",L"0.4 s",L"0.5 s",L"0.7 s"};
        for(int i=0;i<4;i++)segment(DelayStart+i,247+i*68,115,68,times[i],indexForDelay(s.delay)==i);
        row(176,tr(L"录屏范围",L"Recording area"));
        segment(WindowMode,247,176,136,tr(L"锁定窗口",L"Window"),s.lockWindow);
        segment(RegionMode,383,176,136,tr(L"屏幕区域",L"Region"),!s.lockWindow);
        row(237,tr(L"系统声音和麦克风",L"System audio & mic"));
        c.box(469,225,44,24,12,s.sound?green:0x98989D);c.box(s.sound?491:471,227,20,20,10,0xFFFFFF);
        row(298,tr(L"外观",L"Appearance"));
        segment(ThemeStart,247,298,90,tr(L"跟随系统",L"System"),s.theme==0);
        segment(ThemeStart+1,337,298,91,tr(L"浅色",L"Light"),s.theme==1);
        segment(ThemeStart+2,428,298,91,tr(L"深色",L"Dark"),s.theme==2);
        text(48,369,155,tr(L"检查更新",L"Check for updates"),13,accent);
        text(216,369,145,L"3.3.0" HOLDSHOT_SUFFIX,12,muted,1);
        text(419,369,95,tr(L"退出",L"Quit"),13,red,2);
    }else if(s.page==Page::wire){
        center(79,L"HoldShot Wire",23,ink,true);center(123,wire,15,s.online?green:muted,true);
        center(162,s.wireEnabled?s.wire:tr(L"开启后可与 Mac 配对",L"Enable Wire to pair with a Mac"),13,muted);center(199,s.rtt,14,ink);
        surface(WireSwitch,78,237,194,40);surface(WirePing,288,237,194,40);
        text(78,257,194,s.wireEnabled?tr(L"关闭 Wire",L"Disable Wire"):tr(L"开启 Wire",L"Enable Wire"),13,ink,1,true);
        text(288,257,194,tr(L"测速",L"Test connection"),13,s.online?accent:muted,1,true);
        center(322,tr(L"两端开启 Wire 后，请在 Mac 上发起配对。",L"Enable Wire on both devices, then pair from your Mac."),13,muted);
        center(349,tr(L"仅在两端显示的六位码一致时确认。",L"Confirm only when the six digits match."),13,muted);
    }else{
        center(64,tr(L"使用帮助",L"Help"),20,ink,true);
        auto tip=[&](int y,const wchar_t* label,const wstring& info){
            text(46,y,108,label,13,ink,0,true);text(157,y,366,info,12,muted);
        };
        tip(117,tr(L"截图",L"Capture"),s.shortcut+tr(L" 后直接拖动，或单击托盘图标。",L" then drag, or click the tray icon."));
        tip(163,tr(L"录屏",L"Record"),tr(L"点击开始录屏或按住 1.2 秒再拖动。",L"Click Record or hold for 1.2 s before dragging."));
        tip(209,tr(L"锁定窗口",L"Window"),tr(L"从目标窗口内部开始拖动，跨窗口请选屏幕区域。",L"Start inside one window. Use Region for multiple windows."));
        tip(255,tr(L"取消",L"Cancel"),tr(L"按 Esc 或点右键。倒计时期间可点取消。",L"Press Esc, right-click or cancel during countdown."));
        tip(301,L"Wire",tr(L"连接 Mac 后按 Ctrl+Alt+S 发送剪贴板。",L"After connecting, press Ctrl+Alt+S to send the clipboard."));
        tip(347,tr(L"更多",L"More"),tr(L"右键托盘图标可设置自动发送、解除配对。",L"Right-click the tray for auto-send and unpairing."));
    }
    c.line(0,414,W,414,1,edge);
    int gear=s.page==Page::settings||highlight(Prefs)?accent:muted;
    for(int i=0;i<8;i++){
        float a=i*0.78539816f;
        c.line(28+6*cos(a),432+6*sin(a),28+8*cos(a),432+8*sin(a),2,gear);
    }
    c.box(21,425,14,14,7,gear);c.box(23,427,10,10,5,paper);c.box(26,430,4,4,2,gear);
    text(47,432,36,L"?",16,s.page==Page::help||highlight(Help)?accent:muted,1,true);
    text(84,432,42,english?L"中":L"EN",12,highlight(Lang)?accent:muted,1,true);
    text(223,432,75,s.sound?tr(L"收音 开",L"Audio on"):tr(L"收音 关",L"Audio off"),11,highlight(QuickSound)||s.sound?accent:muted,2);
    c.line(310,427,310,437,1,edge);text(316,432,91,s.lockWindow?tr(L"锁定窗口",L"Window"):tr(L"屏幕区域",L"Region"),11,highlight(QuickMode)?accent:muted,1);
    c.line(415,427,415,437,1,edge);c.box(429,429,6,6,3,wireDot);text(442,432,115,wire,11,highlight(QuickWire)?accent:muted);
    for(auto a:controls)if(s.focus==a.id&&visibleControl(a.id,s))
        c.line(a.x+6,a.y+a.h-2,a.x+a.w-6,a.y+a.h-2,2,accent);
}
