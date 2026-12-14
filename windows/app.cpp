#include "media.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windowsx.h>
#include <robuffer.h>
#include <winstring.h>
#include <windows.storage.streams.h>
using namespace std;
const wchar_t *title=L"HoldShot",*cls=L"HoldShot.Win11.Control",*panel=L"HoldShot.Win11.Guide";
constexpr int AUDIO=101,PAUSE=102,FOLDER=103,QUIT=104,TRAY=105,STOP=108,SHOW=109;
constexpr UINT Notify=WM_APP+1,Take=WM_APP+3;
HINSTANCE instance;
HWND win,guide,bar,action,notice,audioButton,settingsButton;
std::unique_ptr<Frame> frozen;
Target target;
HoldObserver hold;
constexpr int Observe=37;
HWND selector=nullptr;
bool armed=false,quick=false;
bool lockWindow=true,freezeAttempted=false;
wstring savedPath;
HFONT normal;
HICON icon;
constexpr UINT versionQuery=WM_APP+20;
constexpr LRESULT buildNumber=30100;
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
    wstring tip=wstring(title)+L"  ·  "+(busy?progress:paused?tr(L"已暂停",L"Paused"):tr(L"长按左键框选 · 单击图标直接截图",L"Hold to capture or click here to select"));
    wcsncpy_s(tray.szTip,tip.c_str(),_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&tray);
}
#include "relay.h"
#include "update.h"
void message(wstring s,int duration=2100,wstring file={},bool autoAllowed=false);
#include "card.h"
void message(wstring s,int duration,wstring file,bool autoAllowed){
    toast=s;savedPath=file;
    bool automatic=false;relayButton=!file.empty()&&relayReady(automatic);
    if(autoAllowed&&relayButton&&automatic&&file.size()>4&&file.substr(file.size()-4)==L".png"&&relaySend(file)){
        relayButton=false;toast=tr(L"已发送，等待确认",L"Screenshot queued");
    }
    auto style=GetWindowLongPtrW(notice,GWL_EXSTYLE);
    SetWindowLongPtrW(notice,GWL_EXSTYLE,file.empty()?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);
    int w=u((s.size()>10?385:205)+(relayButton?140:0)),h=u(42);
    bool card=Card::active();
    MONITORINFO mi{};mi.cbSize=sizeof(mi);mi.rcWork=screen;GetMonitorInfoW(MonitorFromRect(&screen,MONITOR_DEFAULTTONEAREST),&mi);
    if(card){w=u(400);h=u(136);duration=7000;}
    SetWindowRgn(notice,CreateRoundRectRgn(0,0,w+1,h+1,u(32),u(32)),FALSE);
    SetWindowPos(notice,HWND_TOPMOST,card?mi.rcWork.right-w-u(16):(screen.left+screen.right-w)/2,card?mi.rcWork.bottom-h-u(16):screen.top+u(72),w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(notice,nullptr,FALSE);SetTimer(win,7,duration,nullptr);
}
struct Photo {
    std::shared_ptr<Frame> image;
    std::future<wstring> file;
    bool copied;
    uint64_t session;
    bool send;
};
std::vector<Photo> photos;
const UINT photoReady=WM_APP+85;
void savePhoto(std::shared_ptr<Frame> image,bool copied){
    auto worker=std::async(std::launch::async,[image]{
        wstring path;
        try{path=savePNG(*image);}catch(...){}
        PostMessageW(win,photoReady,0,0);
        return path;
    });
    photos.push_back({image,std::move(worker),copied,Relay::token,Relay::automatic&&Relay::ready()});
}
void collectPhotos(){
    for(auto i=photos.begin();i!=photos.end();){
        if(i->file.wait_for(std::chrono::milliseconds(1))!=std::future_status::ready){++i;continue;}
        auto path=i->file.get();
        if(!armed&&state==idle){
            if(!path.empty())message(i->copied?tr(L"已复制 · 拖动缩略图",L"Copied · Drag image"):tr(L"已保存 · 复制失败",L"Saved · Copy failed"),7000,path,i->send&&i->session==Relay::token);
            else message(i->copied?tr(L"已复制，图片保存失败",L"Copied. Save failed."):tr(L"截图失败",L"Capture failed"));
        }
        i=photos.erase(i);
    }
    if(!photos.empty())SetTimer(win,35,30,nullptr);
}
void soundChange(bool set){
    if(state==saving||state==snap)return;
    sound=set;movie.sound=set;save(L"audio",sound);update();
    SetWindowTextW(audioButton,sound?tr(L"有声",L"Audio on"):tr(L"无声",L"Muted"));
}
void clearGuide(){
    hold.phase=HoldObserver::blocked;armed=false;gesture.pending=false;dirty=false;
    KillTimer(win,1);KillTimer(win,9);
    if(selector&&GetCapture()==selector)ReleaseCapture();
    if(selector)ShowWindow(selector,SW_HIDE);ShowWindow(guide,SW_HIDE);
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
void queueGuide(){dirty=true;}
// No global mouse hook. Only an explicitly requested, transient selector
// receives clicks, and Windows owns every normal desktop press.
void cancelSelection(){
    clearGuide();frozen.reset();
}
void armSelection(bool fast=true){
    if(hold.phase==HoldObserver::active)cancelSelection();
    if(state!=idle||armed||!selector)return;
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w=GetSystemMetrics(SM_CXVIRTUALSCREEN),h=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(w<=0||h<=0||!SetTimer(win,9,15000,nullptr))return;
    ShowWindow(win,SW_HIDE);
    ShowWindow(notice,SW_HIDE);
    armed=true;quick=fast;
    if(!SetWindowPos(selector,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW)){
        cancelSelection();return;
    }
    SetForegroundWindow(selector);
    POINT p{};GetCursorPos(&p);
    MONITORINFO mi{};mi.cbSize=sizeof(mi);
    if(GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi))screen=mi.rcMonitor;
    message(tr(L"拖动截图 · 按住 1.2 秒录屏 · Esc 取消",L"Drag to capture · Hold 1.2 s for video"),1700);
}
void rememberWindow(){
    if(!lockWindow)return;
    HWND hit=GetAncestor(WindowFromPoint({gesture.x,gesture.y}),GA_ROOT);
    DWORD pid=0;RECT bounds{};
    if(hit&&GetWindowThreadProcessId(hit,&pid)&&pid!=GetCurrentProcessId()&&GetWindowRect(hit,&bounds))
        target={hit,pid,bounds,{}};
}
void finishSelection(Gesture::Result result){
    bool valid=(result==Gesture::photo||result==Gesture::video)&&area.right-area.left>=6&&area.bottom-area.top>=6;
    clearGuide();
    if(!valid){frozen.reset();return;}
    state=snap;
    if(result==Gesture::video)rememberWindow();
    if(!PostMessageW(win,Take,result==Gesture::video?2:1,0)){state=idle;frozen.reset();}
}
#include "observe.h"
LRESULT selectInput(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}
    if(m==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));return 1;}
    if(!armed)return DefWindowProcW(h,m,w,l);
    if(m==WM_RBUTTONDOWN||m==WM_CANCELMODE||m==WM_CLOSE||
        (m==WM_KEYDOWN&&w==VK_ESCAPE)||(m==WM_ACTIVATE&&LOWORD(w)==WA_INACTIVE)||
        (m==WM_CAPTURECHANGED&&gesture.pending)){
        cancelSelection();return 0;
    }
    if(m!=WM_LBUTTONDOWN&&m!=WM_LBUTTONUP&&m!=WM_MOUSEMOVE)return DefWindowProcW(h,m,w,l);
    POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);
    if(m==WM_LBUTTONDOWN){
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        if(!GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)){cancelSelection();return 0;}
        ShowWindow(notice,SW_HIDE);frozen.reset();freezeAttempted=false;target={};
        screen=mi.rcMonitor;pos=p;area={p.x,p.y,p.x,p.y};
        gesture.start(p.x,p.y,GetMessageTime(),quick?0:delay,holdSlop(scale));
        SetCapture(h);
        if(GetCapture()!=h||!SetTimer(win,1,50,nullptr)||!SetTimer(win,9,60000,nullptr))cancelSelection();
        return 0;
    }
    if(!gesture.pending)return 0;
    pos=p;bool up=m==WM_LBUTTONUP;
    auto result=gesture.move(p.x,p.y,GetMessageTime(),up);
    constrainSelection();
    if(up)finishSelection(result);
    else if(result!=Gesture::held)queueGuide();
    return 0;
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
    if(state==idle)item(CaptureOnce,tr(L"截图或录屏",L"Capture or record"));
    Relay::menu(m);item(820,tr(L"本机截图文件夹",L"Local screenshots"));item(821,tr(L"检查更新…",L"Check for updates…"));item(FOLDER,tr(L"打开录屏文件夹",L"Open recordings"));AppendMenuW(m,MF_SEPARATOR,0,nullptr);item(QUIT,tr(L"退出",L"Quit"));
    POINT p;GetCursorPos(&p);SetForegroundWindow(win);menuOpen=true;
    int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);
    menuOpen=false;DestroyMenu(m);PostMessageW(win,WM_NULL,0,0);
    if(cmd==AUDIO)soundChange(!sound);else if(cmd)PostMessageW(win,WM_COMMAND,cmd,0);
}
LRESULT CALLBACK pane(HWND h,UINT m,WPARAM w,LPARAM l){
    if(h==selector)return selectInput(h,m,w,l);
    if(m==WM_NCHITTEST&&h==bar){POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)}; ScreenToClient(bar,&p); return p.x>=u(110)?HTCLIENT:HTCAPTION;}
    if(h==notice&&!savedPath.empty()){
        if(m==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        if(Card::active()){
            int x=MulDiv(GET_X_LPARAM(l),96,scale),y=MulDiv(GET_Y_LPARAM(l),96,scale);
            if(m==WM_LBUTTONDOWN&&x<164){
                KillTimer(win,7);Card::drag(savedPath);SetTimer(win,7,7000,nullptr);return 0;
            }
            if(m==WM_LBUTTONUP){
                if(y<40){if(x>356)ShowWindow(h,SW_HIDE);return 0;}
                if(x<164)return 0;
                if(y<84){
                    if(relayButton)message(relaySend(savedPath)?L"等待确认":L"发送失败");
                    return 0;
                }
                if(x<332){
                    if(x>=223&&x<278)Card::ocr(savedPath);
                    else Card::pin(savedPath,x>=278);
                    ShowWindow(h,SW_HIDE);return 0;
                }
            }
        }
        if(m==WM_LBUTTONUP){
            ShowWindow(notice,SW_HIDE);
            auto path=savedPath;savedPath.clear();
            RECT box{};GetClientRect(h,&box);
            if(path.substr(path.size()-4)!=L".png"&&relayButton&&GET_X_LPARAM(l)>=box.right-u(140)){
                message(relaySend(path)?tr(L"已提交，等待确认",L"Queued"):tr(L"发送失败，请检查传输设置",L"Check transfer settings"));return 0;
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
            if(vid&&lockWindow&&target.handle)IntersectRect(&box,&area,&target.bounds);
            OffsetRect(&box,-screen.left,-screen.top);
            bool valid=gesture.locked&&box.right-box.left>=6&&box.bottom-box.top>=6;
            if(frozen){
                Gdiplus::Graphics g(dc);
                Gdiplus::SolidBrush shade(Gdiplus::Color(148,0,0,0));
                if(valid)g.ExcludeClip(Gdiplus::Rect(box.left,box.top,box.right-box.left,box.bottom-box.top));
                g.FillRectangle(&shade,0,0,int(r.right),int(r.bottom));g.ResetClip();
                if(valid){
                    Gdiplus::Pen thirds(Gdiplus::Color(75,255,255,255),1),bracket(Gdiplus::Color(255,255,255),3);
                    for(int k:{1,2}){
                        int xx=box.left+k*(box.right-box.left)/3,yy=box.top+k*(box.bottom-box.top)/3;
                        g.DrawLine(&thirds,xx,int(box.top),xx,int(box.bottom));g.DrawLine(&thirds,int(box.left),yy,int(box.right),yy);
                    }
                    for(int i:{-1,1})for(int j:{-1,1}){
                        int a=i==1?box.left:box.right,b=j==1?box.top:box.bottom;
                        g.DrawLine(&bracket,a,b,a+i*u(14),b);g.DrawLine(&bracket,a,b,a,b+j*u(14));
                    }
                }
            }
            for(int i=0;i<2;i++){
                HPEN p=CreatePen(PS_SOLID,i?u(2):u(4),i?c:RGB(31,40,47));
                auto old=SelectObject(dc,p);auto br=SelectObject(dc,GetStockObject(NULL_BRUSH));
                if(valid)Rectangle(dc,box.left,box.top,box.right,box.bottom);
                MoveToEx(dc,x-u(14),y,nullptr);LineTo(dc,x+u(14),y);
                MoveToEx(dc,x,y-u(14),nullptr);LineTo(dc,x,y+u(14));
                SelectObject(dc,old);SelectObject(dc,br);DeleteObject(p);
            }
            if(frozen&&frozen->w>=11&&frozen->h>=11){
                int a=x+162>r.right?x-154:x+22,b=y>195?y-182:y+58;
                int sx=clamp(x-5,0,frozen->w-11),sy=clamp(y-5,0,frozen->h-11);
                fill(dc,{a-3,b-3,a+135,b+159},RGB(17,21,27));SetStretchBltMode(dc,COLORONCOLOR);
                StretchBlt(dc,a,b,132,132,frozen->dc,sx,sy,11,11,SRCCOPY);
                int xx=a+12*(x-sx),yy=b+12*(y-sy);RECT marker{xx,yy,xx+12,yy+12};
                FrameRect(dc,&marker,(HBRUSH)GetStockObject(WHITE_BRUSH));
                auto col=GetPixel(frozen->dc,x,y);wchar_t label[32];
                swprintf(label,32,L"12×  #%02X%02X%02X",GetRValue(col),GetGValue(col),GetBValue(col));
                text(dc,label,{a,b+132,a+132,b+158},RGB(34,227,181),normal,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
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
            if(h==notice&&Card::active()){Card::paint(dc);EndPaint(h,&ps);return 0;}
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
    delay=delays[clamp(pref(L"time",1),0,3)];
    for(auto a:controls){
        HWND btn=child(win,L"BUTTON",a.name,a.id,a.x,a.y,a.w,a.h,BS_OWNERDRAW|WS_TABSTOP);
        SetWindowSubclass(btn,hoverControl,1,0);
    }
    layoutUI();
    auto make=[](DWORD flags){return CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|flags,panel,L"",WS_POPUP|WS_CLIPCHILDREN,0,0,0,0,nullptr,nullptr,instance,nullptr);};
    selector=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,panel,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(selector&&!SetLayeredWindowAttributes(selector,0,1,LWA_ALPHA)){DestroyWindow(selector);selector=nullptr;}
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
    if(!SetTimer(win,Observe,16,nullptr))paused=true;
    update();
}
LRESULT CALLBACK mainWindow(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==versionQuery)return buildNumber;
    if(taskbar&&m==taskbar){
        Shell_NotifyIconW(NIM_ADD,&tray);cancelSelection();return 0;
    }
    switch(m){
    case WM_POWERBROADCAST:
        if(w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND){
            cancelSelection();
            if(armed)cancelSelection();
        }
        return TRUE;
    case WM_DISPLAYCHANGE:
        cancelSelection();
        if(armed)cancelSelection();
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
    case WM_APP+91:showUpdate(w);return 0;
    case WM_RENDERFORMAT:if(w==CF_DIB)renderDIB();return 0;
    case WM_RENDERALLFORMATS:
        if(OpenClipboard(h)){if(GetClipboardOwner()==h)renderDIB();CloseClipboard();}return 0;
    case WM_DESTROYCLIPBOARD:promised.reset();return 0;
    case photoReady:collectPhotos();return 0;
    case Card::OCRReady:Card::finishOCR();return 0;
    case Relay::dispatch:Relay::process();return 0;
    case Relay::ended:Relay::disconnected(w);return 0;
    case WM_HOTKEY:if(w==813)armSelection(true);else if(w==Relay::send)Relay::fromClipboard();return 0;
    case WM_CLOSE:ShowWindow(win,SW_HIDE);return 0;
    case Notify: if(l==NIN_BALLOONUSERCLICK){Relay::reveal();return 0;}
        if(l==WM_RBUTTONUP)popup();else if(l==WM_LBUTTONUP){if(state!=idle)show();else armSelection();}
        return 0;
    case WM_COMMAND: if(Relay::command(LOWORD(w)))return 0;
        if(HIWORD(w)==BN_CLICKED&&LOWORD(w)>=DelayStart&&LOWORD(w)<DelayStart+4&&state==idle){
            int i=LOWORD(w)-DelayStart;save(L"time",i);delay=delays[i];syncUI();return 0;
        }
        switch(LOWORD(w)){
        case WireSwitch:Relay::command(Relay::toggle);break;
        case WirePing:if(Relay::ready()){if(hs_send(Relay::endpoint,1,nullptr,0))Relay::status(L"测速中…");}else if(!Relay::enabled)Relay::command(Relay::toggle);break;
        case CaptureOnce:armSelection();break;
        case Lang:if(state==idle){english=!english;save(L"english",english);update();}break;
        case Help:ui.help=!ui.help;ui.hover=-1;syncUI();break;
        case HideApp:case IDCANCEL:
            if(ui.help){ui.help=false;syncUI();}else ShowWindow(win,SW_HIDE);break;
        case MainToggle:if(state!=idle){stop();break;}[[fallthrough]];
        case PAUSE:if(state==idle){clearGuide();frozen.reset();paused=!paused;update();}break;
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
        case 821:checkUpdate();break;
        case Inbox:
            try{
                if(!Relay::root.empty()){
                    auto dir=Relay::inbox(false,false).parent_path();
                    Relay::inbox(false,true);
                    ShellExecuteW(win,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                }
            }catch(...){Relay::note(L"本地收件箱不可用");}
            break;
        case LocalShots:
        case 820:{auto dir=folder(FOLDERID_Pictures);if(!dir.empty())ShellExecuteW(win,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);break;}
        case FOLDER:{auto dir=folder();if(!dir.empty())ShellExecuteW(win,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);else MessageBoxW(win,tr(L"无法打开视频文件夹。",L"Cannot open the Videos folder."),title,MB_ICONWARNING);break;}
        case STOP:stop();break;
        }return 0;
    case WM_TIMER:
        if(w==Observe){observeHold();return 0;}
        if(w==35){KillTimer(win,35);collectPhotos();return 0;}if(w==34){KillTimer(win,34);try{Relay::listenWire();}catch(...){Relay::stop();}return 0;}
        if(w==9){if(armed||gesture.pending)cancelSelection();return 0;}
        if(w==1&&gesture.pending){
            auto old=gesture.mode;
            if(gesture.tick(GetTickCount())!=old||dirty||(!freezeAttempted&&gesture.mode==Gesture::photo))
                drawGuide();
        }
        if(w==2)barUpdate();
        if(w==7){POINT pt;RECT rc;GetCursorPos(&pt);GetWindowRect(notice,&rc);if(Card::active()&&PtInRect(&rc,pt))return 0;KillTimer(win,7);ShowWindow(notice,SW_HIDE);}
        return 0;
    case Take:
        clearGuide();
        if(w==0)state=idle;
        if(w==1){
            // A short drag can finish before the queued paint or first timer.
            // Never re-grab after a freeze attempt, even if it failed.
            if(!freezeAttempted&&!frozen){
                ShowWindow(notice,SW_HIDE);DwmFlush();freezeDisplay();
            }
            std::shared_ptr<Frame> crop;
            bool copied=frozen&&snapshot(win,area,*frozen,crop);
            state=idle;
            if(crop)savePhoto(crop,copied);
            else message(tr(L"截图失败，请重试",L"Capture failed. Try again."));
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
    case WM_DESTROY: KillTimer(win,Observe);Relay::stop();UnregisterHotKey(win,813);
        if(armed)cancelSelection();
        Shell_NotifyIconW(NIM_DELETE,&tray);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\HoldShot.Win.SingleInstance.v1");
    DWORD err=GetLastError();
    HWND previous=FindWindowW(cls,nullptr);
    if(!canStart(mutex!=nullptr,err==ERROR_ALREADY_EXISTS,previous!=nullptr)){
        DWORD_PTR active=0;
        if(previous&&SendMessageTimeoutW(previous,versionQuery,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,450,&active)&&active==buildNumber){
            ShowWindowAsync(previous,SW_RESTORE);SetForegroundWindow(previous);
        }else if(!wcsstr(GetCommandLineW(),L"--login")){
            english=pref(L"english",0)==1;
            MessageBoxW(nullptr,tr(L"检测到旧窗口或无法确认启动状态。为避免重复运行，本次已取消。",L"Existing window or unavailable instance lock. Startup cancelled."),title,MB_ICONINFORMATION);
        }
        if(mutex)CloseHandle(mutex);return 0;
    }
    OleInitialize(nullptr);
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
    MARGINS margin{-1,-1,-1,-1};DwmExtendFrameIntoClientArea(win,&margin);
    DWORD backdrop=3,dark=1;DwmSetWindowAttribute(win,38,&backdrop,sizeof(backdrop));DwmSetWindowAttribute(win,20,&dark,sizeof(dark));
    if(!RegisterHotKey(win,813,MOD_ALT|MOD_NOREPEAT,'Q')){
        ui.shortcut=RegisterHotKey(win,813,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'A')?L"Ctrl+Alt+A":L"托盘";
    }
    init();Relay::initRelay();if(!wcsstr(GetCommandLineW(),L"--login"))ShowWindow(win,SW_SHOW);UpdateWindow(win);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE && (msg.hwnd==win||IsChild(win,msg.hwnd))){
            PostMessageW(win,WM_COMMAND,IDCANCEL,0);continue;
        }
        if(IsWindowVisible(win)&&IsDialogMessageW(win,&msg))continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(updateWorker.joinable())updateWorker.join();

    if(movie.worker.joinable()){movie.stop=true;movie.worker.join();}
    if(mutex)CloseHandle(mutex);
    photos.clear();promised.reset();
    disposeBuffer();Gdiplus::GdiplusShutdown(token);OleUninitialize();return 0;
}
