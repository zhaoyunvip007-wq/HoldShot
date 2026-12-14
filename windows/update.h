#pragma once
#include <winhttp.h>
#include <cstdio>
std::thread updateWorker;
std::atomic_bool checking=false;
unsigned parseTag(const std::string& json){
 auto pos=json.find("\"tag_name\"");if(pos==std::string::npos)return 0;
 pos=json.find(':',pos+10);if(pos==std::string::npos)return 0;
 pos=json.find("\"v",pos+1);if(pos==std::string::npos)return 0;
 unsigned a=0,b=0,c=0;
 if(sscanf(json.c_str()+pos+2,"%u.%u.%u",&a,&b,&c)!=3||a>999||b>99||c>99)return 0;
 return a*10000+b*100+c;
}
unsigned latestVersion(){
 using Net=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
 Net session(WinHttpOpen(L"HoldShot Update",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
 if(!session)return 0;
 WinHttpSetTimeouts(session.get(),3000,3000,4000,4000);
 Net server(WinHttpConnect(session.get(),L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
 if(!server)return 0;
 Net req(WinHttpOpenRequest(server.get(),L"GET",L"/repos/zhaoyunvip007-wq/HoldShot/releases/latest",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandle);
 if(!req||!WinHttpSendRequest(req.get(),nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(req.get(),nullptr))return 0;
 std::string json;char b[4096];DWORD got;
 while(json.size()<1048576&&WinHttpReadData(req.get(),b,sizeof b,&got)&&got)json.append(b,got);
 return parseTag(json);
}
void checkUpdate(){
 if(checking.exchange(true))return;
 if(updateWorker.joinable())updateWorker.join();
 try{updateWorker=std::thread([]{
   unsigned v=0;try{v=latestVersion();}catch(...){}
   PostMessageW(win,WM_APP+91,v,0);checking=false;
 });}catch(...){checking=false;}
}
void showUpdate(unsigned v){
 auto str=[](unsigned n){return to_wstring(n/10000)+L"."+to_wstring(n/100%100)+L"."+to_wstring(n%100);};
 wstring s=L"HoldShot "+str(buildNumber)+L"\n";
 if(!v)s+=L"无法连接 GitHub。";
 else s+=(v>buildNumber?L"有新版可用 · ":L"当前正式版 · ")+str(v);
 s+=L"\n打开 GitHub 发布页？";
 if(MessageBoxW(win,s.c_str(),title,MB_YESNO|MB_ICONINFORMATION)==IDYES)
  ShellExecuteW(win,L"open",L"https://github.com/zhaoyunvip007-wq/HoldShot/releases",nullptr,nullptr,SW_SHOWNORMAL);
}
