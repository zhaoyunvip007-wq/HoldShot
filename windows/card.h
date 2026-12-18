#pragma once
#include <roapi.h>
#include <robuffer.h>
#include <windows.storage.streams.h>
#include <asyncinfo.h>

namespace Card {
// Minimal WinRT ABI declarations for the Windows 11 OCR and imaging APIs
// missing from MinGW. Unused methods preserve their WinMD slot positions.
using ABI::Windows::Storage::Streams::IBuffer;
using ABI::Windows::Storage::Streams::IBufferFactory;
struct Result:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE lines(IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE angle(IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE text(HSTRING*)=0;
};
struct Recognition:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE setHandler(IUnknown*)=0;
 virtual HRESULT STDMETHODCALLTYPE getHandler(IUnknown**)=0;
 virtual HRESULT STDMETHODCALLTYPE results(Result**)=0;
};
struct Engine:IInspectable{virtual HRESULT STDMETHODCALLTYPE recognize(IInspectable*,Recognition**)=0;};
struct Engines:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE limit(UINT32*)=0;
 virtual HRESULT STDMETHODCALLTYPE languages(IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE supports(IInspectable*,boolean*)=0;
 virtual HRESULT STDMETHODCALLTYPE language(IInspectable*,Engine**)=0;
 virtual HRESULT STDMETHODCALLTYPE profile(Engine**)=0;
};
struct Software:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE copy(IInspectable*,IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE convert(IInspectable*,int,IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE alpha(IInspectable*,int,int,IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE create(IBuffer*,int,int,int,IInspectable**)=0;
};
template<class T>ComPtr<T> factory(const wchar_t* name,REFIID id){
 HSTRING s=nullptr;ok(WindowsCreateString(name,UINT32(wcslen(name)),&s));
 ComPtr<T> f;auto hr=RoGetActivationFactory(s,id,reinterpret_cast<void**>(f.GetAddressOf()));WindowsDeleteString(s);ok(hr);return f;
}
wstring recognize(const Relay::Bytes& raw){
 uint32_t dims[2];memcpy(dims,raw.data(),8);
 auto engines=factory<Engines>(L"Windows.Media.Ocr.OcrEngine",{0x5bffa85a,0x3384,0x3540,{0x99,0x40,0x69,0x91,0x20,0xd4,0x28,0xa8}});
 ComPtr<Engine> engine;ok(engines->profile(&engine));if(!engine)throw 1;
 auto buffers=factory<IBufferFactory>(L"Windows.Storage.Streams.Buffer",__uuidof(IBufferFactory));
 ComPtr<IBuffer> data;UINT32 n=UINT32(raw.size()-16);ok(buffers->Create(n,&data));ok(data->put_Length(n));
 ComPtr<Windows::Storage::Streams::IBufferByteAccess> access;ok(data.As(&access));
 BYTE* dest=nullptr;ok(access->Buffer(&dest));memcpy(dest,raw.data()+16,n);
 auto bitmaps=factory<Software>(L"Windows.Graphics.Imaging.SoftwareBitmap",{0xdf0385db,0x672f,0x4a9d,{0x80,0x6e,0xc2,0x44,0x2f,0x34,0x3e,0x86}});
 ComPtr<IInspectable> bmp;ok(bitmaps->create(data.Get(),87,ntohl(dims[0]),ntohl(dims[1]),&bmp));
 ComPtr<Recognition> op;ok(engine->recognize(bmp.Get(),&op));ComPtr<IAsyncInfo> info;ok(op.As(&info));
 AsyncStatus state=Started;
 for(int i=0;i<1000&&state==Started;i++){ok(info->get_Status(&state));if(state==Started)Sleep(10);}
 if(state!=Completed)throw 1;
 ComPtr<Result> result;ok(op->results(&result));HSTRING value=nullptr;ok(result->text(&value));
 wstring out=WindowsGetStringRawBuffer(value,nullptr);WindowsDeleteString(value);return out;
}
const UINT OCRReady=WM_APP+84;
std::future<wstring> result;
void ocr(wstring file){
 if(result.valid())return;
 try{
  Gdiplus::Bitmap bmp(file.c_str());auto raw=Relay::rawImage(bmp);
  result=std::async(std::launch::async,[raw=std::move(raw)]{
   wstring out;if(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED))){
    try{out=recognize(raw);}catch(...){}RoUninitialize();
   }
   PostMessageW(win,OCRReady,0,0);return out;
  });
 }catch(...){Relay::note(L"无法读取图片");}
}
void finishOCR(){
 if(!result.valid())return;
 try{
  auto s=result.get();int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0,nullptr,nullptr);
  if(!n)throw 1;Relay::Bytes bytes(n);WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),(char*)bytes.data(),n,nullptr,nullptr);
  if(!Relay::pasteText(bytes))throw 1;
  Relay::note(L"OCR 文字已复制");
 }catch(...){Relay::note(L"未识别到文字，请检查系统 OCR 语言包");}
}
void drag(wstring path){
 auto item=ILCreateFromPathW(path.c_str());if(!item)return;
 auto parent=ILClone(item);if(parent&&ILRemoveLastID(parent)){
  PCUITEMID_CHILD child=ILFindLastID(item);ComPtr<IDataObject> data;
  if(SUCCEEDED(SHCreateDataObject(parent,1,&child,nullptr,IID_PPV_ARGS(&data)))){
   DWORD effect=0;SHDoDragDrop(notice,data.Get(),nullptr,DROPEFFECT_COPY,&effect);
  }
 }
 ILFree(parent);ILFree(item);
}
struct Pin{
 std::unique_ptr<Gdiplus::Bitmap> image;
 bool edit=false;POINT start{},end{};
};
LRESULT CALLBACK pinned(HWND h,UINT m,WPARAM w,LPARAM l){
 auto p=reinterpret_cast<Pin*>(GetWindowLongPtrW(h,GWLP_USERDATA));
 if(!p)return DefWindowProcW(h,m,w,l);
 RECT r;GetClientRect(h,&r);
 if(m==WM_NCDESTROY){SetWindowLongPtrW(h,GWLP_USERDATA,0);delete p;}
 if(m==WM_RBUTTONUP||m==WM_LBUTTONDBLCLK){DestroyWindow(h);return 0;}
 if(m==WM_LBUTTONDOWN){
  if(!p->edit)return SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);
  p->start=p->end={GET_X_LPARAM(l),GET_Y_LPARAM(l)};SetCapture(h);return 0;
 }
 if((m==WM_MOUSEMOVE||m==WM_LBUTTONUP)&&GetCapture()==h){
  p->end={clamp<LONG>(GET_X_LPARAM(l),0,r.right),clamp<LONG>(GET_Y_LPARAM(l),0,r.bottom)};
  InvalidateRect(h,nullptr,FALSE);
  if(m==WM_LBUTTONUP){
   ReleaseCapture();
   if(abs(p->end.x-p->start.x)<3||abs(p->end.y-p->start.y)<3)return 0;
   int width=p->image->GetWidth(),height=p->image->GetHeight();
   Frame f({0,0,width,height},width,height,false);
   if(!f.bits||!f.old)return 0;
   {Gdiplus::Graphics g(f.dc);g.DrawImage(p->image.get(),0,0,width,height);
    g.ScaleTransform(float(width)/r.right,float(height)/r.bottom);
    Gdiplus::Pen pen(Gdiplus::Color(255,66,83),3);g.DrawRectangle(&pen,int(min(p->start.x,p->end.x)),int(min(p->start.y,p->end.y)),int(abs(p->end.x-p->start.x)),int(abs(p->end.y-p->start.y)));}
   GdiFlush();auto file=savePNG(f);
   if(!file.empty()){message(L"标注副本",7000,file);DestroyWindow(h);}
  }return 0;
 }
 if(m==WM_PAINT){
  PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);
  {Gdiplus::Graphics g(dc);g.DrawImage(p->image.get(),0,0,int(r.right),int(r.bottom));}
  if(GetCapture()==h){RECT box{min(p->start.x,p->end.x),min(p->start.y,p->end.y),max(p->start.x,p->end.x),max(p->start.y,p->end.y)};DrawFocusRect(dc,&box);}
  EndPaint(h,&ps);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
