#pragma once
#include "../wire/wire.h"
#include <wincred.h>
#include <windns.h>
#include <fstream>
#include <future>
#include <mutex>
namespace Relay {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
fs::path root,lastFile;
bool enabled=false,hot=false,automatic=false,store=false,online=false;
HS* endpoint=nullptr;
std::atomic<uint64_t> completed{0};
uint64_t token=0;
const UINT dispatch=WM_APP+61,ended=WM_APP+62;
constexpr wchar_t credential[]=L"HoldShot.Wire.v4";
wstring summary=L"Wire 已关闭";
Bytes lastImage;

const int toggle=701,send=702,shots=703,movies=704,autoShot=705,autoSave=706,keep=707,setup=708,recopy=709;
void note(const wchar_t* msg){
 NOTIFYICONDATAW n=tray;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_INFO;
 wcscpy_s(n.szInfoTitle,L"HoldShot");wcsncpy_s(n.szInfo,msg,_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&n);
}
bool plain(const fs::path& p){auto a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
bool ready(){return enabled&&online&&endpoint;}
fs::path inbox(bool mac,bool film){
 if(root.empty()||!plain(root))throw 1;auto d=root;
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

// One visible card, one local receipt tag. A new capture detaches the
// previous card even if its ACK arrives later on the same connection.
struct ShotReceipt {
 uint32_t serial=0,pending=0;
 bool delivered=false;
 void reset(){pending=0;delivered=false;}
 uint32_t begin(){if(++serial==0)++serial;return pending=serial;}
 bool accept(const Bytes& data,bool success){
  if(!pending||data.size()!=4)return false;
  uint32_t id;memcpy(&id,data.data(),4);
  if(ntohl(id)!=pending)return false;
  pending=0;delivered=success;return true;
 }
} shot;
void cardFeedback(const wchar_t* msg){
 toast=msg;
 if(win&&notice&&IsWindowVisible(notice)){
  SetTimer(win,7,7000,nullptr);InvalidateRect(notice,nullptr,FALSE);
 }
}
void status(wstring msg){ui.wire=summary=msg;bool changed=ui.online!=online||ui.wireEnabled!=enabled;
 ui.online=online;ui.wireEnabled=enabled;
 if(!ready()&&shot.pending){
  shot.reset();cardFeedback(tr(L"连接中断，未确认接收",L"Delivery unconfirmed"));
 }
 if(changed&&notice)InvalidateRect(notice,nullptr,FALSE);
 if(win&&changed)syncUI();else refreshUI();}
Bytes rawImage(Gdiplus::Bitmap& bmp){
 auto w=bmp.GetWidth(),h=bmp.GetHeight();
 if(!w||!h||w>8192||h>8192||w*h>32000000)throw 1;
 Gdiplus::BitmapData bits{};Gdiplus::Rect rect(0,0,w,h);Bytes b(16+4*w*h);
 uint32_t words[]={htonl(w),htonl(h),htonl(96),0};memcpy(b.data(),words,16);
 if(bmp.LockBits(&rect,Gdiplus::ImageLockModeRead,PixelFormat32bppPARGB,&bits)!=Gdiplus::Ok)throw 1;
 for(unsigned y=0;y<h;y++)memcpy(b.data()+16+y*w*4,(BYTE*)bits.Scan0+int(y)*bits.Stride,w*4);
 bmp.UnlockBits(&bits);return b;
}
void submit(int type,const Bytes& b){
 if(!ready()||!hs_send(endpoint,type,b.data(),int(b.size())))throw 1;
 status(L"等待 Mac 确认");
}
bool capture(const fs::path& p,bool tracked=false){
 try{
  if(!ready()||!plain(p)||!fs::is_regular_file(p))return false;
  if(p.extension()==L".png"){
   Gdiplus::Bitmap bmp(p.c_str());auto raw=rawImage(bmp);
   if(!tracked)submit(17,raw);
   else{
    if(shot.pending||shot.delivered)return false;
    if(!hs_send_shot(endpoint,raw.data(),int(raw.size()),shot.begin())){shot.reset();return false;}
    status(L"等待 Mac 确认");
   }
  }
  else if(p.extension()==L".mp4"){auto path=p.u8string();submit(32,Bytes(path.begin(),path.end()));}
  else return false;
  return true;
 }catch(...){return false;}
}
// A clipboard manager can briefly own the clipboard when a message arrives.
struct Clipboard {
 explicit Clipboard(HWND owner=win){
  for(int pause:{0,4,8,16,32,48,64}){
   if(pause)Sleep(pause);
   if(OpenClipboard(owner))return;
  }
  throw 1;
 }
 Clipboard(const Clipboard&)=delete;
 ~Clipboard(){CloseClipboard();}
};
void fromClipboard(){
 try{
  Clipboard lock;
  if(IsClipboardFormatAvailable(CF_BITMAP)){
   HBITMAP h=(HBITMAP)GetClipboardData(CF_BITMAP);if(!h)throw 1;
   Gdiplus::Bitmap bitmap(h,nullptr);
   submit(17,rawImage(bitmap));
  }else{
   HANDLE h=GetClipboardData(CF_UNICODETEXT);if(!h)throw 1;
   auto p=(const wchar_t*)GlobalLock(h);if(!p)throw 1;
   size_t len=wcsnlen(p,GlobalSize(h)/2);Bytes b(262144);
   int n=len<=262144?WideCharToMultiByte(CP_UTF8,0,p,int(len),(char*)b.data(),int(b.size()),nullptr,nullptr):0;GlobalUnlock(h);
   if(!n)throw 1;b.resize(n);submit(16,b);
  }
  note(summary.c_str());
 }catch(...){note(L"发送失败，请检查连接、格式和文件大小");}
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
struct GlobalBlock {
 HGLOBAL value;
 explicit GlobalBlock(size_t size):value(GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,size)){if(!value)throw 1;}
 GlobalBlock(const GlobalBlock&)=delete;
 ~GlobalBlock(){if(value)GlobalFree(value);}
 BYTE* lock(){auto p=static_cast<BYTE*>(GlobalLock(value));if(!p)throw 1;return p;}
 void unlock(){GlobalUnlock(value);}
 bool offer(UINT type){
  if(!type||!SetClipboardData(type,value))return false;
  value=nullptr;return true;
 }
};

// Windows image targets disagree about the preferred format. Offer a real
// bottom-up, DWORD-aligned 24-bit DIB first, plus encoded PNG and HBITMAP.
// The 24-bit path composites premultiplied BGRA over white (no alpha ambiguity).
bool publishPicture(HWND owner,const Bytes& raw,const Bytes& encoded){
 if(!owner||raw.size()<16||encoded.empty())return false;
 uint32_t dims[2];memcpy(dims,raw.data(),8);
 const unsigned w=ntohl(dims[0]),h=ntohl(dims[1]);
 if(!w||!h||w>8192||h>8192||w*h>32000000||raw.size()!=16+4*w*h)return false;
 const unsigned stride=(3*w+3)&~3u;
 GlobalBlock dib(sizeof(BITMAPINFOHEADER)+stride*h),pngData(encoded.size());
 auto header=reinterpret_cast<BITMAPINFOHEADER*>(dib.lock());
 header->biSize=sizeof(*header);header->biWidth=w;header->biHeight=h;
 header->biPlanes=1;header->biBitCount=24;header->biCompression=BI_RGB;
 header->biSizeImage=stride*h;
 for(unsigned y=0;y<h;y++){
  auto dst=reinterpret_cast<BYTE*>(header+1)+(h-1-y)*stride;
  auto src=raw.data()+16+y*w*4;
  for(unsigned x=0;x<w;x++,src+=4,dst+=3){
   int white=255-src[3];
   for(int k=0;k<3;k++)dst[k]=BYTE(min(255,src[k]+white));
  }
 }
 auto dc=GetDC(nullptr);
 BitmapHandle bitmap(dc?CreateDIBitmap(dc,header,CBM_INIT,header+1,reinterpret_cast<BITMAPINFO*>(header),DIB_RGB_COLORS):nullptr);
 if(dc)ReleaseDC(nullptr,dc);
 dib.unlock();
 memcpy(pngData.lock(),encoded.data(),encoded.size());pngData.unlock();
 UINT format=RegisterClipboardFormatW(L"PNG");
 {
  Clipboard guard(owner);
  if(!EmptyClipboard()||!dib.offer(CF_DIB))return false;
  if(bitmap&&SetClipboardData(CF_BITMAP,bitmap.get()))bitmap.release();
  pngData.offer(format);
 }
 // Never acknowledge an image solely because a tray notification was posted.
 Clipboard readback(owner);
 if(GetClipboardOwner()!=owner)return false;
 auto block=GetClipboardData(CF_DIB);
 if(!block||GlobalSize(block)<sizeof(BITMAPINFOHEADER)+stride*h)return false;
 auto info=static_cast<const BITMAPINFOHEADER*>(GlobalLock(block));
 if(!info)return false;
 bool valid=info->biWidth==LONG(w)&&info->biHeight==LONG(h)&&info->biBitCount==24;
 GlobalUnlock(block);return valid;
}
Bytes encodePicture(const Bytes& raw){
 uint32_t wh[2];memcpy(wh,raw.data(),8);int w=ntohl(wh[0]),h=ntohl(wh[1]);
 Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppPARGB,const_cast<BYTE*>(raw.data()+16));
 CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
 ComPtr<IStream> stream;ok(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
 if(bmp.Save(stream.Get(),&encoder,nullptr)!=Gdiplus::Ok)throw 1;
 STATSTG st{};ok(stream->Stat(&st,STATFLAG_NONAME));if(!st.cbSize.QuadPart||st.cbSize.QuadPart>150000000)throw 1;
 Bytes bytes(st.cbSize.LowPart);ULONG n=0;
 ok(stream->Seek({},STREAM_SEEK_SET,nullptr));ok(stream->Read(bytes.data(),ULONG(bytes.size()),&n));
 if(n!=bytes.size())throw 1;
 return bytes;
}
bool pasteText(const Bytes& b){
 Clipboard lock;
  int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char*)b.data(),int(b.size()),nullptr,0);if(!n)throw 1;
  auto h=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,(n+1)*sizeof(wchar_t));auto p=(wchar_t*)GlobalLock(h);
  if(!p){GlobalFree(h);return false;}
  MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char*)b.data(),int(b.size()),p,n);GlobalUnlock(h);
  if(!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,h)){GlobalFree(h);return false;}
 return true;
}
void saveImage(){
 if(!lastImage.empty()){auto p=inbox(false,false)/(unique()+L".png");put(p,lastImage);lastFile=p;lastImage.clear();}
}
void reveal(){
 try{saveImage();if(!lastFile.empty()&&plain(lastFile)){
 auto pid=ILCreateFromPathW(lastFile.c_str());if(pid){SHOpenFolderAndSelectItems(pid,0,nullptr,0);ILFree(pid);}
 }}catch(...){note(L"保存失败，请检查连接");}
}

