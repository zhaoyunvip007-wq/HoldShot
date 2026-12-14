#pragma once
#include <uiautomationclient.h>
// Only a blank list surface may initiate a hold inside Explorer.
// A slow accessibility provider cannot block the UI or approve a later press.
struct ShellCheck {
    std::atomic<bool> pending{false};
    std::atomic<unsigned> approved{0};
};
std::shared_ptr<ShellCheck> shellCheck=std::make_shared<ShellCheck>();
unsigned ticket=0;
HWND holdRoot=nullptr;
bool shellPress=false;
void checkBlank(POINT p,DWORD pid){
    auto check=shellCheck;
    if(check->pending.exchange(true))return;
    try{
        std::thread([check,p,pid,id=ticket]{
            if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
                {
                    ComPtr<IUIAutomation> client;
                    ComPtr<IUIAutomationElement> element;
                    CONTROLTYPEID type=0;int provider=0;
                    if(SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&client)))&&
                       SUCCEEDED(client->ElementFromPoint(p,&element))&&element&&
                       SUCCEEDED(element->get_CurrentControlType(&type))&&
                       (type==UIA_ListControlTypeId||type==UIA_DataGridControlTypeId)&&
                       SUCCEEDED(element->get_CurrentProcessId(&provider))&&DWORD(provider)==pid)
                        check->approved=id;
                }
                CoUninitialize();
            }
            check->pending=false;
        }).detach();
    }catch(...){check->pending=false;}
}
bool pressOrigin(POINT p){
    holdRoot=GetAncestor(WindowFromPoint(p),GA_ROOT);
    DWORD pid=0;wchar_t name[128]{};
    if(!holdRoot||!GetWindowThreadProcessId(holdRoot,&pid)||pid==GetCurrentProcessId()||
       !GetClassNameW(holdRoot,name,128))return false;
    for(auto ignored:{L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"#32770",L"#32768",L"NotifyIconOverflowWindow",L"TopLevelWindowForOverflowXamlIsland"})
        if(!wcscmp(name,ignored))return false;
    shellPress=!wcscmp(name,L"Progman")||!wcscmp(name,L"WorkerW")||
               !wcscmp(name,L"CabinetWClass")||!wcscmp(name,L"ExploreWClass");
    ++ticket;
    return true;
}
bool keyHeld(int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;}
void observeHold(){
    if(armed||paused||state!=idle||menuOpen){
        if(hold.phase==HoldObserver::active)cancelSelection();
        hold.phase=HoldObserver::blocked;
        return;
    }
    const bool down=keyHeld(VK_LBUTTON);
    if(!down&&hold.phase!=HoldObserver::active){hold.phase=HoldObserver::ready;return;}
    if(down&&hold.phase==HoldObserver::blocked)return;
    POINT p{};
    const bool allowed=GetCursorPos(&p)&&!keyHeld(VK_RBUTTON)&&!keyHeld(VK_ESCAPE)&&
        !keyHeld(VK_SHIFT)&&!keyHeld(VK_CONTROL)&&!keyHeld(VK_MENU)&&!keyHeld(VK_LWIN)&&!keyHeld(VK_RWIN);
    auto now=GetTickCount();
    auto event=hold.sample(down,allowed,p.x,p.y,now,delay,max(3,GetSystemMetrics(SM_CXDRAG)));
    if(event==HoldObserver::pressed){
        if(!pressOrigin(p))hold.phase=HoldObserver::blocked;
        return;
    }
    if(event==HoldObserver::none){
        if(hold.phase==HoldObserver::waiting&&shellPress&&now-hold.began>=115){
            static unsigned requested=0;
            if(requested!=ticket){
                requested=ticket;DWORD pid=0;
                if(GetWindowThreadProcessId(holdRoot,&pid))checkBlank({hold.x,hold.y},pid);
            }
        }
        return;
    }
    if(event==HoldObserver::abort){cancelSelection();return;}
    if(event==HoldObserver::activate){
        MONITORINFO mi{sizeof(mi)};
        GUITHREADINFO gui{sizeof(gui)};
        if((shellPress&&shellCheck->approved!=ticket)||GetAncestor(WindowFromPoint(p),GA_ROOT)!=holdRoot||
           !GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)||
           (GetGUIThreadInfo(0,&gui)&&(gui.flags&(GUI_INMENUMODE|GUI_INMOVESIZE)))||
           !SetTimer(win,9,60000,nullptr)){hold.phase=HoldObserver::blocked;return;}
        ShowWindow(notice,SW_HIDE);frozen.reset();freezeAttempted=false;target={};
        screen=mi.rcMonitor;pos={hold.x,hold.y};area={hold.x,hold.y,hold.x,hold.y};
        gesture.start(hold.x,hold.y,hold.began,delay,holdSlop(scale));
        if(!SetTimer(win,1,50,nullptr)){cancelSelection();return;}
        drawGuide();
        if(!frozen)cancelSelection();
        return;
    }
    if(!gesture.pending){cancelSelection();return;}
    bool up=event==HoldObserver::finish;
    auto old=gesture.mode;
    bool moved=p.x!=pos.x||p.y!=pos.y;
    pos=p;
    auto result=gesture.move(p.x,p.y,now,up);
    constrainSelection();
    if(up)finishSelection(result);
    else if(moved||old!=result)queueGuide();
}
