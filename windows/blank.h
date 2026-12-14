#pragma once
#include <uiautomationclient.h>
#include <mutex>
// Detect the actual list surface before a press. No UI Automation calls
// or waits are allowed inside the low-level mouse callback.
namespace Blank {
std::atomic<bool> active{false},done{false};
std::atomic<uint64_t> epoch{0};
std::mutex cacheLock;
BlankSample cache;
std::thread worker;
bool listType(CONTROLTYPEID t){
    return t==UIA_ListControlTypeId||t==UIA_DataGridControlTypeId;
}
bool matches(HWND root,HWND leaf,POINT p){
    std::unique_lock<std::mutex> lock(cacheLock,std::try_to_lock);
    return lock.owns_lock()&&cache.matches(uintptr_t(root),uintptr_t(leaf),p.x,p.y,
                                          GetTickCount64(),epoch.load());
}
void observe(){
    ComPtr<IUIAutomation> client;
    ComPtr<IUIAutomationCacheRequest> request;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&client)))||
       FAILED(client->CreateCacheRequest(&request))||
       FAILED(request->AddProperty(UIA_ControlTypePropertyId))||
       FAILED(request->AddProperty(UIA_ProcessIdPropertyId)))return;
    POINT last{};ULONGLONG refresh=0;uint64_t serial=0;
    while(!done){
        Sleep(active?25:100);
        if(!active||done||(GetAsyncKeyState(VK_LBUTTON)&0x8000))continue;
        POINT p{};if(!GetCursorPos(&p))continue;
        auto now=GetTickCount64();auto gen=epoch.load();
        if(p.x==last.x&&p.y==last.y&&now<refresh&&gen==serial)continue;
        last=p;refresh=now+110;serial=gen;
        HWND leaf=WindowFromPoint(p),root=GetAncestor(leaf,GA_ROOT);
        wchar_t cls[128]{};DWORD pid=0;
        if(!root||!GetClassNameW(root,cls,128)||!fileSurface(cls)||
           !GetWindowThreadProcessId(root,&pid))continue;
        ComPtr<IUIAutomationElement> element;
        CONTROLTYPEID type=0;int provider=0;
        bool blank=SUCCEEDED(client->ElementFromPointBuildCache(p,request.Get(),&element))&&element&&
                   SUCCEEDED(element->get_CachedControlType(&type))&&listType(type)&&
                   SUCCEEDED(element->get_CachedProcessId(&provider))&&DWORD(provider)==pid;
        BlankSample next{};
        if(blank)next={uintptr_t(root),uintptr_t(leaf),p.x,p.y,now,gen};
        std::lock_guard<std::mutex> lock(cacheLock);cache=next;
    }
}
void start(){
    try{worker=std::thread([]{
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            try{observe();}catch(...){}
            CoUninitialize();
        }
    });}catch(...){}
}
void stop(){done=true;if(worker.joinable())worker.join();}
}
