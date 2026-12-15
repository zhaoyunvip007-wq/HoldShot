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
int main(int argc,char** argv){
 ULONG_PTR token=0;Gdiplus::GdiplusStartupInput input;
 assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
 {
  assert(parseTag(R"({"tag_name":"v3.0.4"})")==30004&&parseTag("{}")==0);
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
  if(argc==2&&!strcmp(argv[1],"--test-clipboard")){guideTest();clipboardTest();}
  fs::remove_all(Relay::root);
 }
 Gdiplus::GdiplusShutdown(token);
 puts("Offline isolation, PNG x25, BGRA, save, truncated and oversized images passed");
}
