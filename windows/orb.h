#pragma once
namespace Orb {
constexpr int visibility=FloatControl,login=LoginControl;
HWND button=nullptr;
bool visible=true,drag=false,hover=false,pressed=false;
POINT anchor{},origin{};
constexpr wchar_t runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
wstring command(){
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    return n&&n<32768?L"\""+wstring(path,n)+L"\" --login":L"";
}
bool registered(){
    wchar_t value[32784];DWORD size=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"HoldShot",RRF_RT_REG_SZ,nullptr,value,&size)==ERROR_SUCCESS&&command()==value;
}
bool setLogin(bool enable){
    auto s=command();if(s.empty())return false;
    return (enable?RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"HoldShot",REG_SZ,s.c_str(),DWORD((s.size()+1)*sizeof(wchar_t))):
        RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"HoldShot"))==ERROR_SUCCESS;
}
void place(int x,int y,bool snap){
    MONITORINFO mi{sizeof(mi)};
    if(!GetMonitorInfoW(MonitorFromPoint({x,y},MONITOR_DEFAULTTONEAREST),&mi))return;
    auto r=mi.rcWork;int n=u(36),gap=u(8);
    int left=r.left+gap,right=max(left,int(r.right)-gap-n);
    x=clamp(x,left,right);y=clamp(y,int(r.top)+gap,max(int(r.top)+gap,int(r.bottom)-gap-n));
    if(snap){
        x=x-left<right-x?left:right;
        save(L"OrbX",x);save(L"OrbY",y);
    }
    SetWindowPos(button,HWND_TOPMOST,x,y,n,n,SWP_NOACTIVATE);
    SetWindowRgn(button,CreateEllipticRgn(0,0,n+1,n+1),TRUE);
}
void restore(){
    place(pref(L"OrbX",GetSystemMetrics(SM_CXSCREEN)-u(48)),pref(L"OrbY",GetSystemMetrics(SM_CYSCREEN)/2),true);
}
void sync(){
    if(!button)return;
    bool show=visible&&!armed&&!gesture.pending&&state==idle;
    if(show!=bool(IsWindowVisible(button)))ShowWindow(button,show?SW_SHOWNOACTIVATE:SW_HIDE);
}
void fade(){
    SetLayeredWindowAttributes(button,0,hover||pressed?255:112,LWA_ALPHA);
    InvalidateRect(button,nullptr,FALSE);
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        GetCursorPos(&anchor);{RECT r{};GetWindowRect(h,&r);origin={r.left,r.top};}
        pressed=true;drag=false;SetCapture(h);fade();return 0;
    case WM_MOUSEMOVE:{
        if(!hover){hover=true;TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);fade();}
        if(pressed){
            POINT p{};GetCursorPos(&p);int dx=p.x-anchor.x,dy=p.y-anchor.y;
            drag=drag||max(abs(dx),abs(dy))>u(5);
            if(drag)place(origin.x+dx,origin.y+dy,false);
        }
        return 0;
    }
    case WM_MOUSELEAVE:hover=false;fade();return 0;
    case WM_CAPTURECHANGED:pressed=false;fade();return 0;
    case WM_LBUTTONUP:{
        if(!pressed)return 0;
        ReleaseCapture();
        if(drag){RECT r{};GetWindowRect(h,&r);place(r.left,r.top,true);}
        else SendMessageW(win,WM_COMMAND,PAUSE,0);
        return 0;
    }
    case WM_RBUTTONUP:popup();return 0;
    case WM_TIMER:sync();return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
        Surface c(dc,scale);
        c.box(0,0,36,36,18,paused?0x73777F:0x086BDD);
        Gdiplus::Pen pen(Surface::color(0xffffff),2.2f);
        pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);
        c.g.DrawArc(&pen,10.f,10.f,16.f,16.f,-52.f,284.f);
        c.line(18,8,18,17,2.2f,0xffffff);
        EndPaint(h,&ps);return 0;
    }}
    return DefWindowProcW(h,m,w,l);
}
void create(){
    ui.login=registered();ui.floating=visible=pref(L"Floating",1)!=0;
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=L"HoldShot.Float";
    wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
    button=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"HoldShot",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(!button)return;
    SetWindowDisplayAffinity(button,0x11);restore();fade();sync();SetTimer(button,1,180,nullptr);
}
void mode(bool standby){
    KillTimer(win,Observe);UnregisterHotKey(win,813);
    if(Relay::hot){UnregisterHotKey(win,Relay::send);Relay::hot=false;}
    paused=standby;
    if(!paused&&!SetTimer(win,Observe,16,nullptr))paused=true;
    ui.shortcut=tr(L"悬浮球",L"Bubble");
    if(!paused){
        if(RegisterHotKey(win,813,MOD_ALT|MOD_NOREPEAT,'Q'))ui.shortcut=L"Alt+Q";
        else if(RegisterHotKey(win,813,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'A'))ui.shortcut=L"Ctrl+Alt+A";
        if(Relay::enabled)Relay::hot=RegisterHotKey(win,Relay::send,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'S');
    }
    if(button)fade();
    update();
}
}