struct Event{uint64_t id;int kind;Bytes data;std::promise<int> done;};
std::mutex eventLock;
std::vector<std::shared_ptr<Event>> events;
int callback(uint64_t id,int kind,const uint8_t* p,int n){
 auto e=std::make_shared<Event>();e->id=id;e->kind=kind;if(n)e->data.assign(p,p+n);
 auto f=e->done.get_future();
 {std::lock_guard<std::mutex> l(eventLock);events.push_back(e);}
 if(!PostMessageW(win,dispatch,0,0))return 0;
 return f.get();
}
int receive(Event& e){
 if(!enabled||token!=e.id)return 0;
 auto& b=e.data;
 switch(e.kind){
 case 100:{
  wstring q=L"请核对 Mac 上的配对码："+wstring(b.begin(),b.end())+L"\n仅在两端一致时允许对方写入剪贴板和发送录屏。";
  return MessageBoxW(win,q.c_str(),L"HoldShot Wire",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION|MB_TOPMOST)==IDYES&&e.id==token;
 }
 case 101:{
  CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=const_cast<wchar_t*>(credential);
  c.CredentialBlob=b.data();c.CredentialBlobSize=DWORD(b.size());c.Persist=CRED_PERSIST_LOCAL_MACHINE;
  return CredWriteW(&c,0)!=0;
 }
 case 102:online=true;status(L"Mac · TLS 1.3  /  点击测速");break;
 case 103:{uint32_t us;memcpy(&us,b.data(),4);wchar_t t[32];swprintf(t,32,L"%.2f ms",ntohl(us)/1000.);ui.rtt=t;refreshUI();break;}
 case 106:{
  uint32_t values[2];memcpy(values,b.data(),8);wchar_t t[48];
  swprintf(t,48,L"P50 %.2f · P95 %.2f ms",ntohl(values[0])/1000.,ntohl(values[1])/1000.);
  ui.rtt=L"100 RTT";status(t);break;
 }
 case 104:case 105:{
  const bool accepted=e.kind==104;
  if(shot.accept(b,accepted))cardFeedback(accepted?tr(L"Mac 已接收",L"Received by Mac"):tr(L"对端未接收，请重试",L"Rejected · retry"));
  status(accepted?L"Mac 已接收":L"对端未接收");break;
 }
 case 16:{if(std::find(b.begin(),b.end(),0)!=b.end()||!pasteText(b))return 0;status(L"已收到文字");break;}
 case 17:{
  lastFile.clear();lastImage.clear();
  try{lastImage=encodePicture(b);}catch(...){status(L"图片解码失败");return 0;}
  bool copied=false;
  try{copied=publishPicture(win,b,lastImage);}catch(...){}
  if(store){try{saveImage();}catch(...){note(L"自动保存失败，可从托盘重试");}}
  status(copied?L"截图已复制 · Ctrl+V":L"未复制 · 可在托盘重试");
  note(copied?L"截图已复制 · Ctrl+V 粘贴，点击查看":L"剪贴板忙 · 右键托盘选择重新复制");
  return copied;
 }
 case 33:lastImage.clear();lastFile=fs::u8path(std::string(b.begin(),b.end()));note(L"收到 Mac 录屏，点击查看");break;
 default:return 0;
 }
 return 1;
}
void process(){
 decltype(events) work;
 {std::lock_guard<std::mutex> l(eventLock);work.swap(events);}
 for(auto& e:work){int result=0;try{result=receive(*e);}catch(...){}e->done.set_value(result);}
}
DNS_SERVICE_REGISTER_REQUEST registration{};
void WINAPI registered(DWORD,PVOID,PDNS_SERVICE_INSTANCE service){if(service)DnsServiceFreeInstance(service);}
void advertise(bool on){
 if(!on){if(registration.pServiceInstance)DnsServiceDeRegister(&registration,nullptr);return;}
 if(!registration.pServiceInstance){
  wchar_t name[256];DWORD n=256;if(!GetComputerNameW(name,&n))return;
  auto host=wstring(name)+L".local";auto service=wstring(name)+L"._holdshot._tcp.local";
  registration.Version=1;registration.pRegisterCompletionCallback=registered;
  registration.pServiceInstance=DnsServiceConstructInstance(service.c_str(),host.c_str(),nullptr,nullptr,49384,0,0,0,nullptr,nullptr);
 }
 if(registration.pServiceInstance)DnsServiceRegister(&registration,nullptr);
}
void listenWire(){
 if(!enabled||endpoint)return;
 auto dir=inbox(false,true).u8string();Bytes secret;PCREDENTIALW c=nullptr;
 if(CredReadW(credential,CRED_TYPE_GENERIC,0,&c)){
  secret.assign(c->CredentialBlob,c->CredentialBlob+c->CredentialBlobSize);CredFree(c);if(secret.size()!=32)throw 1;
 }
 completed.store(0);auto id=++token;auto conn=endpoint=hs_new(id,callback);if(!conn)throw 1;
 status(secret.empty()?L"等待 Mac 配对":L"等待 Mac 重连");
 std::thread([conn,id,dir,secret=std::move(secret)]()mutable{
  hs_run(conn,nullptr,secret.empty()?nullptr:secret.data(),dir.c_str());
  if(!secret.empty())SecureZeroMemory(secret.data(),secret.size());
  completed.store(id);PostMessageW(win,ended,id,0);
 }).detach();
}
void disconnected(uint64_t id){
 if(!endpoint||completed.load()!=id)return;
 hs_free(endpoint);endpoint=nullptr;online=false;ui.rtt=L"—";
 if(enabled){status(L"连接断开");SetTimer(win,34,1000,nullptr);}
}
void stop(){
 if(hot)UnregisterHotKey(win,send);hot=false;KillTimer(win,34);enabled=online=false;
 if(endpoint){hs_stop(endpoint);++token;}
 advertise(false);ui.rtt=L"—";status(L"Wire 已关闭");
}
void start(){
 try{enabled=true;hot=!::paused&&RegisterHotKey(win,send,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'S');
  advertise(true);listenWire();
 }catch(...){stop();note(L"Wire 启动失败");}
}
void initRelay(){
 automatic=pref(L"WireAuto",0);store=pref(L"RelaySave",0);
 auto base=folder(FOLDERID_LocalAppData);if(base.empty())return;root=base;
 if(pref(L"WireEnabled",0))start();
}
void menu(HMENU m){
 AppendMenuW(m,MF_SEPARATOR,0,nullptr);
 AppendMenuW(m,MF_STRING|(enabled?MF_CHECKED:0),toggle,enabled?L"跨设备传输 · 已开启":L"开启跨设备传输");
 AppendMenuW(m,MF_STRING,setup,L"解除 Wire 配对…");if(!enabled)return;
 AppendMenuW(m,MF_GRAYED,0,online?L"Mac 在线":L"未检测到 Mac 在线");
 AppendMenuW(m,MF_GRAYED,0,summary.c_str());
 AppendMenuW(m,MF_STRING,send,hot?L"发送剪贴板到 Mac\tCtrl+Alt+S":L"发送剪贴板到 Mac");
 AppendMenuW(m,MF_STRING|(automatic?MF_CHECKED:0),autoShot,L"自动发送截图");
 AppendMenuW(m,MF_STRING|(store?MF_CHECKED:0),autoSave,L"自动保存收到的截图");
 if(!lastImage.empty()||lastFile.extension()==L".png")AppendMenuW(m,MF_STRING,recopy,L"重新复制收到的截图");
 if(!lastImage.empty())AppendMenuW(m,MF_STRING,keep,L"保存收到的截图");
 AppendMenuW(m,MF_STRING,shots,L"打开截图收件夹");
 AppendMenuW(m,MF_STRING,movies,L"打开录屏收件夹");
}
bool command(int id){
 if(id<toggle||id>recopy)return false;
 try{
 if(id==setup){
  if(MessageBoxW(win,L"解除配对并关闭 Wire？请同时在 Mac 解除。",title,MB_YESNO|MB_DEFBUTTON2)==IDYES){
   stop();CredDeleteW(credential,CRED_TYPE_GENERIC,0);save(L"WireEnabled",0);
  }
 }
 else if(id==toggle){if(enabled)stop();else start();save(L"WireEnabled",enabled);}
 else if(id==send)fromClipboard();
 else if(id==recopy){
  try{
   Bytes bytes=lastImage.empty()?read(lastFile,150000000):lastImage;
   ComPtr<IStream> stream;ok(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
   ok(stream->Write(bytes.data(),ULONG(bytes.size()),nullptr));ok(stream->Seek({},STREAM_SEEK_SET,nullptr));
   Gdiplus::Bitmap image(stream.Get());
   if(!publishPicture(win,rawImage(image),bytes))throw 1;
   note(L"已重新复制截图 · Ctrl+V 粘贴");
  }catch(...){note(L"复制失败，请检查剪贴板是否被占用");}
 }
 else if(id==keep)reveal();
 else if(id==autoShot){automatic=!automatic;save(L"WireAuto",automatic);}
 else if(id==autoSave){store=!store;save(L"RelaySave",store);}
 else ShellExecuteW(win,L"open",inbox(false,id==movies).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
 }catch(...){note(L"路径不可用");}return true;
}
}
bool relayButton=false;
bool relayReady(bool& automatic){automatic=Relay::automatic;return Relay::enabled&&Relay::ready();}
bool relaySend(const wstring& file){return Relay::capture(file);}
