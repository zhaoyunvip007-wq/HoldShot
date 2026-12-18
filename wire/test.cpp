#include "wire.cpp"
#include <thread>
#include <cassert>
#include <algorithm>
using namespace std;
atomic_int up{},ack{},received{},bench{},confirmed{},rejected{};
atomic_bool refuse{};
B keys[2],codes[2],image;
int event(uint64_t i,int kind,const uint8_t* p,int n){
 B b;if(n)b.assign(p,p+n);
 switch(kind){
 case 100:codes[i]=b;break;
 case 101:keys[i]=b;break;
 case 102:++up;break;
 case 104:if(n){assert(n==4&&get(p)==12345);++confirmed;}++ack;break;
 case 105:assert(n==4&&get(p)==67890);++rejected;break;
 case 106:assert(n==8&&get(p)<=get(p+4));++bench;break;
 case 16:assert(b==B({'o','k'}));++received;break;
 case 17:assert(b==image);if(refuse)return 0;++received;break;
 case 33:{auto path=string(b.begin(),b.end());ifstream f(path,ios::binary);B saved((istreambuf_iterator<char>(f)),{});assert(saved==image);f.close();fs::remove(path);++received;break;}
 }
 return 1;
}
void until(atomic_int& v,int target){
 auto end=Clock::now()+5s;while(v<target){if(Clock::now()>=end){fprintf(stderr,"timeout got %d need %d, received %d\n",v.load(),target,received.load());abort();}this_thread::yield();}
}
int main(){
 assert(crc(B{'1','2','3','4','5','6','7','8','9'})==0xe3069283);
 put(image,320);put(image,200);put(image,96);put(image,0);image.resize(16+320*200*4);
 for(size_t j=16;j<image.size();j++)image[j]=uint8_t(rand());
 for(int trial=0;trial<3;trial++){
  HS a(0,event),b(1,event);up=ack=received=0;
  if(trial==2)keys[1][0]^=1;
  thread server([&]{hs_run(&a,nullptr,trial?keys[0].data():nullptr,".");});
  this_thread::sleep_for(80ms);
  thread client([&]{hs_run(&b,"127.0.0.1",trial?keys[1].data():nullptr,".");});
  if(trial==2){server.join();client.join();assert(up==0);break;}
  until(up,2);assert(keys[0]==keys[1]&&codes[0]==codes[1]&&keys[0].size()==32);
  bench=0;assert(hs_send(&a,1,nullptr,0));until(bench,1);
  for(int mode:{16,17}){
   vector<double> times;
   for(int j=0;j<100;j++){
    auto begin=Clock::now();int goal=ack+1;
    assert(hs_send(j%2?&a:&b,mode,mode==16?(uint8_t*)"ok":image.data(),mode==16?2:image.size()));
    until(ack,goal);times.push_back(chrono::duration<double,milli>(Clock::now()-begin).count());
   }
   sort(times.begin(),times.end());printf("%d p50 %.3f ms p95 %.3f ms\n",mode,times[49],times[94]);
  }
  string path="fixture.bin";ofstream(path,ios::binary).write((char*)image.data(),image.size());
  assert(hs_send(&a,32,(uint8_t*)path.data(),path.size()));until(ack,201);assert(received==201);fs::remove(path);
  for(int k=0;k<4;k++){
   assert(hs_send(&a,17,image.data(),image.size()));assert(hs_send(&b,17,image.data(),image.size()));
  }
  until(ack,209);assert(received==209);
  confirmed=rejected=0;
  assert(hs_send(&a,16,(uint8_t*)"ok",2));
  assert(hs_send_shot(&a,image.data(),image.size(),12345));
  until(confirmed,1);until(ack,211);assert(received==211);
  refuse=true;assert(hs_send_shot(&a,image.data(),image.size(),67890));
  until(rejected,1);refuse=false;assert(received==211);
  hs_stop(&a);hs_stop(&b);server.join();client.join();
 }
 puts("Paired, reconnected, rejected wrong key, text + lossless pixels + chunked file passed");
}
