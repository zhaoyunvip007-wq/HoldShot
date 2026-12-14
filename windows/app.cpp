#include "media.h"
#include <windowsx.h>
#include "blank.h"
using namespace std;
const wchar_t *title=L"HoldShot",*cls=L"HoldShot.Win11.Control",*panel=L"HoldShot.Win11.Guide";
constexpr int AUDIO=101,PAUSE=102,FOLDER=103,QUIT=104,TRAY=105,STOP=108,SHOW=109;
constexpr UINT Notify=WM_APP+1,Render=WM_APP+2,Take=WM_APP+3;
HINSTANCE instance;
HWND win,guide,bar,action,notice,audioButton,settingsButton;
std::unique_ptr<Frame> frozen;
Target target;
constexpr int ProtectFiles=811,CaptureOnce=812;
bool protectFiles=true,smartBlank=true;
constexpr int SmartBlank=813;
ULONGLONG allowUntil=0;
bool lockWindow=true,freezeAttempted=false;
wstring savedPath;
HFONT normal;
HICON icon;
HHOOK hook;
MouseHealth hookHealth;
constexpr ULONG_PTR ourReplay=0x48534f54; // HSOT
constexpr UINT versionQuery=WM_APP+20,RememberWindow=WM_APP+7;
WPARAM pressNumber=0;
constexpr LRESULT buildNumber=30002;
NOTIFYICONDATAW tray{};
UINT taskbar;
Gesture gesture;
Movie movie;
enum Mode{idle,snap,wait3,starting,recording,saving} state=idle;
bool sound=false,paused=false,closing=false,dirty=false,menuOpen=false;
int scale=96,delay=400;
int delays[4]={300,400,500,700};
RECT area{},screen{};
POINT pos{};
ULONGLONG since;
wstring progress,toast;
const COLORREF green=RGB(0,116,99),red=RGB(203,46,58),key=RGB(1,2,3);
int u(int n){return MulDiv(n,scale,96);}
void text(HDC d,wstring s,RECT r,COLORREF c,HFONT f,UINT flags=DT_LEFT|DT_SINGLELINE|DT_VCENTER){
    auto old=SelectObject(d,f);SetBkMode(d,TRANSPARENT);SetTextColor(d,c);
    DrawTextW(d,s.c_str(),-1,&r,flags|DT_NOPREFIX);SelectObject(d,old);
}
void fill(HDC d,RECT r,COLORREF c){
    auto b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);
}
int pref(const wchar_t* k,int def){
    DWORD v,n=sizeof(v);return RegGetValueW(HKEY_CURRENT_USER,L"Software\\HoldShot",k,RRF_RT_REG_DWORD,nullptr,&v,&n)==ERROR_SUCCESS?int(v):def;
}
void save(const wchar_t* k,DWORD v){RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\HoldShot",k,REG_DWORD,&v,sizeof(v));}
#include "style.h"
void show(){ui.help=false;syncUI();ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);}
void update(){
    const bool busy=state!=idle;
    syncUI();
    wstring tip=wstring(title)+L"  ·  "+(busy?progress:paused?tr(L"已暂停",L"Paused"):sound?tr(L"有声录屏",L"Audio on"):tr(L"纯视频",L"Muted"));
    wcsncpy_s(tray.szTip,tip.c_str(),_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&tray);
}
#include "relay.h"
void message(wstring s,int duration=2100,wstring file={}){
    toast=s;savedPath=file;
    bool automatic=false;relayButton=!file.empty()&&relayReady(automatic);
    if(relayButton&&automatic&&file.size()>4&&file.substr(file.size()-4)==L".png"&&relaySend(file)){
        relayButton=false;toast=tr(L"截图已提交传输",L"Screenshot queued");
    }
    auto style=GetWindowLongPtrW(notice,GWL_EXSTYLE);
    SetWindowLongPtrW(notice,GWL_EXSTYLE,file.empty()?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);
    int w=u((s.size()>10?385:205)+(relayButton?140:0)),h=u(42);
    SetWindowRgn(notice,CreateRoundRectRgn(0,0,w+1,h+1,u(32),u(32)),FALSE);
    SetWindowPos(notice,HWND_TOPMOST,(screen.left+screen.right-w)/2,screen.top+u(72),w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(notice,nullptr,FALSE);SetTimer(win,7,duration,nullptr);
}
void soundChange(bool set){
    if(state==saving||state==snap)return;
    sound=set;movie.sound=set;save(L"audio",sound);update();
    SetWindowTextW(audioButton,sound?tr(L"有声",L"Audio on"):tr(L"无声",L"Muted"));
}
void clearGuide(){
    KillTimer(win,1);ShowWindow(guide,SW_HIDE);gesture.pending=false;dirty=false;
}
void stop(){
    if(state==wait3){KillTimer(win,2);ShowWindow(bar,SW_HIDE);state=idle;message(tr(L"已取消",L"Cancelled"));}
    else if(state==starting||state==recording){
        movie.stop=true;state=saving;progress=tr(L"正在保存 MP4…",L"Saving MP4…");EnableWindow(action,FALSE);EnableWindow(audioButton,FALSE);InvalidateRect(bar,nullptr,FALSE);
    }
    update();
}
void barUpdate(){
    if(state==wait3){
        auto dt=GetTickCount64()-since;
        if(dt>=3000){
            state=starting;progress=tr(L"正在启动录屏…",L"Starting…");SetWindowTextW(action,tr(L"停止",L"Stop"));
            movie.error.clear();movie.file.clear();movie.completed=false;movie.stop=false;movie.sound=sound;
            try{movie.worker=thread(&Movie::run,&movie,win,area,target);}
            catch(...){movie.error=tr(L"无法启动录屏线程。",L"Could not start the recorder.");PostMessageW(win,DoneMsg,0,0);}
        }else progress=to_wstring(3-dt/1000)+tr(L" 秒",L" s");
    }else if(state==recording){
        auto sec=(GetTickCount64()-since)/1000;
        wchar_t s[60];swprintf(s,60,L"●  %02u:%02u",unsigned(sec/60),unsigned(sec%60));progress=s;
    }
    update();InvalidateRect(bar,nullptr,FALSE);
}
void launchVideo(){
    if(lockWindow&&!target.select(area)){
        state=idle;message(tr(L"窗口已关闭或不可用，请重新框选",L"Window unavailable. Select again."));return;
    }
    if(!lockWindow)target={};
    EnableWindow(audioButton,TRUE);
    SetWindowTextW(audioButton,sound?tr(L"有声",L"Audio on"):tr(L"无声",L"Muted"));
    SetWindowTextW(settingsButton,tr(L"设置",L"Settings"));
    if(area.right-area.left<64||area.bottom-area.top<64){state=idle;message(tr(L"请框选更大的录屏范围，至少 64 × 64 像素",L"Select at least 64 × 64 pixels"));return;}
    since=GetTickCount64();state=wait3;
    int w=u(376),h=u(52),y=screen.top+u(16);
    if(area.top<y+h&&area.bottom<screen.bottom-u(130))y=screen.bottom-u(120);
    EnableWindow(action,TRUE);SetWindowTextW(action,tr(L"取消",L"Cancel"));
    SetWindowRgn(bar,CreateRoundRectRgn(0,0,w+1,h+1,u(30),u(30)),FALSE);
    SetWindowPos(bar,HWND_TOPMOST,(screen.left+screen.right-w)/2,y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    barUpdate();SetTimer(win,2,200,nullptr);
}
bool freezeDisplay(){
    frozen.reset(new(std::nothrow) Frame(screen,screen.right-screen.left,screen.bottom-screen.top,true));
    if(frozen&&frozen->grab())return true;
    frozen.reset();
    message(tr(L"无法定格，请重试",L"Cannot freeze. Try again."));
    return false;
}
void constrainSelection(){
    pos.x=clamp(pos.x,screen.left,screen.right-1);
    pos.y=clamp(pos.y,screen.top,screen.bottom-1);
    area={min<LONG>(gesture.x,pos.x),min<LONG>(gesture.y,pos.y),max<LONG>(gesture.x,pos.x),max<LONG>(gesture.y,pos.y)};
}
void drawGuide(){
    dirty=false;
    if(!gesture.pending||gesture.tick(GetTickCount())==Gesture::held)return;
    if(gesture.mode==Gesture::photo&&!freezeAttempted){
        freezeAttempted=true;
        if(IsWindowVisible(notice)){ShowWindow(notice,SW_HIDE);DwmFlush();}
        if(!freezeDisplay())return;
        SetLayeredWindowAttributes(guide,0,255,LWA_ALPHA);
    }
    if(gesture.mode==Gesture::video){
        frozen.reset();
        SetLayeredWindowAttributes(guide,key,0,LWA_COLORKEY);
    }else if(!frozen)return;
    if(!IsWindowVisible(guide)){
        ShowWindow(notice,SW_HIDE);
        SetWindowPos(guide,HWND_TOPMOST,screen.left,screen.top,screen.right-screen.left,screen.bottom-screen.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    InvalidateRect(guide,nullptr,FALSE);
}
void queueGuide(){if(!dirty){dirty=true;PostMessageW(win,Render,0,0);}}
void replay(bool up){
    INPUT events[4]{};
    int n=0;
    auto add=[&](DWORD f,int x,int y){
        auto& e=events[n++];e.type=INPUT_MOUSE;e.mi.dwFlags=f;e.mi.dwExtraInfo=ourReplay;
        if(f&MOUSEEVENTF_MOVE){
            e.mi.dwFlags|=MOUSEEVENTF_ABSOLUTE|MOUSEEVENTF_VIRTUALDESK|MOUSEEVENTF_MOVE_NOCOALESCE;
            auto coord=[](int p,int start,int span){return LONG(((int64_t(p)-start)*65536+32768)/span);};
            e.mi.dx=coord(x,GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_CXVIRTUALSCREEN));
            e.mi.dy=coord(y,GetSystemMetrics(SM_YVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN));
        }
    };
    bool moved=gesture.x!=pos.x||gesture.y!=pos.y;
    if(moved)add(MOUSEEVENTF_MOVE,gesture.x,gesture.y);
    add(MOUSEEVENTF_LEFTDOWN,0,0);
    if(moved)add(MOUSEEVENTF_MOVE,pos.x,pos.y);
    if(up)add(MOUSEEVENTF_LEFTUP,0,0);
    SendInput(n,events,sizeof(INPUT));
}
// Only hit-test when the pointer could be on one of our visible controls.
// A covered settings window must not block the app in front of it.
bool onControl(POINT p){
    for(HWND control:{win,notice,bar}){
        RECT bounds{};
        if(!IsWindowVisible(control)||!GetWindowRect(control,&bounds)||!PtInRect(&bounds,p))
            continue;
        HWND hit=WindowFromPoint(p);
        if(hit&&(hit==control||IsChild(control,hit)))return true;
    }
    return false;
}
// Resolve the recording target separately, outside the mouse callback and
// before the guide appears. Missing window metadata never prevents a photo.
void rememberWindow(WPARAM number){
    if(number!=pressNumber||!gesture.pending||!lockWindow||IsWindowVisible(guide))return;
    HWND hit=GetAncestor(WindowFromPoint({gesture.x,gesture.y}),GA_ROOT);
    DWORD pid=0;RECT bounds{};
    if(!hit||!GetWindowThreadProcessId(hit,&pid)||pid==GetCurrentProcessId()||
       !GetWindowRect(hit,&bounds))return;
    if(number==pressNumber&&gesture.pending)target={hit,pid,bounds,{}};
}
LRESULT CALLBACK mouse(int code,WPARAM msg,LPARAM data){
    auto pass=[&]{return CallNextHookEx(nullptr,code,msg,data);};
    if(code>=0)hookHealth.seen=true;
    if(code<0||paused||state!=idle||menuOpen)return pass();
    auto& e=*(MSLLHOOKSTRUCT*)data;
    // Some input drivers synthesize mouse events. Ignore our own replay
    // and lower-integrity input without discarding every driver event.
    if((e.flags&LLMHF_LOWER_IL_INJECTED)||
       ((e.flags&LLMHF_INJECTED)&&e.dwExtraInfo==ourReplay))return pass();
    if(msg==WM_MOUSEWHEEL||msg==WM_MOUSEHWHEEL||msg==WM_RBUTTONDOWN)++Blank::epoch;
    if(msg==WM_LBUTTONDOWN){
        if(gesture.pending)clearGuide();
        const bool once=allowUntil>GetTickCount64();
        if(protectFiles&&!once){
            HWND hit=WindowFromPoint(e.pt);
            wchar_t clsName[128]{};
            HWND root=GetAncestor(hit,GA_ROOT);
            if(root)GetClassNameW(root,clsName,128);
            bool blank=smartBlank&&fileSurface(clsName)&&Blank::matches(root,hit,e.pt);
            ++Blank::epoch;
            if(!blank&&nativePress(clsName,protectFiles,once))return pass();
        }
        frozen.reset();freezeAttempted=false;
        bool modified=(GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_SHIFT)|
                       GetAsyncKeyState(VK_MENU)|GetAsyncKeyState(VK_LWIN)|GetAsyncKeyState(VK_RWIN))&0x8000;
        MONITORINFO m{};m.cbSize=sizeof(m);
        if(!GetMonitorInfoW(MonitorFromPoint(e.pt,MONITOR_DEFAULTTONEAREST),&m))return pass();
        if(!gesture.begin(e.pt.x,e.pt.y,e.time,delay,holdSlop(scale),modified,onControl(e.pt)))return pass();
        allowUntil=0;
        screen=m.rcMonitor;pos=e.pt;area={pos.x,pos.y,pos.x,pos.y};
        target={};++pressNumber;
        if(lockWindow)PostMessageW(win,RememberWindow,pressNumber,0);
        if(!SetTimer(win,1,16,nullptr)){gesture.pending=false;return pass();}
        return 1;
    }
    if(!gesture.pending||(msg!=WM_MOUSEMOVE&&msg!=WM_LBUTTONUP))return pass();
    bool up=msg==WM_LBUTTONUP;pos=e.pt;
    auto result=gesture.move(pos.x,pos.y,e.time,up);
    if(result==Gesture::replay){
        KillTimer(win,1);replay(up);return 1;
    }
    constrainSelection();
    if(up){
        KillTimer(win,1);
        state=snap;
        bool cancel=result==Gesture::cancel||area.right-area.left<6||area.bottom-area.top<6;
        PostMessageW(win,Take,cancel?0:result==Gesture::video?2:1,0);
    }else if(result!=Gesture::held)queueGuide();
    return up?1:pass();
}
void setHook(){
    Blank::active=smartBlank&&protectFiles&&!paused;++Blank::epoch;
    KillTimer(win,9);hookHealth={};
    if(hook){UnhookWindowsHookEx(hook);hook=nullptr;}
    if(!paused){
        hook=SetWindowsHookExW(WH_MOUSE_LL,mouse,instance,0);
        if(hook)SetTimer(win,9,180,nullptr);
        if(!hook){paused=true;MessageBoxW(win,tr(L"未能启用鼠标手势。请点右上角开关重试。",L"Could not enable gestures. Use the switch to retry."),title,MB_ICONWARNING);}
    }
    update();
}
void popup(){
    HMENU m=CreatePopupMenu();
    auto item=[&](int id,const wchar_t* s,int flags=0){AppendMenuW(m,MF_STRING|flags,id,s);};
    item(Lang,english?L"简体中文":L"English",state==idle?0:MF_GRAYED);
    item(SHOW,tr(L"手势与设置",L"Settings"));
    if(state==idle||state==wait3||state==recording||state==starting)
        item(AUDIO,tr(L"同时录制系统声音和麦克风",L"System audio and microphone"),sound?MF_CHECKED:0);
    if(state==idle){
        item(PAUSE,paused?tr(L"恢复手势",L"Resume"):tr(L"暂停手势",L"Pause"));
    }else if(state==wait3||state==recording||state==starting)item(STOP,state==wait3?tr(L"取消录屏",L"Cancel"):tr(L"停止并保存",L"Stop and save"));
    if(state==idle){
        item(ProtectFiles,tr(L"桌面和文件夹保留原生点击",L"Native desktop and Explorer clicks"),protectFiles?MF_CHECKED:0);
        if(protectFiles)item(SmartBlank,tr(L"空白处长按截图或录屏",L"Hold on empty file areas"),smartBlank?MF_CHECKED:0);
        if(protectFiles&&!paused)item(CaptureOnce,tr(L"允许下一次长按截图或录屏",L"Allow capture on next press"));
    }
    Relay::menu(m);item(FOLDER,tr(L"打开录屏文件夹",L"Open recordings"));AppendMenuW(m,MF_SEPARATOR,0,nullptr);item(QUIT,tr(L"退出",L"Quit"));
    POINT p;GetCursorPos(&p);SetForegroundWindow(win);menuOpen=true;
    int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);
    menuOpen=false;DestroyMenu(m);PostMessageW(win,WM_NULL,0,0);
    if(cmd==AUDIO)soundChange(!sound);else if(cmd)PostMessageW(win,WM_COMMAND,cmd,0);
}
LRESULT CALLBACK pane(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_NCHITTEST&&h==bar){POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)}; ScreenToClient(bar,&p); return p.x>=u(110)?HTCLIENT:HTCAPTION;}
    if(h==notice&&!savedPath.empty()){
        if(m==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        if(m==WM_LBUTTONUP){
            ShowWindow(notice,SW_HIDE);
            auto path=savedPath;savedPath.clear();
            RECT box{};GetClientRect(h,&box);
            if(relayButton&&GET_X_LPARAM(l)>=box.right-u(140)){
                message(relaySend(path)?tr(L"已提交传输",L"Queued"):tr(L"发送失败，请检查传输设置",L"Check transfer settings"));return 0;
            }
            auto item=ILCreateFromPathW(path.c_str());
            auto status=item?SHOpenFolderAndSelectItems(item,0,nullptr,0):E_FAIL;
            if(item)ILFree(item);
            if(FAILED(status))message(tr(L"无法定位文件",L"File unavailable"));
            return 0;
        }
    }
    if(m==WM_COMMAND&&LOWORD(w)==AUDIO){soundChange(!sound);return 0;}
    if(m==WM_COMMAND&&LOWORD(w)==SHOW){show();return 0;}
    if(m==WM_COMMAND&&LOWORD(w)==STOP){stop();return 0;}
    if(m==WM_CLOSE){if(h==bar)stop();return 0;}
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){
        PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
        if(h==guide){
            if(frozen)BitBlt(dc,0,0,frozen->w,frozen->h,frozen->dc,0,0,SRCCOPY);
            else fill(dc,r,key);
            bool vid=gesture.mode==Gesture::video;
            COLORREF c=vid?RGB(255,54,68):RGB(0,216,160);
            int x=pos.x-screen.left,y=pos.y-screen.top;
            RECT box=area;
            if(vid&&lockWindow)IntersectRect(&box,&area,&target.bounds);
            OffsetRect(&box,-screen.left,-screen.top);
            bool valid=gesture.locked&&box.right-box.left>=6&&box.bottom-box.top>=6;
            for(int i=0;i<2;i++){
                HPEN p=CreatePen(PS_SOLID,i?u(2):u(4),i?c:RGB(31,40,47));
                auto old=SelectObject(dc,p);auto br=SelectObject(dc,GetStockObject(NULL_BRUSH));
                if(valid)Rectangle(dc,box.left,box.top,box.right,box.bottom);
                MoveToEx(dc,x-u(14),y,nullptr);LineTo(dc,x+u(14),y);
                MoveToEx(dc,x,y-u(14),nullptr);LineTo(dc,x,y+u(14));
                SelectObject(dc,old);SelectObject(dc,br);DeleteObject(p);
            }
            int a=x+u(20),b=y+u(18),hwid=valid?u(198):vid||gesture.locked?u(70):u(184);
            if(a+hwid>r.right)a=max(2,x-hwid-u(20));if(b+u(40)>r.bottom)b=y-u(56);
            RECT hint{a,b,a+hwid,b+u(34)};
            auto hb=CreateSolidBrush(vid?red:green);auto ob=SelectObject(dc,hb);
            auto op=SelectObject(dc,GetStockObject(NULL_PEN));RoundRect(dc,hint.left,hint.top,hint.right,hint.bottom,u(22),u(22));
            SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(hb);
            wstring s=valid?to_wstring(box.right-box.left)+L" × "+to_wstring(box.bottom-box.top)+(vid?tr(L"   录屏",L"   Record"):tr(L"   截图",L"   Screenshot")):
                (vid?tr(L"录屏",L"Record"):gesture.locked?tr(L"截图",L"Screenshot"):tr(L"截图  ·  继续按住录屏",L"Screenshot  ·  Hold for video"));
            text(dc,s,hint,RGB(255,255,255),normal,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }else{
            fill(dc,r,RGB(37,37,40));r.left+=u(16);
            if(h==notice&&relayButton){
                RECT b=r;b.left=b.right-u(140);fill(dc,b,green);
                text(dc,tr(L"发送到 Mac  ›",L"Send to Mac  >"),b,RGB(255,255,255),normal,DT_VCENTER|DT_SINGLELINE|DT_CENTER);
                r.right=b.left;
            }
            if(h==bar)r.right=u(109);else r.right-=u(16);
            text(dc,h==bar?progress:toast,r,RGB(255,255,255),normal,DT_VCENTER|DT_SINGLELINE|DT_CENTER|DT_END_ELLIPSIS);
        }
        EndPaint(h,&ps);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
HWND child(HWND parent,const wchar_t *kind,const wchar_t* s,int id,int x,int y,int w,int h,DWORD style){
    auto c=CreateWindowExW(0,kind,s,WS_VISIBLE|WS_CHILD|style,u(x),u(y),u(w),u(h),parent,(HMENU)(UINT_PTR)id,instance,nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)normal,TRUE);return c;
}
void init(){
    english=pref(L"english",0)==1;
    auto font=[](int size,int weight){return CreateFontW(-u(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");};
    normal=font(14,400);
    sound=pref(L"audio",0)==1;lockWindow=pref(L"lockWindow",1)==1;
    protectFiles=pref(L"ProtectFiles",1)!=0;
    smartBlank=pref(L"SmartBlank",1)!=0;
    delay=delays[clamp(pref(L"time",1),0,3)];
    for(auto a:controls){
        HWND btn=child(win,L"BUTTON",a.name,a.id,a.x,a.y,a.w,a.h,BS_OWNERDRAW|WS_TABSTOP);
        SetWindowSubclass(btn,hoverControl,1,0);
    }
    layoutUI();
    auto make=[](DWORD flags){return CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|flags,panel,L"",WS_POPUP|WS_CLIPCHILDREN,0,0,0,0,nullptr,nullptr,instance,nullptr);};
    guide=make(WS_EX_LAYERED|WS_EX_TRANSPARENT);
    SetLayeredWindowAttributes(guide,key,0,LWA_COLORKEY);
    bar=make(0);notice=make(WS_EX_LAYERED|WS_EX_TRANSPARENT);SetLayeredWindowAttributes(notice,0,242,LWA_ALPHA);
    SetWindowDisplayAffinity(bar,0x11);
    audioButton=child(bar,L"BUTTON",L"",AUDIO,111,9,80,34,BS_PUSHBUTTON);
    settingsButton=child(bar,L"BUTTON",L"",SHOW,195,9,81,34,BS_PUSHBUTTON);
    SetWindowDisplayAffinity(notice,0x11);
    action=child(bar,L"BUTTON",tr(L"停止",L"Stop"),STOP,280,9,84,34,BS_PUSHBUTTON);
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize=sizeof(tray);tray.uID=TRAY;tray.hWnd=win;tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;tray.hIcon=icon;tray.uCallbackMessage=Notify;
    wcscpy_s(tray.szTip,title);
    Shell_NotifyIconW(NIM_ADD,&tray);
    setHook();
}
LRESULT CALLBACK mainWindow(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==versionQuery)return buildNumber;
    if(taskbar&&m==taskbar){
        Shell_NotifyIconW(NIM_ADD,&tray);++Blank::epoch;hookHealth.reconnect=true;return 0;
    }
    switch(m){
    case RememberWindow:rememberWindow(w);return 0;
    case WM_POWERBROADCAST:
        if(w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND){
            if(gesture.pending){clearGuide();frozen.reset();}
            ++Blank::epoch;hookHealth.reconnect=true;
        }
        return TRUE;
    case WM_DISPLAYCHANGE:
        if(gesture.pending){clearGuide();frozen.reset();}
        ++Blank::epoch;hookHealth.reconnect=true;
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:paintPanel();return 0;
    case WM_DRAWITEM:paintControl((DRAWITEMSTRUCT*)l);return TRUE;
    case WM_NCCALCSIZE:return 0;
    case WM_NCACTIVATE:return DefWindowProcW(h,m,w,-1);
    case WM_NCHITTEST:{
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);
        if(p.y<u(76)&&p.x<u(289))return HTCAPTION;
        return HTCLIENT;
    }
    case WM_NCLBUTTONDBLCLK:return 0;
    case WM_DPICHANGED:{
        scale=HIWORD(w);auto r=(RECT*)l;
        SetWindowPos(h,nullptr,r->left,r->top,u(W),u(H),SWP_NOZORDER|SWP_NOACTIVATE);
        if(audioButton)SetWindowPos(audioButton,nullptr,u(111),u(9),u(80),u(34),SWP_NOZORDER|SWP_NOACTIVATE);
        if(settingsButton)SetWindowPos(settingsButton,nullptr,u(195),u(9),u(81),u(34),SWP_NOZORDER|SWP_NOACTIVATE);
        if(action)SetWindowPos(action,nullptr,u(280),u(9),u(84),u(34),SWP_NOZORDER|SWP_NOACTIVATE);
        if(bar && IsWindowVisible(bar)){
            SetWindowRgn(bar,CreateRoundRectRgn(0,0,u(376)+1,u(52)+1,u(30),u(30)),FALSE);
            SetWindowPos(bar,nullptr,0,0,u(376),u(52),SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
        }
        layoutUI();return 0;
    }
    case Relay::finished: Relay::note(w?L"录屏已投递":L"发送失败");return 0;
    case WM_HOTKEY:if(w==Relay::send)Relay::fromClipboard();return 0;
    case WM_CLOSE:ShowWindow(win,SW_HIDE);return 0;
    case Notify: if(l==NIN_BALLOONUSERCLICK){Relay::reveal();return 0;}
        if(l==WM_RBUTTONUP)popup();else if(l==WM_LBUTTONUP)show();
        return 0;
    case WM_COMMAND: if(Relay::command(LOWORD(w)))return 0;
        if(HIWORD(w)==BN_CLICKED&&LOWORD(w)>=DelayStart&&LOWORD(w)<DelayStart+4&&state==idle){
            int i=LOWORD(w)-DelayStart;save(L"time",i);delay=delays[i];syncUI();return 0;
        }
        switch(LOWORD(w)){
        case ProtectFiles:
            protectFiles=!protectFiles;allowUntil=0;save(L"ProtectFiles",protectFiles);
            ++Blank::epoch;Blank::active=smartBlank&&protectFiles&&!paused;break;
        case SmartBlank:
            smartBlank=!smartBlank;save(L"SmartBlank",smartBlank);
            ++Blank::epoch;Blank::active=smartBlank&&protectFiles&&!paused;break;
        case CaptureOnce:
            allowUntil=GetTickCount64()+15000;
            message(tr(L"15 秒内长按一次，截图或录屏",L"Hold within 15 seconds to capture"),1800);break;
        case Lang:if(state==idle){english=!english;save(L"english",english);update();}break;
        case Help:ui.help=!ui.help;ui.hover=-1;syncUI();break;
        case HideApp:case IDCANCEL:
            if(ui.help){ui.help=false;syncUI();}else ShowWindow(win,SW_HIDE);break;
        case MainToggle:if(state!=idle){stop();break;}[[fallthrough]];
        case PAUSE:if(state==idle){clearGuide();frozen.reset();paused=!paused;setHook();}break;
        case ExitApp: [[fallthrough]];
        case QUIT:
            if(state==starting||state==recording||state==saving){closing=true;stop();}
            else DestroyWindow(win);
            break;
        case WindowMode:case RegionMode:
            if(state==idle&&!gesture.pending){lockWindow=LOWORD(w)==WindowMode;save(L"lockWindow",lockWindow);syncUI();}break;
        case AudioSwitch:soundChange(!sound);break;
        case OpenMovies:PostMessageW(win,WM_COMMAND,FOLDER,0);break;

        case SHOW:show();break;
        case FOLDER:{auto dir=folder();if(!dir.empty())ShellExecuteW(win,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);else MessageBoxW(win,tr(L"无法打开视频文件夹。",L"Cannot open the Videos folder."),title,MB_ICONWARNING);break;}
        case STOP:stop();break;
        }return 0;
    case WM_TIMER: if(w==33){if(!gesture.pending&&state!=snap)Relay::schedule();return 0;}
        if(w==9&&hook&&!paused){
            POINT p{};
            bool ready=state==idle&&!menuOpen&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000);
            if(GetCursorPos(&p)&&hookHealth.check(p.x,p.y,ready,gesture.pending)){
                clearGuide();frozen.reset();setHook();
            }
        }
        if(w==1&&gesture.pending){
            auto old=gesture.mode;
            if(gesture.tick(GetTickCount())!=old||(!freezeAttempted&&gesture.mode==Gesture::photo))
                drawGuide();
        }
        if(w==2)barUpdate();
        if(w==7){KillTimer(win,7);ShowWindow(notice,SW_HIDE);}
        return 0;
    case Render:drawGuide();return 0;
    case Take:
        clearGuide();
        if(w==0)state=idle;
        if(w==1){
            // A short drag can finish before the queued paint or first timer.
            // Never re-grab after a freeze attempt, even if it failed.
            if(!freezeAttempted&&!frozen){
                ShowWindow(notice,SW_HIDE);DwmFlush();freezeDisplay();
            }
            wstring saved;
            bool copied=frozen&&snapshot(win,area,*frozen,saved);
            state=idle;
            if(!saved.empty())message(copied?tr(L"已复制 · 点击定位图片",L"Copied · Show in Explorer"):
                                            tr(L"已保存 · 点击定位图片",L"Saved · Show in Explorer"),3500,saved);
            else message(copied?tr(L"已复制，图片保存失败",L"Copied. Save failed."):
                                tr(L"截图失败，请重试",L"Capture failed. Try again."),3500);
        }else if(w==2)launchVideo();
        frozen.reset();return 0;
    case AudioError:
        if(!movie.sound){
            sound=false;save(L"audio",0);SetWindowTextW(audioButton,tr(L"无声",L"Muted"));update();
            message(tr(L"收音失败，已静音。请检查麦克风权限",L"Muted. Check audio devices and mic access."),5000);
        }
        return 0;
    case BeginMsg:if(state==starting){since=GetTickCount64();state=recording;barUpdate();}return 0;
    case DoneMsg:{
        if(movie.worker.joinable())movie.worker.join();
        KillTimer(win,2);ShowWindow(bar,SW_HIDE);state=idle;update();
        if(!movie.error.empty())MessageBoxW(win,movie.error.c_str(),title,MB_ICONWARNING|MB_TOPMOST);
        if(movie.completed)message(tr(L"录屏已保存 · 点击定位视频",L"Saved · Show video in Explorer"),5600,movie.file);
        if(closing)DestroyWindow(win);return 0;
    }
    case WM_DESTROY: Relay::stop();if(Relay::copier.joinable())Relay::copier.join();
        if(hook)UnhookWindowsHookEx(hook);
        Shell_NotifyIconW(NIM_DELETE,&tray);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\HoldShot.Win.SingleInstance.v1");
    if(mutex&&GetLastError()==ERROR_ALREADY_EXISTS){
        auto h=FindWindowW(cls,nullptr);
        DWORD_PTR active=0;
        if(h){
            ShowWindowAsync(h,SW_RESTORE);SetForegroundWindow(h);
            SendMessageTimeoutW(h,versionQuery,0,0,SMTO_ABORTIFHUNG,700,&active);
        }
        if(active!=buildNumber){
            english=pref(L"english",0)==1;
            MessageBoxW(nullptr,tr(L"已有其他版本运行或未响应。请先保存录屏，从托盘退出原程序，再打开 HoldShot 3.0.2。",
                L"Another version is running or not responding. Save any recording, quit from the tray, and reopen HoldShot 3.0.2."),title,MB_ICONINFORMATION|MB_TOPMOST);
        }
        CloseHandle(mutex);return 0;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
    ULONG_PTR token=0;Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    instance=inst;scale=GetDpiForSystem();
    icon=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,128,128,0);
    WNDCLASSW wc{};wc.hInstance=inst;wc.hIcon=icon;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpfnWndProc=mainWindow;wc.lpszClassName=cls;RegisterClassW(&wc);
    wc.lpfnWndProc=pane;wc.lpszClassName=panel;RegisterClassW(&wc);
    DWORD flags=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    int width=u(W),height=u(H);
    win=CreateWindowExW(0,cls,title,flags,(GetSystemMetrics(SM_CXSCREEN)-width)/2,(GetSystemMetrics(SM_CYSCREEN)-height)/2,width,height,nullptr,nullptr,inst,nullptr);
    if(!win)return 1;
    DWORD round=2;DwmSetWindowAttribute(win,33,&round,sizeof(round));
    MARGINS margin{1,1,1,1};DwmExtendFrameIntoClientArea(win,&margin);
    SetPropW(win,L"MWRelayNative",reinterpret_cast<HANDLE>(1));init();Blank::start();Relay::initRelay();if(!wcsstr(GetCommandLineW(),L"--login"))ShowWindow(win,SW_SHOW);UpdateWindow(win);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE && (msg.hwnd==win||IsChild(win,msg.hwnd))){
            PostMessageW(win,WM_COMMAND,IDCANCEL,0);continue;
        }
        if(IsWindowVisible(win)&&IsDialogMessageW(win,&msg))continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    Blank::stop();
    if(movie.worker.joinable()){movie.stop=true;movie.worker.join();}
    if(mutex)CloseHandle(mutex);
    disposeBuffer();Gdiplus::GdiplusShutdown(token);CoUninitialize();return 0;
}
