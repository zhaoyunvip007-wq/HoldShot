#include "lang.h"
#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
#include <atomic>
#include <string>
#include <thread>
#include <cstring>
#include "engine.h"
using Microsoft::WRL::ComPtr;
using std::wstring;
constexpr UINT BeginMsg=WM_APP+4,DoneMsg=WM_APP+5;
inline void ok(HRESULT hr){if(FAILED(hr))throw hr;}
inline int64_t stamp(){
    LARGE_INTEGER f,c;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&c);
    return int64_t(double(c.QuadPart)*10000000./double(f.QuadPart));
}
wstring folder(){
    PWSTR str=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_Videos,KF_FLAG_CREATE,nullptr,&str)))return L"";
    wstring path=wstring(str)+L"\\HoldShot"; CoTaskMemFree(str);
    if(!CreateDirectoryW(path.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return L"";
    return path;
}
struct Frame {
    int w,h; RECT r;
    HDC screen=GetDC(nullptr),dc=CreateCompatibleDC(screen);
    HBITMAP bmp=nullptr; HGDIOBJ old=nullptr;void* bits=nullptr;BITMAPINFO bi{};
    Frame(RECT area,int W,int H,bool top):w(W),h(H),r(area){
        auto& b=bi.bmiHeader;b.biSize=sizeof(b);b.biWidth=w;b.biHeight=top?-h:h;
        b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
        bmp=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(bmp)old=SelectObject(dc,bmp);
        SetStretchBltMode(dc,COLORONCOLOR);
    }
    bool grab(){
        if(!bmp||!screen||!dc||!old||!bits)return false;
        int sw=r.right-r.left,sh=r.bottom-r.top;
        BOOL result=(sw==w&&sh==h)?BitBlt(dc,0,0,w,h,screen,r.left,r.top,SRCCOPY|CAPTUREBLT)
            :StretchBlt(dc,0,0,w,h,screen,r.left,r.top,sw,sh,SRCCOPY|CAPTUREBLT);
        GdiFlush();return result!=FALSE;
    }
    ~Frame(){if(old)SelectObject(dc,old);if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);if(screen)ReleaseDC(nullptr,screen);}
};
bool snapshot(HWND owner,RECT rect){
    Frame f(rect,rect.right-rect.left,rect.bottom-rect.top,false);
    if(!f.grab())return false;
    const size_t bytes=size_t(f.w)*f.h*4;
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,sizeof(BITMAPINFOHEADER)+bytes);
    if(!block)return false;
    auto hdr=(BITMAPINFOHEADER*)GlobalLock(block);
    if(!hdr){GlobalFree(block);return false;}
    *hdr=f.bi.bmiHeader;
    auto p=(uint8_t*)(hdr+1);memcpy(p,f.bits,bytes);
    for(size_t i=3;i<bytes;i+=4)p[i]=255;
    GlobalUnlock(block);
    bool done=false;
    for(int i=0;i<10;i++){
        if(OpenClipboard(owner)){
            done=EmptyClipboard()&&SetClipboardData(CF_DIB,block)!=nullptr;
            CloseClipboard();break;
        }
        Sleep(10);
    }
    if(!done)GlobalFree(block);
    return done;
}
struct Audio {
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    WAVEFORMATEX *fmt=nullptr;
    bool fp=false;
    int64_t next=-1;
    ~Audio(){if(client)client->Stop();CoTaskMemFree(fmt);}
    void init(bool loop){
        ComPtr<IMMDeviceEnumerator> devices;ComPtr<IMMDevice> device;
        ok(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)));
        ok(devices->GetDefaultAudioEndpoint(loop?eRender:eCapture,eConsole,&device));
        ok(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)client.GetAddressOf()));
        ok(client->GetMixFormat(&fmt));
        bool pcm=fmt->wFormatTag==WAVE_FORMAT_PCM;
        fp=fmt->wFormatTag==WAVE_FORMAT_IEEE_FLOAT;
        if(fmt->wFormatTag==WAVE_FORMAT_EXTENSIBLE){
            auto& sf=((WAVEFORMATEXTENSIBLE*)fmt)->SubFormat;
            pcm=sf==KSDATAFORMAT_SUBTYPE_PCM;fp=sf==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        }
        int b=fmt->wBitsPerSample;
        if(!(fp&&b==32)&&!(pcm&&(b==16||b==24||b==32)))throw E_INVALIDARG;
        ok(client->Initialize(AUDCLNT_SHAREMODE_SHARED,loop?AUDCLNT_STREAMFLAGS_LOOPBACK:0,5000000,0,fmt,nullptr));
        ok(client->GetService(IID_PPV_ARGS(&capture)));
    }
    float value(const BYTE* p){
        if(fp){float f;memcpy(&f,p,4);return std::isfinite(f)?f:0.f;}
        int n=fmt->wBitsPerSample/8;int32_t v=0;memcpy((BYTE*)&v+4-n,p,n);
        return v/2147483648.f;
    }
    void read(Mix& mix,int64_t base){
        for(int packets=0;packets<100;packets++){
            UINT32 count;ok(capture->GetNextPacketSize(&count));if(!count)break;
            BYTE* ptr;DWORD flags;UINT64 tick;
            ok(capture->GetBuffer(&ptr,&count,&flags,nullptr,&tick));
            if(!count)break;
            const double step=fmt->nSamplesPerSec/48000.;
            auto length=int(std::lround(count/step));
            int64_t at=std::llround((int64_t(tick)-base)*.0048);
            if(flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)at=next>=0?next:(stamp()-base)*48/10000-length;
            if(next>=0&&std::abs(at-next)<48)at=next;
            if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)&&ptr){
                for(int i=0;i<length;i++){
                    auto p=ptr+min(count-1,(UINT32)(i*step))*fmt->nBlockAlign;
                    mix.add(at+i,value(p),value(p+(fmt->nChannels==1?0:fmt->wBitsPerSample/8)));
                }
            }
            next=at+length;
            ok(capture->ReleaseBuffer(count));
        }
    }
};
struct Encoder {
    ComPtr<IMFSinkWriter> sink;DWORD vid=0,aud=0;
    void open(const wstring& name,int w,int h,bool sound){
        ok(MFCreateSinkWriterFromURL(name.c_str(),nullptr,nullptr,&sink));
        for(bool dest:{true,false}){
            ComPtr<IMFMediaType> t;ok(MFCreateMediaType(&t));
            ok(t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
            ok(t->SetGUID(MF_MT_SUBTYPE,dest?MFVideoFormat_H264:MFVideoFormat_NV12));
            ok(MFSetAttributeSize(t.Get(),MF_MT_FRAME_SIZE,w,h));
            ok(MFSetAttributeRatio(t.Get(),MF_MT_FRAME_RATE,25,1));
            ok(MFSetAttributeRatio(t.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));
            ok(t->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
            if(dest){
                ok(t->SetUINT32(MF_MT_AVG_BITRATE,std::clamp(w*h*4,850000,9500000)));
                ok(sink->AddStream(t.Get(),&vid));
            }else{
                ok(t->SetUINT32(MF_MT_DEFAULT_STRIDE,w));ok(sink->SetInputMediaType(vid,t.Get(),nullptr));
            }
        }
        if(sound)for(bool dest:{true,false}){
            ComPtr<IMFMediaType> t;ok(MFCreateMediaType(&t));
            ok(t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));
            ok(t->SetGUID(MF_MT_SUBTYPE,dest?MFAudioFormat_AAC:MFAudioFormat_PCM));
            ok(t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));
            ok(t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000));
            ok(t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2));
            ok(t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,dest?20000:192000));
            if(dest){ok(t->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE,0));ok(sink->AddStream(t.Get(),&aud));}
            else{ok(t->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4));ok(sink->SetInputMediaType(aud,t.Get(),nullptr));}
        }
        ok(sink->BeginWriting());
    }
    template<class Fn>void write(DWORD channel,int64_t at,int64_t length,DWORD bytes,Fn fill){
        ComPtr<IMFMediaBuffer> buffer;ComPtr<IMFSample> sample;BYTE* data=nullptr;
        ok(MFCreateMemoryBuffer(bytes,&buffer));ok(buffer->Lock(&data,nullptr,nullptr));
        fill(data);ok(buffer->Unlock());ok(buffer->SetCurrentLength(bytes));
        ok(MFCreateSample(&sample));ok(sample->AddBuffer(buffer.Get()));
        ok(sample->SetSampleTime(at));ok(sample->SetSampleDuration(length));ok(sink->WriteSample(channel,sample.Get()));
    }
};
struct Movie {
    std::atomic<bool> stop{false};
    std::thread worker;
    wstring file,error;
    void run(HWND win,RECT rect,bool sound) {
        bool co=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)), mf=false,started=false;
        const wchar_t* step=tr(L"初始化录屏",L"Recorder setup");
        try{
            ok(MFStartup(MF_VERSION));mf=true;
            auto path=folder();if(path.empty())throw E_ACCESSDENIED;
            SYSTEMTIME s;GetLocalTime(&s);wchar_t name[100];
            swprintf(name,100,L"\\HoldShot %04d-%02d-%02d %02d.%02d.%02d-%03d.mp4",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond,s.wMilliseconds);
            file=path+name;
            if(GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES)throw E_ACCESSDENIED;
            const int sw=rect.right-rect.left,sh=rect.bottom-rect.top;
            double scale=min({1.,1920./max(sw,sh),1080./min(sw,sh)});
            int w=even(sw,scale),h=even(sh,scale);
            Frame frame(rect,w,h,true);Audio sys,mic;Mix mix;
            if(sound){step=tr(L"打开系统声音",L"System audio");sys.init(true);step=tr(L"打开默认麦克风，请检查麦克风权限",L"Microphone access");mic.init(false);}
            step=tr(L"创建 MP4 文件",L"MP4 creation");Encoder enc;enc.open(file,w,h,sound);
            if(sound){step=tr(L"开启声音",L"Audio setup");ok(sys.client->Start());ok(mic.client->Start());}
            started=true;PostMessageW(win,BeginMsg,0,0);
            int64_t base=stamp(),last=-1;
            auto drain=[&](int64_t until){
                if(!sound)return;
                sys.read(mix,base);mic.read(mix,base);
                int64_t target=until*48/10000;
                while(mix.out<target){
                    int n=int(min<int64_t>(1920,target-mix.out));
                    int64_t t=mix.out*10000000/48000;
                    enc.write(enc.aud,t,(mix.out+n)*10000000/48000-t,4*n,[&](BYTE* p){mix.get((int16_t*)p,n);});
                }
            };
            step=tr(L"录制选定区域",L"Video capture");
            try{
                do{
                    auto now=stamp()-base;
                    if(now<last+400000&&last>=0){Sleep(2);continue;}
                    if(!frame.grab())throw E_FAIL;
                    if(last<0)now=0;
                    enc.write(enc.vid,now,400000,w*h*3/2,[&](BYTE* p){nv12((const uint8_t*)frame.bits,p,w,h);});
                    last=now;drain(now-800000);
                }while(!stop.load());
                drain(last+400000);
            }catch(...){enc.sink->Finalize();throw;}
            step=tr(L"保存录屏",L"Saving");ok(enc.sink->Finalize());
        }catch(HRESULT hr){
            wchar_t msg[180];swprintf(msg,180,tr(L"%ls失败（0x%08X）。%ls",L"%ls failed (0x%08X). %ls"),step,(unsigned)hr,
                started?tr(L"请检查文件和剩余磁盘空间。",L"Check the file and free disk space."):(sound?tr(L"请检查声音设备，或切换到纯视频重试。",L"Check audio devices or switch off audio."):tr(L"请检查 Windows 媒体组件及保存目录。",L"Check media components and the output folder.")));error=msg;
        }catch(...){error=tr(L"无法完成录制，请检查设备和磁盘空间。",L"Recording failed. Check devices and free space.");}
        if(mf)MFShutdown();if(co)CoUninitialize();
        PostMessageW(win,DoneMsg,0,0);
    }
};
