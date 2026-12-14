#include "app.cpp"
#include <cassert>
int main(){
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
  fs::remove_all(Relay::root);
 }
 Gdiplus::GdiplusShutdown(token);
 puts("Offline isolation, PNG x25, BGRA, save, truncated and oversized images passed");
}