void pin(const wstring& path,bool edit){
 WNDCLASSW wc{};wc.style=CS_DBLCLKS;wc.lpfnWndProc=pinned;wc.hInstance=instance;wc.lpszClassName=L"HoldShot.Pin";wc.hCursor=LoadCursorW(nullptr,IDC_CROSS);RegisterClassW(&wc);
 auto p=make_unique<Pin>();p->image=make_unique<Gdiplus::Bitmap>(path.c_str());p->edit=edit;
 int w=p->image->GetWidth(),h=p->image->GetHeight();if(w<1||h<1)return;
 double ratio=min({1.,double(u(740))/w,double(u(500))/h});
 auto handle=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"HoldShot",WS_POPUP,screen.left+u(60),screen.top+u(80),max(1,int(w*ratio)),max(1,int(h*ratio)),nullptr,nullptr,instance,nullptr);
 if(handle){SetWindowLongPtrW(handle,GWLP_USERDATA,LONG_PTR(p.release()));ShowWindow(handle,SW_SHOWNOACTIVATE);
  Relay::note(edit?L"拖出矩形另存标注副本，右键取消":L"拖动置顶图，右键关闭");}
}
bool active(){return savedPath.size()>4&&savedPath.substr(savedPath.size()-4)==L".png";}
void paint(HDC dc){
 Gdiplus::Bitmap image(savedPath.c_str());
 {Surface c(dc,scale);c.box(0,0,400,136,0,0x11151b);
  if(image.GetWidth()&&image.GetHeight()){
   float ratio=min(144.f/image.GetWidth(),108.f/image.GetHeight()),w=ratio*image.GetWidth(),h=ratio*image.GetHeight();
   c.g.DrawImage(&image,Gdiplus::RectF(84-w/2,68-h/2,w,h));
  }
  c.label(170,25,188,toast,12,0xdde5ed,0,false);c.label(365,25,24,L"×",18,0xffffff,1,false);
  const bool clickable=!Relay::shot.delivered&&!Relay::shot.pending;
  auto label=Relay::shot.delivered?tr(L"Mac 已接收",L"Received by Mac"):
             Relay::shot.pending?tr(L"发送中…",L"Sending…"):
             Relay::ready()?tr(L"发送到 Mac",L"Send to Mac"):tr(L"连接 Mac…",L"Connect to Mac…");
  c.box(168,44,218,36,10,clickable?0x22e3b5:0x25323a);
  c.label(168,62,218,label,13,clickable?0x11151b:0xb0beca,1,true);
  const wchar_t* labels[]={L"钉屏",L"OCR",L"标注",L"定位"};
  for(int i=0;i<4;i++)c.label(168+55*i,104,54,labels[i],13,0xf4f8fb,1,true);
 }
}
}
