#include "app.cpp"
#include <cassert>
// This opt-in fixture is run only on a disposable Windows runner.
void clipboardTest(){
 win=CreateWindowExW(0,L"STATIC",L"HoldShot clipboard test",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 assert(win);
 constexpr unsigned w=137,h=77,stride=(w*3+3)&~3u;
 Relay::Event e{};e.id=Relay::token;e.kind=17;
 auto& raw=e.data;raw.resize(16+w*h*4);
 uint32_t dims[]={htonl(w),htonl(h),htonl(96),0};memcpy(raw.data(),dims,16);
 for(unsigned i=0;i<w*h;i++){
  auto p=raw.data()+16+i*4;
  p[0]=10;p[1]=20;p[2]=i<w?240:36;p[3]=255;
 }
 Relay::enabled=true;
 assert(Relay::receive(e)==1);
 {
  Relay::Clipboard guard;
  auto dib=GetClipboardData(CF_DIB);assert(dib);
  auto hdr=static_cast<BITMAPINFOHEADER*>(GlobalLock(dib));
  assert(hdr&&hdr->biWidth==w&&hdr->biHeight==h&&hdr->biBitCount==24);
  auto rows=reinterpret_cast<BYTE*>(hdr+1);
  assert(rows[2]==36&&rows[(h-1)*stride+2]==240);
  GlobalUnlock(dib);
  auto encoded=GetClipboardData(RegisterClipboardFormatW(L"PNG"));assert(encoded);
  auto bytes=static_cast<BYTE*>(GlobalLock(encoded));
  assert(bytes&&GlobalSize(encoded)>=Relay::lastImage.size());
  assert(!memcmp(bytes,Relay::lastImage.data(),Relay::lastImage.size()));
  GlobalUnlock(encoded);
  auto picture=GetClipboardData(CF_BITMAP);BITMAP bm{};
  assert(picture&&GetObjectW(picture,sizeof(bm),&bm)&&bm.bmWidth==w&&bm.bmHeight==h);
 }
 DestroyWindow(win);win=nullptr;
 puts("Wire receive -> Windows clipboard DIB, PNG and bitmap verified");
}
// Exercise the real layered window on a disposable Windows desktop. A synthetic
// source allows precise pixel checks without reading the runner's desktop.
void guideTest(){
 instance=GetModuleHandleW(nullptr);
 WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=pane;wc.lpszClassName=panel;
 assert(RegisterClassW(&wc));
 guide=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
      panel,L"",WS_POPUP|WS_CLIPCHILDREN,0,0,0,0,nullptr,nullptr,instance,nullptr);
 assert(guide&&!IsWindowVisible(guide));
 normal=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
 screen={10,12,810,612};
 const auto original=RGB(218,185,148);
 frozen=std::make_unique<Frame>(screen,800,600,true);
 fill(frozen->dc,{0,0,800,600},original);
 freezeAttempted=true;
 gesture.start(110,112,GetTickCount(),0,6);
 pos={110,112};constrainSelection();drawGuide();
 assert(IsWindowVisible(guide)&&guideSurface.back&&guideSurface.shade);
 auto back=guideSurface.back.get(),mask=guideSurface.shade.get();
 const auto dim=GetPixel(back->dc,5,5);
 assert(GetRValue(dim)>70&&GetRValue(dim)<110);
 RECT bounds{};assert(GetWindowRect(guide,&bounds)&&EqualRect(&screen,&bounds));
 for(int i=0;i<120;i++){
    pos={380+(i%40)*5,312+(i%20)*4};
    gesture.move(pos.x,pos.y,GetTickCount());constrainSelection();drawGuide();
    assert(guideSurface.back.get()==back&&guideSurface.shade.get()==mask);
    assert(GetPixel(back->dc,5,5)==dim);
    assert(GetPixel(back->dc,125,125)==original);
    assert(GetPixel(frozen->dc,5,5)==original);
    assert(GetPixel(frozen->dc,125,125)==original);
    if(i%40<20)assert(GetPixel(back->dc,480,110)==dim);
    if(i%40>23)assert(GetPixel(back->dc,480,110)==original);
 }
 gesture.mode=Gesture::video;drawGuide();
 assert(!frozen&&!guideSurface.shade&&guideSurface.back.get()==back&&GetPixel(back->dc,5,5)==key);
 clearGuide();
 assert(!IsWindowVisible(guide)&&!guideSurface.back&&!guideSurface.shade);
 DestroyWindow(guide);guide=nullptr;UnregisterClassW(panel,instance);
 puts("Windows guide: first frame, 120 drag frames, stable shade, untouched source, video switch and cleanup passed");
}
// Run only on a disposable Windows CI desktop. Use a synthetic window as a
// recording target. No microphone, desktop grab or paired device is required.
void panelTest(){
    instance=GetModuleHandleW(nullptr);
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=mainWindow;wc.lpszClassName=cls;
    assert(RegisterClassW(&wc));
    wc.lpfnWndProc=pane;wc.lpszClassName=panel;assert(RegisterClassW(&wc));
    win=CreateWindowExW(0,cls,title,WS_POPUP|WS_CLIPCHILDREN,0,0,W,H,nullptr,nullptr,instance,nullptr);
    assert(win);init();KillTimer(win,Observe);paused=true;
    ShowWindow(win,SW_SHOW);UpdateWindow(win);
    auto click=[](int id){
        auto btn=GetDlgItem(win,id);
        assert(btn&&IsWindowVisible(btn)&&IsWindowEnabled(btn));
        SendMessageW(btn,BM_CLICK,0,0);
    };
    click(QuickMode);assert(!lockWindow);click(QuickMode);assert(lockWindow);
    click(QuickSound);assert(sound);click(QuickSound);assert(!sound);
    assert(Orb::button&&paused&&Orb::command().find(L"--login")!=wstring::npos);
    Orb::visible=true;Orb::sync();assert(IsWindowVisible(Orb::button));
    for(bool standby:{false,true,false,true}){
        SendMessageW(Orb::button,WM_LBUTTONDOWN,MK_LBUTTON,0);
        SendMessageW(Orb::button,WM_LBUTTONUP,0,0);
        assert(paused==standby&&!armed&&state==idle&&IsWindowVisible(Orb::button));
        if(!paused){
            for(auto kind:{Gesture::photo,Gesture::video}){
                armSelection(kind);assert(armed&&intent==kind);
                cancelSelection();Orb::sync();assert(!paused&&!armed);show();
            }
        }
    }
    assert(paused&&!Relay::hot);
    click(FloatControl);assert(!Orb::visible&&!IsWindowVisible(Orb::button));
    click(FloatControl);assert(Orb::visible&&IsWindowVisible(Orb::button));
    click(LoginControl);assert(Orb::registered());click(LoginControl);assert(!Orb::registered());
    puts("Persistent floating toggle, photo, video, idle, hotkey release and login passed");
    click(Prefs);assert(ui.page==Page::settings);
    click(ThemeStart+2);assert(ui.dark);click(ThemeStart+1);assert(!ui.dark);
    click(RegionMode);assert(!lockWindow);click(WindowMode);assert(lockWindow);
    click(DelayStart+2);assert(delay==500);click(DelayStart+1);
    click(Help);assert(ui.page==Page::help);
    click(BackHome);click(WirePanel);assert(ui.page==Page::wire&&!IsWindowEnabled(GetDlgItem(win,WirePing)));
    click(BackHome);
    for(int id:{RecordOnce,CaptureOnce}){
        click(id);assert(armed&&IsWindowVisible(selector));
        SendMessageW(selector,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(64,64));
        assert(gesture.pending&&gesture.mode==(id==RecordOnce?Gesture::video:Gesture::photo));
        SendMessageW(selector,WM_KEYDOWN,VK_ESCAPE,0);
        assert(!gesture.pending&&!armed&&state==idle);
        show();
    }
    puts("Native panel: settings, appearances, Wire, paused direct recording, screenshot and Esc passed");
    auto sample=CreateWindowExW(0,L"STATIC",L"HoldShot test",WS_POPUP|WS_VISIBLE|SS_CENTER,30,30,320,240,nullptr,nullptr,instance,nullptr);
    assert(sample);
    RECT rect{};assert(GetWindowRect(sample,&rect));
    Target locked{sample,GetCurrentProcessId(),rect,{}};
    assert(locked.select(rect));
    Movie clip;
    clip.worker=std::thread(&Movie::run,&clip,win,rect,locked);
    auto start=GetTickCount64(),stopAt=start+10000;
    bool done=false;
    while(!done&&GetTickCount64()-start<20000){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==BeginMsg)stopAt=GetTickCount64()+900;
            else if(msg.message==DoneMsg)done=true;
            else DispatchMessageW(&msg);
        }
        if(GetTickCount64()>=stopAt)clip.stop=true;
        SetWindowTextW(sample,std::to_wstring(GetTickCount64()).c_str());
        Sleep(20);
    }
    assert(done);
    clip.worker.join();
    if(!clip.completed||!clip.error.empty())fwprintf(stderr,L"Movie: %ls\n",clip.error.c_str());
    assert(clip.completed&&clip.error.empty()&&std::filesystem::file_size(clip.file)>1000);
    refreshRecent();syncUI();assert(ui.recent[0].path==clip.file);
    puts("Windows locked window MP4 save and recent file lookup passed");
    DestroyWindow(sample);DestroyWindow(win);disposeBuffer();
}
int main(int argc,char** argv){
 ULONG_PTR token=0;Gdiplus::GdiplusStartupInput input;
 assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
 {
  assert(parseTag(R"({"tag_name":"v3.0.4"})")==30004&&parseTag("{}")==0);
  Relay::ShotReceipt tracker;
  auto receipt=[](uint32_t id){Relay::Bytes bytes(4);id=htonl(id);memcpy(bytes.data(),&id,4);return bytes;};
  auto old=receipt(tracker.begin());tracker.reset();
  auto current=receipt(tracker.begin());
  assert(!tracker.accept({},true)&&!tracker.accept(old,true));
  assert(tracker.accept(current,false)&&!tracker.delivered&&!tracker.pending);
  auto retry=receipt(tracker.begin());
  assert(tracker.accept(retry,true)&&tracker.delivered&&!tracker.pending);
  assert(!tracker.accept(retry,false)&&tracker.delivered);
  puts("Card receipt correlation, replacement, rejection and retry passed");
  namespace fs=std::filesystem;
  Relay::root=fs::absolute("work")/Relay::unique();
  fs::create_directories(Relay::root);
  auto path="work/transfer-test/frame.png";
  assert(!Relay::capture(path));
  auto data=Relay::read(path,16777216);
  for(int i=0;i<25;i++){
   auto image=Relay::decodeImage(data);assert(image);
   Gdiplus::Bitmap bitmap(image.get(),nullptr);
   auto raw=Relay::rawImage(bitmap);assert(raw.size()==20);
  }
  Relay::lastImage=data;Relay::saveImage();assert(Relay::read(Relay::lastFile,16777216)==data);
  auto bad=data;bad.resize(40);assert(!Relay::decodeImage(bad));
  auto huge=data;huge[16]=1;assert(!Relay::png(huge));
  huge=data;huge.resize(16777217);assert(!Relay::png(huge));
  assert(Relay::decodeImage(data));
  assert(!Relay::capture("work/transfer-test/incoming.mp4"));
  if(argc==2&&!strcmp(argv[1],"--test-panel"))panelTest();
  if(argc==2&&!strcmp(argv[1],"--test-clipboard")){guideTest();clipboardTest();}
  fs::remove_all(Relay::root);
 }
 Gdiplus::GdiplusShutdown(token);
 puts("Offline isolation, PNG x25, BGRA, save, truncated and oversized images passed");
}
