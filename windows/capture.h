#pragma once
#include <memory>
#include <objidl.h>
#include <gdiplus.h>

// Capture the original window into a private surface. Never use the
// desktop as a fallback, even if the target disappears or is minimized.
struct Target {
    HWND handle=nullptr;
    DWORD pid=0;
    RECT bounds{},local{};
    bool valid(RECT& r)const{
        DWORD current=0;
        return handle&&GetWindowThreadProcessId(handle,&current)&&pid==current&&
            IsWindowVisible(handle)&&!IsIconic(handle)&&!IsHungAppWindow(handle)&&GetWindowRect(handle,&r);
    }
    bool select(RECT& area){
        RECT now{},part{};
        if(!valid(now)||!IntersectRect(&part,&bounds,&area))return false;
        area=local=part;OffsetRect(&local,-bounds.left,-bounds.top);
        return true;
    }
    bool capture(Frame& out,std::unique_ptr<Frame>& surface)const{
        if(!handle)return out.grab();
        RECT now{};
        if(!valid(now))return false;
        int w=now.right-now.left,h=now.bottom-now.top;
        if(w<local.right||h<local.bottom||int64_t(w)*h>64000000)return false;
        if(!surface||surface->w!=w||surface->h!=h)
            surface=std::make_unique<Frame>(now,w,h,true);
        auto& f=*surface;
        if(!f.bits||!f.old||!out.bits||!out.old)return false;
        PatBlt(f.dc,0,0,w,h,BLACKNESS);
        if(!PrintWindow(handle,f.dc,2 /* PW_RENDERFULLCONTENT */)||!valid(now))return false;
        auto result=StretchBlt(out.dc,0,0,out.w,out.h,f.dc,local.left,local.top,
            local.right-local.left,local.bottom-local.top,SRCCOPY);
        GdiFlush();return result!=FALSE;
    }
};

inline wstring savePNG(Frame& crop){
    auto path=folder(FOLDERID_Pictures);
    if(path.empty())return {};
    SYSTEMTIME s;GetLocalTime(&s);wchar_t name[100];
    swprintf(name,100,L"\\HoldShot %04d-%02d-%02d %02d.%02d.%02d-%03d.png",
        s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond,s.wMilliseconds);
    path+=name;
    if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)return {};
    // The clipboard DIB is bottom-up. Start GDI+ at its top scanline.
    auto top=static_cast<BYTE*>(crop.bits)+size_t(crop.h-1)*crop.w*4;
    Gdiplus::Bitmap image(crop.w,crop.h,-crop.w*4,PixelFormat32bppRGB,top);
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    return image.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok?path:L"";
}
