#include "app.cpp"
#include <cassert>
int main(){
 ULONG_PTR token=0;Gdiplus::GdiplusStartupInput input;
 assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
 {
 assert(parseTag(R"({"tag_name":"v3.0.4"})")==30004&&parseTag("{}")==0);
 namespace fs=std::filesystem;
 Relay::root=fs::absolute("work")/Relay::unique();Relay::wire=Relay::root/".clipbridge";
 fs::create_directories(Relay::wire);
 assert(!Relay::capture("work/transfer-test/frame.png"));Relay::enabled=true;
 Relay::Bytes b={'o','k'};Relay::publish(b,false);
 assert(Relay::read(Relay::wire/"toMac.txt",10)==b);
 Relay::pending.clear();
 assert(Relay::capture("work/transfer-test/frame.png"));
 assert(!fs::exists(Relay::wire/"toMac.txt"));
 assert(Relay::read(Relay::wire/"toMac.png",16777216)==Relay::read("work/transfer-test/frame.png",16777216));
 assert(!Relay::png(b));assert(!Relay::capture("work/integration.cpp"));
 assert(Relay::capture("work/transfer-test/incoming.mp4"));Relay::copier.join();
 auto file=fs::directory_iterator(Relay::inbox(true,true))->path();
 assert(file.extension()==".mp4"&&Relay::read(file,2000000)==Relay::read("work/transfer-test/incoming.mp4",2000000));
 auto old=Relay::wire/"toWin.txt";Relay::put(old,b);
 fs::last_write_time(old,fs::file_time_type::clock::now()-std::chrono::minutes(1));Relay::schedule();assert(Relay::pendingScan.valid());Relay::pendingScan.get();assert(!fs::exists(old));
 Relay::lastImage=Relay::read(Relay::wire/"toMac.png",16777216);Relay::saveImage();assert(fs::exists(Relay::lastFile));
 Relay::put(old,b);auto r=Relay::scan(Relay::wire,true);assert(r.data==b&&!r.pic);fs::remove(old);
 auto incoming=Relay::wire/"toWin.png";Relay::put(incoming,Relay::read("work/transfer-test/frame.png",16777216));
 auto pic=Relay::scan(Relay::wire,false);assert(pic.pic&&Relay::png(pic.data));
 assert(pic.bitmap);
 auto data=pic.data;
 for(int i=0;i<25;i++){
    Relay::put(incoming,data);
    Relay::schedule();
    auto ok=Relay::pendingScan.get();
    assert(ok.pic&&ok.bitmap&&ok.data==data);
 }
 auto bad=data;bad.resize(40);Relay::put(incoming,bad);
 auto broken=Relay::scan(Relay::wire,false);assert(!broken.bitmap&&broken.incoming.empty());
 auto huge=data;huge[16]=1;Relay::put(incoming,huge);
 assert(!Relay::scan(Relay::wire,false).bitmap);
 Relay::put(incoming,data);fs::resize_file(incoming,16777217);
 assert(!Relay::scan(Relay::wire,false).bitmap);
 Relay::put(incoming,data);assert(Relay::scan(Relay::wire,false).bitmap);
 fs::remove(incoming);
 Relay::pending.clear();Relay::put(Relay::wire/"Mac.live",b);
 auto pulse=Relay::scan(Relay::wire,true);assert(pulse.peer&&pulse.connected);
 Relay::deliver(std::move(pulse));Relay::publish(data,true);
 auto receipt=Relay::pending;
 Relay::put(Relay::wire/"HS-Mac-wrong.ok",b);
 Relay::deliver(Relay::scan(Relay::wire,false));assert(Relay::pending==receipt);
 Relay::deadline=0;Relay::deliver(Relay::scan(Relay::wire,false));assert(Relay::pending.empty());
 Relay::publish(data,true);receipt=Relay::pending;
 assert(receipt.wstring().find(L"HS-Mac-")==0);
 auto sent=receipt;sent.replace_extension(".png");assert(fs::exists(Relay::wire/sent));
 Relay::put(Relay::wire/receipt,Relay::Bytes{'1'});
 Relay::deliver(Relay::scan(Relay::wire,false));assert(Relay::pending.empty());
 Relay::put(Relay::wire/"HS-Win-123.png",data);
 auto posted=Relay::scan(Relay::wire,false);assert(posted.pic&&posted.bitmap);
 }
 Gdiplus::GdiplusShutdown(token);
 puts("OK: text, PNG x25, MP4, expiry, save, truncated, oversized dimensions and bytes, recovery");
}
