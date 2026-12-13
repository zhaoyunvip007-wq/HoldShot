#pragma once
#include <fstream>
#include <cstdint>
#include <cstring>

// MF requires all tracks before BeginWriting. If neither input was ever
// started, mark the silent track as free space without moving video offsets.
// Only used on our own newly finalized, non-fragmented MP4.
inline bool videoOnly(std::iostream& file){
    using Offset=std::streamoff;
    struct Box {Offset type,body,end;};
    auto read=[&](Offset off,char* out,int count){
        file.seekg(off);return bool(file.read(out,count));
    };
    auto find=[&](Box parent,const char* type,Box& result){
        for(auto pos=parent.body;parent.end-pos>=8;){
            char b[16];
            if(!read(pos,b,8))return false;
            auto number=[&](int a,int n){
                uint64_t size=0;
                for(int i=a;i<a+n;i++)size=(size<<8)|uint8_t(b[i]);
                return size;
            };
            auto size=number(0,4);
            int hdr=8;
            if(size==1){
                if(parent.end-pos<16||!read(pos+8,b+8,8))return false;
                size=number(8,8);hdr=16;
            }else if(!size)size=parent.end-pos;
            if(size<uint64_t(hdr)||size>uint64_t(parent.end-pos))return false;
            if(!memcmp(b+4,type,4)){
                result={pos+4,pos+hdr,pos+Offset(size)};return true;
            }
            pos+=Offset(size);
        }
        return false;
    };
    file.seekg(0,std::ios::end);
    Box root{0,0,file.tellg()},moov,track,mdia,handler,fragment;
    if(find(root,"moof",fragment)||!find(root,"moov",moov))return false;
    Offset audio=-1;bool video=false;
    while(find(moov,"trak",track)){
        moov.body=track.end;
        char kind[4];
        if(!find(track,"mdia",mdia)||!find(mdia,"hdlr",handler)||
           handler.end-handler.body<12||!read(handler.body+8,kind,4))return false;
        if(!memcmp(kind,"soun",4))audio=track.type;
        if(!memcmp(kind,"vide",4))video=true;
    }
    if(!video||audio<0)return false;
    file.seekp(audio);
    return bool(file.write("free",4).flush());
}
