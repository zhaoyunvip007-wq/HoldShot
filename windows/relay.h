#pragma once
#include <fstream>
#include <vector>
#include <chrono>
#include <optional>
#include <future>
namespace Relay {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
fs::path root,wire,lastFile;
bool enabled=false,hot=false,automatic=false,store=false;
std::thread copier;
std::atomic_bool busy=false;
HANDLE guard=nullptr;
Bytes lastImage;
const UINT finished=WM_APP+61;
const int toggle=701,send=702,shots=703,movies=704,autoShot=705,autoSave=706,keep=707,setup=708;
void note(const wchar_t* msg){
 NOTIFYICONDATAW n=tray;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_INFO;
 wcscpy_s(n.szInfoTitle,L"HoldShot");wcsncpy_s(n.szInfo,msg,_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&n);
}
bool plain(const fs::path& p){auto a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
bool ready(){return enabled&&plain(root)&&plain(wire)&&(GetFileAttributesW(wire.c_str())&FILE_ATTRIBUTE_DIRECTORY);}
fs::path inbox(bool mac,bool film){
 if(!ready())throw 1;auto d=root;
 for(auto part:{L"Exchange",L"HoldShot",mac?L"Mac 收件箱":L"Windows 收件箱",film?L"视频":L"截图"}){
  d/=part;fs::create_directory(d);if(!plain(d))throw 1;
 }
 return d;
}
wstring unique(){
 SYSTEMTIME s;GetSystemTime(&s);wchar_t buf[96];
 swprintf(buf,96,L"%04d%02d%02d-%02d%02d%02d%03d-%llu",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond,s.wMilliseconds,GetTickCount64());return buf;
}
Bytes read(const fs::path& p,size_t limit){
 if(!plain(p))throw 1;
 auto size=fs::file_size(p);if(!size||size>limit)throw 1;
 Bytes data(size);std::ifstream file(p,std::ios::binary);
 if(!file.read((char*)data.data(),size))throw 1;return data;
}
void put(const fs::path& dst,const Bytes& b){
 auto tmp=dst.parent_path()/(unique()+L".part");
 HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(f==INVALID_HANDLE_VALUE)throw 1;
 DWORD count=0;bool ok=WriteFile(f,b.data(),DWORD(b.size()),&count,nullptr)&&count==b.size();CloseHandle(f);
 if(!ok||!MoveFileExW(tmp.c_str(),dst.c_str(),MOVEFILE_REPLACE_EXISTING)){DeleteFileW(tmp.c_str());throw 1;}
}
bool png(const Bytes& b){
 if(b.size()<33||b.size()>16777216||memcmp(b.data(),"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16))return false;
 auto num=[&](int n){return (unsigned(b[n])<<24)|(b[n+1]<<16)|(b[n+2]<<8)|b[n+3];};
 auto w=num(16),h=num(20);return w&&h&&w<=8192&&h<=8192&&w*h<=32000000;
}
bool online=false;
fs::path pending;
ULONGLONG deadline=0;
wstring summary=L"等待连接";
void publish(const Bytes& b,bool image){
 if(!ready()||b.empty()||(image?!png(b):b.size()>262144))throw 1;
 // Keep the status for the latest request. Unique online messages remain independent.
 auto file=online ? (L"HS-Mac-"+unique()+(image?L".png":L".txt")) : wstring(image?L"toMac.png":L"toMac.txt");
 if(!online)fs::remove(wire/(image?L"toMac.txt":L"toMac.png"));
 put(wire/file,b);
 pending=fs::path(file).replace_extension(L".ok");
 deadline=GetTickCount64()+30000;
 summary=online?L"等待 Mac 确认":L"未检测到 Mac，等待确认";
}
void copyMovie(fs::path from,fs::path dest){
 auto tmp=dest;tmp+=L".part";bool ok=CopyFileW(from.c_str(),tmp.c_str(),TRUE);
 if(ok&&!MoveFileW(tmp.c_str(),dest.c_str())){DeleteFileW(tmp.c_str());ok=false;}
 PostMessageW(win,finished,ok,0);busy=false;
}
bool capture(const fs::path& p){
 try{
  if(!ready()||!plain(p)||!fs::is_regular_file(p))return false;
  if(p.extension()==L".png"){publish(read(p,16777216),true);return true;}
  if(p.extension()!=L".mp4"||busy)return false;
  if(copier.joinable())copier.join();
  auto dest=inbox(true,true)/(unique()+L".mp4");busy=true;
  try{copier=std::thread(copyMovie,p,dest);}catch(...){busy=false;throw;}
  return true;
 }catch(...){return false;}
}
struct Clipboard{Clipboard(){if(!OpenClipboard(win))throw 1;}~Clipboard(){CloseClipboard();}};
void fromClipboard(){
 try{
  Clipboard lock;
  if(IsClipboardFormatAvailable(CF_BITMAP)){
   HBITMAP h=(HBITMAP)GetClipboardData(CF_BITMAP);if(!h)throw 1;
   Gdiplus::Bitmap bitmap(h,nullptr);
   CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
   ComPtr<IStream> stream;if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))||bitmap.Save(stream.Get(),&encoder,nullptr)!=Gdiplus::Ok)throw 1;
   STATSTG st{};stream->Stat(&st,STATFLAG_NONAME);if(st.cbSize.QuadPart>16777216)throw 1;
   Bytes b(st.cbSize.LowPart);ULONG n=0;stream->Seek({},STREAM_SEEK_SET,nullptr);stream->Read(b.data(),ULONG(b.size()),&n);if(n!=b.size())throw 1;publish(b,true);
  }else{
   HANDLE h=GetClipboardData(CF_UNICODETEXT);if(!h)throw 1;
   auto p=(const wchar_t*)GlobalLock(h);if(!p)throw 1;
   size_t len=wcsnlen(p,GlobalSize(h)/2);Bytes b(262144);
   int n=len<=262144?WideCharToMultiByte(CP_UTF8,0,p,int(len),(char*)b.data(),int(b.size()),nullptr,nullptr):0;GlobalUnlock(h);
   if(!n)throw 1;b.resize(n);publish(b,false);
  }
  note(summary.c_str());
 }catch(...){note(L"发送失败，请检查共享、格式和文件大小");}
}
struct DeleteBitmap{void operator()(HBITMAP h)const{if(h)DeleteObject(h);}};
using BitmapHandle=std::unique_ptr<std::remove_pointer_t<HBITMAP>,DeleteBitmap>;
BitmapHandle decodeImage(const Bytes& b){
  if(!png(b))return {};
  ComPtr<IStream> stream;if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))throw 1;
  if(FAILED(stream->Write(b.data(),ULONG(b.size()),nullptr)))throw 1;stream->Seek({},STREAM_SEEK_SET,nullptr);
  Gdiplus::Bitmap bmp(stream.Get());if(bmp.GetLastStatus()!=Gdiplus::Ok)return {};HBITMAP h=nullptr;
  if(bmp.GetHBITMAP(Gdiplus::Color(255,255,255),&h)!=Gdiplus::Ok)throw 1;
  return BitmapHandle(h);
}
bool paste(const Bytes& b,bool image,BitmapHandle& bitmap){
 Clipboard lock;
 if(image){
  if(!bitmap||!EmptyClipboard()||!SetClipboardData(CF_BITMAP,bitmap.get()))return false;
  UINT fmt=RegisterClipboardFormatW(L"PNG");
  HGLOBAL data=fmt?GlobalAlloc(GMEM_MOVEABLE,b.size()):nullptr;
  if(data){
   if(auto dst=GlobalLock(data)){
    memcpy(dst,b.data(),b.size());GlobalUnlock(data);
    if(!SetClipboardData(fmt,data))GlobalFree(data);
   }else GlobalFree(data);
  }
  bitmap.release();
 }else{
  int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char*)b.data(),int(b.size()),nullptr,0);if(!n)throw 1;
  auto h=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,(n+1)*sizeof(wchar_t));auto p=(wchar_t*)GlobalLock(h);
  if(!p){GlobalFree(h);return false;}
  MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char*)b.data(),int(b.size()),p,n);GlobalUnlock(h);
  if(!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,h)){GlobalFree(h);return false;}
 }
 return true;
}
void saveImage(){
 if(!lastImage.empty()){auto p=inbox(false,false)/(unique()+L".png");put(p,lastImage);lastFile=p;lastImage.clear();}
}
void reveal(){
 try{saveImage();if(!lastFile.empty()&&plain(lastFile)){
 auto pid=ILCreateFromPathW(lastFile.c_str());if(pid){SHOpenFolderAndSelectItems(pid,0,nullptr,0);ILFree(pid);}
 }}catch(...){note(L"保存失败，请检查共享");}
}
struct Result{
 fs::path incoming,video,source;
 std::vector<fs::path> ack;
 bool peer=false,connected=false;
 Bytes data;
 BitmapHandle bitmap;
 bool pic=false;
 bool recent=false;
 fs::file_time_type stamp{};
};
std::future<Result> pendingScan;
Result scan(fs::path folder,bool moviesDue){
 Result r;r.source=folder;
 try{
  if(!plain(folder)||!plain(folder.parent_path()))return r;
  r.connected=true;
  auto now=fs::file_time_type::clock::now();
  auto live=folder/L"Mac.live";
  r.peer=plain(live)&&fs::is_regular_file(live)&&now-fs::last_write_time(live)<std::chrono::seconds(16);
  if(moviesDue)put(folder/L"Windows.live",Bytes{'1'});
  for(auto& entry:fs::directory_iterator(folder)){
   auto p=entry.path();auto name=p.filename().wstring();
   bool modern=name.rfind(L"HS-Win-",0)==0||name.rfind(L"HS-Mac-",0)==0;
   bool legacy=name==L"toWin.png"||name==L"toWin.txt"||name==L"toMac.png"||name==L"toMac.txt";
   if((!modern&&!legacy)||!plain(p)||!fs::is_regular_file(p))continue;
   if(modern&&p.extension()==L".ok"){
    if(now-fs::last_write_time(p)>std::chrono::seconds(60))fs::remove(p);
    else if(name.rfind(L"HS-Mac-",0)==0)r.ack.push_back(p.filename());
    continue;
   }
   if(p.extension()!=L".png"&&p.extension()!=L".txt")continue;
   auto stamp=fs::last_write_time(p);
   auto age=fs::file_time_type::clock::now()-stamp;
   bool pic=p.extension()==L".png";
   if(fs::file_size(p)>(pic?16777216:262144)||age>std::chrono::seconds(30)||age< -std::chrono::seconds(10)){fs::remove(p);continue;}
   if((modern?name.rfind(L"HS-Win-",0)!=0:name[2]!=L'W')||!r.incoming.empty())continue;
   auto b=read(p,pic?16777216:262144);
   if(pic){
    r.bitmap=decodeImage(b);
    if(!r.bitmap){
     if(plain(p)&&fs::last_write_time(p)==stamp)fs::remove(p);
     continue;
    }
   }
   r.incoming=p;r.stamp=stamp;r.pic=pic;r.data=std::move(b);
  }
  if(moviesDue){
   auto dir=folder.parent_path();
   for(auto part:{L"Exchange",L"HoldShot",L"Windows 收件箱",L"视频"}){
    dir/=part;if(!plain(dir))return r;
   }
   for(auto& e:fs::directory_iterator(dir))
    if(e.path().extension()==L".mp4"&&e.path()>r.video&&plain(e.path())&&e.is_regular_file())r.video=e.path();
   if(!r.video.empty())r.recent=fs::file_time_type::clock::now()-fs::last_write_time(r.video)<std::chrono::seconds(30);
  }
 }catch(...){}
 return r;
}
void deliver(Result r){
 try{
  if(!enabled||r.source!=wire)return;
  online=r.peer;
  if(!pending.empty()){
   bool ok=std::find(r.ack.begin(),r.ack.end(),pending)!=r.ack.end();
   if(ok||GetTickCount64()>=deadline){
    summary=ok?L"Mac 已接收":L"超时，未获确认";
    auto receipt=wire/pending;pending.clear();
    note(summary.c_str());
    if(ok)fs::remove(receipt);
   }
  }
  if(!r.incoming.empty()){
   auto& p=r.incoming;auto& b=r.data;bool pic=r.pic;
   if(!plain(p)||fs::last_write_time(p)!=r.stamp||fs::file_time_type::clock::now()-r.stamp>std::chrono::seconds(30))return;
   if(!paste(b,pic,r.bitmap))return;
   if(plain(p)&&fs::last_write_time(p)==r.stamp){
    if(p.filename().wstring().rfind(L"HS-Win-",0)==0){
     auto receipt=p;receipt.replace_extension(L".ok");try{put(receipt,Bytes{'1'});}catch(...){}
    }
    fs::remove(p);
   }
   lastFile.clear();lastImage.clear();
   if(pic){lastImage=std::move(b);if(store)saveImage();note(store?L"收到截图 · 点击查看":L"截图已复制 · Ctrl+V 粘贴，点击保存并查看");}
   else note(L"收到文字 · Ctrl+V 粘贴");
   return;
  }
  static fs::path last;
  if(!r.video.empty()&&last!=r.video){
   if(!last.empty()||r.recent){lastImage.clear();lastFile=r.video;note(L"收到 Mac 录屏，点击查看");}
   last=r.video;
  }
 }catch(...){}
}
// No directory walk or share probe on the mouse thread during idle polls.
void schedule(){
 try{
  if(!enabled)return;
  if(pendingScan.valid()){
   if(pendingScan.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
   deliver(pendingScan.get());
  }
  static ULONGLONG next=0;auto now=GetTickCount64();bool due=now>=next;
  if(due)next=now+4000;
  pendingScan=std::async(std::launch::async,[folder=wire,due]{
   auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
   Result result=scan(folder,due);
   if(SUCCEEDED(hr))CoUninitialize();
   return result;
  });
 }catch(...){}
}
void stop(){
 if(hot)UnregisterHotKey(win,send);hot=false;KillTimer(win,33);enabled=false;pending.clear();online=false;summary=L"等待连接";
 lastImage.clear();lastFile.clear();if(guard){CloseHandle(guard);guard=nullptr;}
}
void start(){
 if(root.empty())return;
 wire=root/L".clipbridge";
 guard=CreateMutexW(nullptr,FALSE,L"Local\\ExchangeClipboard3060");
 if(!guard||GetLastError()==ERROR_ALREADY_EXISTS){stop();note(L"传输已被旧程序占用，请先退出旧程序");return;}
 try{if(!plain(root))throw 1;fs::create_directory(wire);if(!plain(wire))throw 1;}catch(...){stop();note(L"共享目录不可用");return;}
 enabled=true;hot=RegisterHotKey(win,send,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'S');SetTimer(win,33,900,nullptr);
 if(!hot)note(L"快捷键被占用，可用托盘发送");
}
void configure(){
 if(enabled||busy){note(L"请先关闭跨设备传输并等录屏发送完成");return;}
 wchar_t buf[MAX_PATH]{};
 BROWSEINFOW b{};b.hwndOwner=win;b.lpszTitle=L"选择已共享给 Mac 的专用文件夹（共享根目录）";
 b.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
 auto id=SHBrowseForFolderW(&b);if(!id)return;
 auto ok=SHGetPathFromIDListW(id,buf);CoTaskMemFree(id);
 if(!ok||!plain(buf)||fs::path(buf)==fs::path(buf).root_path()){note(L"请选择专用共享文件夹");return;}
 root=buf;
 if(RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\HoldShot",L"ShareRoot",REG_SZ,buf,(wcslen(buf)+1)*sizeof(wchar_t))!=ERROR_SUCCESS){note(L"无法保存设置");return;}
 start();save(L"RelayEnabled",enabled);
}
void initRelay(){
 wchar_t dir[MAX_PATH]{};DWORD bytes=sizeof(dir);
 automatic=pref(L"RelayAuto",0);store=pref(L"RelaySave",0);
 if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\HoldShot",L"ShareRoot",RRF_RT_REG_SZ,nullptr,dir,&bytes)==ERROR_SUCCESS&&fs::path(dir).is_absolute()){
  root=dir;if(pref(L"RelayEnabled",1))start();return;
 }
 wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,32768);
 std::ifstream file(fs::path(path).parent_path()/L"share.txt");string line;
 if(std::getline(file,line)&&!line.empty()){
  if(line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
  try{root=fs::u8path(line);}catch(...){return;}if(!root.is_absolute()){root.clear();return;}automatic=pref(L"RelayAuto",0);store=pref(L"RelaySave",0);
  if(pref(L"RelayEnabled",1))start();
 }
}
void menu(HMENU m){
 AppendMenuW(m,MF_SEPARATOR,0,nullptr);
 AppendMenuW(m,MF_STRING|(enabled?MF_CHECKED:0),toggle,enabled?L"跨设备传输 · 已开启":L"开启跨设备传输");
 if(!enabled){AppendMenuW(m,MF_STRING,setup,L"选择共享文件夹…");return;}
 AppendMenuW(m,MF_GRAYED,0,online?L"Mac 在线":L"未检测到 Mac 在线");
 AppendMenuW(m,MF_GRAYED,0,summary.c_str());
 AppendMenuW(m,MF_STRING,send,hot?L"发送剪贴板到 Mac\tCtrl+Alt+S":L"发送剪贴板到 Mac");
 AppendMenuW(m,MF_STRING|(automatic?MF_CHECKED:0),autoShot,L"自动发送截图");
 AppendMenuW(m,MF_STRING|(store?MF_CHECKED:0),autoSave,L"自动保存收到的截图");
 if(!lastImage.empty())AppendMenuW(m,MF_STRING,keep,L"保存收到的截图");
 AppendMenuW(m,MF_STRING,shots,L"打开截图收件夹");
 AppendMenuW(m,MF_STRING,movies,L"打开录屏收件夹");
}
bool command(int id){
 if(id<toggle||id>setup)return false;
 try{
 if(id==setup||(id==toggle&&root.empty()))configure();
 else if(id==toggle){if(enabled)stop();else start();save(L"RelayEnabled",enabled);}
 else if(id==send)fromClipboard();
 else if(id==keep)reveal();
 else if(id==autoShot){automatic=!automatic;save(L"RelayAuto",automatic);}
 else if(id==autoSave){store=!store;save(L"RelaySave",store);}
 else ShellExecuteW(win,L"open",inbox(false,id==movies).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
 }catch(...){note(L"路径不可用");}return true;
}
}
bool relayButton=false;
bool relayReady(bool& automatic){automatic=Relay::automatic;return Relay::enabled&&Relay::ready();}
bool relaySend(const wstring& file){return Relay::capture(file);}
