#include "app.cpp"
#include <cstdio>
int main(){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&cc);
 auto h=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,WC_LISTVIEW,L"HoldShot UI test",WS_POPUP|LVS_LIST,20,20,270,135,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(!h)return 3;
 wchar_t label[]=L"HoldShot test";LVITEM item{};item.mask=LVIF_TEXT;item.pszText=label;ListView_InsertItem(h,&item);
 ShowWindow(h,SW_SHOWNOACTIVATE);UpdateWindow(h);
 RECT r{};ListView_GetItemRect(h,0,&r,LVIR_LABEL);
 POINT first{r.left+5,r.top+5},empty{230,100};ClientToScreen(h,&first);ClientToScreen(h,&empty);
 std::atomic<int> result{-1};
 std::thread t([&]{
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 ComPtr<IUIAutomation> client;ComPtr<IUIAutomationCacheRequest> request;
 if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&client)))){result=2;return;}
 client->CreateCacheRequest(&request);request->AddProperty(UIA_ControlTypePropertyId);request->AddProperty(UIA_ProcessIdPropertyId);
 int ok=0;
 for(POINT p:{first,empty}){
  ComPtr<IUIAutomationElement> e;
  HRESULT hr=client->ElementFromPointBuildCache(p,request.Get(),&e);
  if(FAILED(hr)||!e){printf("hr=%lx\n",hr);continue;}
  int type=0,provider=0;e->get_CachedControlType(&type);e->get_CachedProcessId(&provider);
  printf("type=%d sameProcess=%d blank=%d\n",type,DWORD(provider)==GetCurrentProcessId(),Blank::listType(type));
  if(DWORD(provider)==GetCurrentProcessId()&&Blank::listType(type)==(p.x==empty.x))ok++;
 }
 request.Reset();client.Reset();CoUninitialize();result=ok==2?0:1;
 });
 MSG msg;auto deadline=GetTickCount64()+3000;
 while(result<0&&GetTickCount64()<deadline){while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessage(&msg);}Sleep(1);}
 DestroyWindow(h);if(result<0)ExitProcess(9);t.join();return result;
}
