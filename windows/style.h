#pragma once
#include <objidl.h>
#include <gdiplus.h>
#include "ui.h"
struct Surface {
    Gdiplus::Graphics g;
    Gdiplus::FontFamily family{L"Microsoft YaHei UI"};
    Surface(HDC dc,int dpi):g(dc){
        g.SetPageUnit(Gdiplus::UnitPixel);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(dpi/96.f,dpi/96.f);
    }
    static Gdiplus::Color color(int rgb){return Gdiplus::Color(0xff000000U|unsigned(rgb));}
    void box(float x,float y,float w,float h,float r,int rgb){
        Gdiplus::SolidBrush b(color(rgb));
        if(r==0){g.FillRectangle(&b,x,y,w,h);return;}
        float d=2*r;
        if(w==d&&h==d){g.FillEllipse(&b,x,y,w,h);return;}
        Gdiplus::GraphicsPath p;
        p.AddArc(x,y,d,d,180.f,90.f);
        p.AddArc(x+w-d,y,d,d,270.f,90.f);
        p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);
        p.AddArc(x,y+h-d,d,d,90.f,90.f);
        p.CloseFigure();g.FillPath(&b,&p);
    }
    void line(float x,float y,float a,float b,float w,int rgb){
        Gdiplus::Pen p(color(rgb),w);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&p,x,y,a,b);
    }
    void label(int x,int cy,int width,const wstring& s,int size,int rgb,int align,bool bold){
        Gdiplus::Font font(family.IsAvailable()?&family:Gdiplus::FontFamily::GenericSansSerif(),
                           float(size),bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush b(color(rgb));
        Gdiplus::StringFormat fmt(Gdiplus::StringFormatFlagsNoWrap);
        fmt.SetAlignment((Gdiplus::StringAlignment)align);fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g.DrawString(s.c_str(),-1,&font,Gdiplus::RectF(float(x),float(cy-16),float(width),32.f),&fmt,&b);
    }
    void logo(int,int,int){} // Draw the original icon at native resolution after GDI+ flushes.
};
ViewState ui;
HDC buffer=nullptr;
HGDIOBJ previous=nullptr;
HBITMAP pixels=nullptr;
bool repaint=true;
DWORD* surfaceBits=nullptr;
void disposeBuffer(){
    if(buffer){SelectObject(buffer,previous);DeleteObject(pixels);DeleteDC(buffer);buffer=nullptr;}
}
void render(HDC dc){
    if(!buffer){
        buffer=CreateCompatibleDC(dc);
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=u(W);info.bmiHeader.biHeight=-u(H);info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        pixels=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&surfaceBits,nullptr,0);previous=SelectObject(buffer,pixels);repaint=true;
    }
    if(!repaint)return;
    repaint=false;
    {Surface painter(buffer,scale);scene(painter,ui);}
    GdiFlush();
    if(surfaceBits)for(int i=0;i<u(W)*u(H);i++){
        DWORD rgb=surfaceBits[i]&0xffffff;
        surfaceBits[i]=rgb|0xff000000;
    }
}
void refreshUI(){
    repaint=true;
    RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
void layoutUI(){
    for(auto a:controls){
        HWND b=GetDlgItem(win,a.id);
        SetWindowPos(b,nullptr,u(a.x),u(a.y),u(a.x+a.w)-u(a.x),u(a.y+a.h)-u(a.y),SWP_NOZORDER|SWP_NOACTIVATE);
    }
    disposeBuffer();refreshUI();
}
void applyTheme(){
    DWORD light=1,n=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&n);
    ui.dark=ui.theme==2||(ui.theme==0&&!light);
    BOOL dark=ui.dark;
    DwmSetWindowAttribute(win,20,&dark,sizeof(dark));
    refreshUI();
}
void refreshRecent(){
    if(state!=idle)return; // Never list an in-progress MP4.
    ui.recent[0]={};ui.recent[1]={};
    for(bool video:{false,true}){
        auto dir=folder(video?FOLDERID_Videos:FOLDERID_Pictures);
        if(dir.empty())continue;
        WIN32_FIND_DATAW data{};
        auto pattern=dir+(video?L"\\HoldShot *.mp4":L"\\HoldShot *.png");
        HANDLE search=FindFirstFileW(pattern.c_str(),&data);
        if(search==INVALID_HANDLE_VALUE)continue;
        do{
            if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_REPARSE_POINT))continue;
            if(!data.nFileSizeHigh&&!data.nFileSizeLow)continue;
            const auto ft=data.ftLastWriteTime;
            uint64_t stamp=(uint64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
            if(stamp<=ui.recent[1].stamp)continue;
            FILETIME local{};SYSTEMTIME t{};
            if(!FileTimeToLocalFileTime(&ft,&local)||!FileTimeToSystemTime(&local,&t))continue;
            wchar_t time[32];swprintf(time,32,L"%02u/%02u %02u:%02u",t.wMonth,t.wDay,t.wHour,t.wMinute);
            ui.add({dir+L"\\"+data.cFileName,data.cFileName,time,video,stamp});
        }while(FindNextFileW(search,&data));
        FindClose(search);
    }
}
void syncUI(){
    ui.lockWindow=lockWindow;ui.sound=sound;ui.delay=delay;ui.paused=paused;ui.busy=state!=idle;ui.saving=state==saving;
    ui.status=state==recording?progress.substr(0,8):state==wait3?tr(L"倒计时",L"Countdown"):state==saving?tr(L"保存中",L"Saving"):tr(L"准备中",L"Starting");
    for(auto a:controls){
        HWND b=GetDlgItem(win,a.id);
        if(!b)continue;
        bool on=visibleControl(a.id,ui);
        if(bool(GetWindowLongPtrW(b,GWL_STYLE)&WS_VISIBLE)!=on)ShowWindow(b,on?SW_SHOWNOACTIVATE:SW_HIDE);
        EnableWindow(b,allowedControl(a.id,ui));
    }
    SetDlgItemTextW(win,WindowMode,tr(L"锁定窗口",L"Window"));
    SetDlgItemTextW(win,RegionMode,tr(L"屏幕区域",L"Region"));
    SetDlgItemTextW(win,Lang,english?L"简体中文":L"English");
    SetDlgItemTextW(win,OpenMovies,tr(L"打开录屏文件夹",L"Open recordings"));
    SetDlgItemTextW(win,CaptureOnce,tr(L"立即截图",L"Capture"));
    SetDlgItemTextW(win,ExitApp,tr(L"退出",L"Quit"));
    const wchar_t* labels[]={tr(L"截图等待 0.3 秒",L"Capture after 0.3 s"),tr(L"截图等待 0.4 秒",L"Capture after 0.4 s"),tr(L"截图等待 0.5 秒",L"Capture after 0.5 s"),tr(L"截图等待 0.7 秒",L"Capture after 0.7 s")};
    for(int i=0;i<4;i++)SetDlgItemTextW(win,DelayStart+i,labels[i]);
    SetDlgItemTextW(win,MainToggle,ui.busy?tr(L"停止录屏",L"Stop"):paused?tr(L"开启手势",L"Enable"):tr(L"暂停手势",L"Pause"));
    SetDlgItemTextW(win,AudioSwitch,sound?tr(L"关闭系统声音和麦克风",L"Disable system audio and mic"):tr(L"开启系统声音和麦克风",L"Enable system audio and mic"));
    SetDlgItemTextW(win,FloatControl,tr(L"悬浮球",L"Floating button"));
    SetDlgItemTextW(win,LoginControl,tr(L"登录时启动",L"Launch at login"));
    SetDlgItemTextW(win,QuickSound,sound?tr(L"关闭收音",L"Mute"):tr(L"开启收音",L"Enable audio"));
    SetDlgItemTextW(win,QuickMode,lockWindow?tr(L"切换到屏幕区域",L"Use region"):tr(L"切换到锁定窗口",L"Use window"));
    SetDlgItemTextW(win,QuickWire,ui.wireEnabled?tr(L"关闭 Wire",L"Disable Wire"):tr(L"开启 Wire",L"Enable Wire"));
    SetDlgItemTextW(win,WirePanel,ui.online?tr(L"Wire 测速",L"Test Wire"):tr(L"Wire 配对",L"Pair Wire"));
    SetDlgItemTextW(win,Help,tr(L"使用帮助",L"Help"));
    SetDlgItemTextW(win,Prefs,tr(L"设置",L"Settings"));
    SetDlgItemTextW(win,BackHome,tr(L"返回",L"Back"));
    SetDlgItemTextW(win,LocalShots,tr(L"截图文件夹",L"Screenshots"));
    SetDlgItemTextW(win,Inbox,tr(L"Wire 收件箱",L"Wire inbox"));
    SetDlgItemTextW(win,CheckVersion,tr(L"检查更新",L"Check for updates"));
    SetDlgItemTextW(win,ThemeStart,tr(L"跟随系统",L"System"));
    SetDlgItemTextW(win,ThemeStart+1,tr(L"浅色",L"Light"));
    SetDlgItemTextW(win,ThemeStart+2,tr(L"深色",L"Dark"));
    SetDlgItemTextW(win,RecordOnce,ui.busy?tr(L"停止录屏",L"Stop"):tr(L"开始录屏",L"Record"));
    SetDlgItemTextW(win,WireSwitch,ui.wireEnabled?tr(L"关闭 Wire",L"Disable Wire"):tr(L"开启 Wire",L"Enable Wire"));
    SetDlgItemTextW(win,WirePing,tr(L"测速",L"Test connection"));
    for(int i=0;i<2;i++)SetDlgItemTextW(win,RecentFirst+i,ui.recent[i].name.c_str());
    SetDlgItemTextW(win,HideApp,tr(L"收起到任务栏",L"Hide to tray"));
    refreshUI();
}
LRESULT CALLBACK hoverControl(HWND b,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    int id=GetDlgCtrlID(b);
    switch(m){
    case WM_SETCURSOR:SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
    case WM_MOUSEMOVE:if(ui.hover!=id){
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,b,0};TrackMouseEvent(&t);
        ui.hover=id;refreshUI();
        }break;
    case WM_MOUSELEAVE:if(ui.hover==id){ui.hover=-1;refreshUI();}break;
    case WM_LBUTTONDOWN:ui.down=id;ui.focus=-1;refreshUI();break;
    case WM_CAPTURECHANGED:case WM_LBUTTONUP:ui.down=-1;refreshUI();break;
    case WM_SETFOCUS:if(GetKeyState(VK_TAB)&0x8000){ui.focus=id;refreshUI();}break;
    case WM_KILLFOCUS:ui.focus=-1;refreshUI();break;
    }
    return DefSubclassProc(b,m,w,l);
}
void paintPanel(){
    PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);
    render(dc);BitBlt(dc,0,0,u(W),u(H),buffer,0,0,SRCCOPY);
    EndPaint(win,&ps);
}
void paintControl(DRAWITEMSTRUCT* d){
    POINT origin{0,0};MapWindowPoints(d->hwndItem,win,&origin,1);
    render(d->hDC);
    BitBlt(d->hDC,0,0,d->rcItem.right,d->rcItem.bottom,buffer,origin.x,origin.y,SRCCOPY);
}
