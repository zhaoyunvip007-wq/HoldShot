#pragma once

// Only the UI thread touches these two surfaces. The original capture stays
// immutable for the magnifier, clipboard and PNG worker. Never mix
// SetLayeredWindowAttributes with UpdateLayeredWindow on the guide.
struct GuideSurface {
    std::unique_ptr<Frame> back,shade;
    void reset(){back.reset();shade.reset();}
    bool prepare(){
        int w=screen.right-screen.left,h=screen.bottom-screen.top;
        if(w<=0||h<=0)return false;
        if(back&&(back->w!=w||back->h!=h))reset();
        auto allocate=[&](std::unique_ptr<Frame>& frame){
            frame.reset(new(std::nothrow) Frame(screen,w,h,true));
            return frame&&frame->bits&&frame->old;
        };
        if(!back&&!allocate(back))return false;
        if(!frozen){shade.reset();return true;}
        if(shade)return true;
        if(!allocate(shade)||!BitBlt(shade->dc,0,0,w,h,frozen->dc,0,0,SRCCOPY))return false;
        // Dim only once per gesture, never between two visible paint operations.
        Gdiplus::Graphics g(shade->dc);
        Gdiplus::SolidBrush mask(Gdiplus::Color(148,0,0,0));
        return g.FillRectangle(&mask,0,0,w,h)==Gdiplus::Ok;
    }
    bool compose(){
        if(!prepare())return false;
        HDC dc=back->dc;
        RECT r{0,0,back->w,back->h};
        bool vid=gesture.mode==Gesture::video;
        COLORREF c=vid?RGB(255,54,68):RGB(0,216,160);
        int x=pos.x-screen.left,y=pos.y-screen.top;
        RECT box=area;
        if(vid&&lockWindow&&target.handle)IntersectRect(&box,&area,&target.bounds);
        OffsetRect(&box,-screen.left,-screen.top);
        bool valid=gesture.locked&&box.right-box.left>=6&&box.bottom-box.top>=6;
        if(frozen){
            if(!BitBlt(dc,0,0,r.right,r.bottom,shade->dc,0,0,SRCCOPY))return false;
            if(valid){
                if(!BitBlt(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
                           frozen->dc,box.left,box.top,SRCCOPY))return false;
                Gdiplus::Graphics g(dc);
                Gdiplus::Pen thirds(Gdiplus::Color(75,255,255,255),1),bracket(Gdiplus::Color(255,255,255),3);
                for(int k:{1,2}){
                    int xx=box.left+k*(box.right-box.left)/3,yy=box.top+k*(box.bottom-box.top)/3;
                    g.DrawLine(&thirds,xx,int(box.top),xx,int(box.bottom));g.DrawLine(&thirds,int(box.left),yy,int(box.right),yy);
                }
                for(int i:{-1,1})for(int j:{-1,1}){
                    int a=i==1?box.left:box.right,b=j==1?box.top:box.bottom;
                    g.DrawLine(&bracket,a,b,a+i*u(14),b);g.DrawLine(&bracket,a,b,a,b+j*u(14));
                }
            }
        }else fill(dc,r,key);
        for(int i=0;i<2;i++){
            HPEN p=CreatePen(PS_SOLID,i?u(2):u(4),i?c:RGB(31,40,47));
            auto old=SelectObject(dc,p);auto br=SelectObject(dc,GetStockObject(NULL_BRUSH));
            if(valid)Rectangle(dc,box.left,box.top,box.right,box.bottom);
            MoveToEx(dc,x-u(14),y,nullptr);LineTo(dc,x+u(14),y);
            MoveToEx(dc,x,y-u(14),nullptr);LineTo(dc,x,y+u(14));
            SelectObject(dc,old);SelectObject(dc,br);DeleteObject(p);
        }
        if(frozen&&frozen->w>=11&&frozen->h>=11){
            int a=x+162>r.right?x-154:x+22,b=y>195?y-182:y+58;
            int sx=clamp(x-5,0,frozen->w-11),sy=clamp(y-5,0,frozen->h-11);
            fill(dc,{a-3,b-3,a+135,b+159},RGB(17,21,27));SetStretchBltMode(dc,COLORONCOLOR);
            StretchBlt(dc,a,b,132,132,frozen->dc,sx,sy,11,11,SRCCOPY);
            int xx=a+12*(x-sx),yy=b+12*(y-sy);RECT marker{xx,yy,xx+12,yy+12};
            FrameRect(dc,&marker,(HBRUSH)GetStockObject(WHITE_BRUSH));
            auto col=GetPixel(frozen->dc,x,y);wchar_t label[32];
            swprintf(label,32,L"12×  #%02X%02X%02X",GetRValue(col),GetGValue(col),GetBValue(col));
            text(dc,label,{a,b+132,a+132,b+158},RGB(34,227,181),normal,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        int a=x+u(20),b=y+u(18),hwid=valid?u(198):vid||gesture.locked?u(70):u(184);
        if(a+hwid>r.right)a=max(2,x-hwid-u(20));if(b+u(40)>r.bottom)b=y-u(56);
        RECT hint{a,b,a+hwid,b+u(34)};
        auto hb=CreateSolidBrush(vid?red:green);auto ob=SelectObject(dc,hb);
        auto op=SelectObject(dc,GetStockObject(NULL_PEN));RoundRect(dc,hint.left,hint.top,hint.right,hint.bottom,u(22),u(22));
        SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(hb);
        wstring s=valid?to_wstring(box.right-box.left)+L" × "+to_wstring(box.bottom-box.top)+(vid?tr(L"   录屏",L"   Record"):tr(L"   截图",L"   Screenshot")):
            (vid?tr(L"录屏",L"Record"):gesture.locked?tr(L"截图",L"Screenshot"):tr(L"截图  ·  继续按住录屏",L"Screenshot  ·  Hold for video"));
        text(dc,s,hint,RGB(255,255,255),normal,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        return true;
    }
    bool present(){
        if(!guide||!compose())return false;
        POINT origin{screen.left,screen.top},source{};
        SIZE extent{back->w,back->h};
        // The first complete frame is installed while hidden. On every drag
        // tick only this call changes what the desktop compositor can see.
        if(!UpdateLayeredWindow(guide,nullptr,&origin,&extent,back->dc,&source,
                                key,nullptr,frozen?ULW_OPAQUE:ULW_COLORKEY))return false;
        if(!IsWindowVisible(guide)){
            return SetWindowPos(guide,HWND_TOPMOST,0,0,0,0,
                SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
        }
        return true;
    }
};
GuideSurface guideSurface;
