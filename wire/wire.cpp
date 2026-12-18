#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Sock=SOCKET;
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <unistd.h>
using Sock=int;
#define closesocket close
#endif
#include "wire.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/ssl.h"
#include "mbedtls/sha256.h"
#include "mbedtls/platform_util.h"
#include "psa/crypto.h"
#include "lz4.h"
#include <algorithm>
#include <atomic>
#if defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#elif defined(__x86_64__)
#include <nmmintrin.h>
__attribute__((target("sse4.2"))) static uint32_t crcX86(const uint8_t* p,size_t n){
 uint32_t v=~0u;
 while(n>=8){uint64_t word;memcpy(&word,p,8);v=_mm_crc32_u64(v,word);p+=8;n-=8;}
 while(n--)v=_mm_crc32_u8(v,*p++);
 return ~v;
}
#endif
#include <mutex>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <vector>
#include <cstdio>
namespace fs=std::filesystem;
using B=std::vector<uint8_t>;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
static void check(bool b){if(!b)throw 1;}
static void ok(int n){if(n)throw n;}
static uint32_t get(const uint8_t*p){uint32_t v;memcpy(&v,p,4);return ntohl(v);}
static void put(B& b,uint32_t v){v=htonl(v);auto p=(uint8_t*)&v;b.insert(b.end(),p,p+4);}
static uint32_t crc(const B& b){
#if defined(__ARM_FEATURE_CRC32)
 auto p=b.data();size_t n=b.size();uint32_t acc=~0u;
 while(n>=8){uint64_t word;memcpy(&word,p,8);acc=__crc32cd(acc,word);p+=8;n-=8;}
 while(n--)acc=__crc32cb(acc,*p++);
 return ~acc;
#elif defined(__x86_64__)
 if(__builtin_cpu_supports("sse4.2"))return crcX86(b.data(),b.size());
#endif
 static uint32_t table[256];static std::once_flag once;
 std::call_once(once,[]{for(unsigned i=0;i<256;i++){unsigned v=i;
  for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0x82f63b78u:0);table[i]=v;}});
 uint32_t v=~0u;for(auto c:b)v=table[(v^c)&255]^(v>>8);return ~v;
}
struct Packet{int type;uint32_t id;B data;uint32_t tag=0;};
static B frame(Packet p){
 B b={'H','S',4,uint8_t(p.type)};put(b,p.id);put(b,p.data.size());put(b,crc(p.data));
 b.insert(b.end(),p.data.begin(),p.data.end());return b;
}
static int rawSize(const B& b){
 check(b.size()>=16);auto w=get(b.data()),h=get(b.data()+4);
 check(w&&h&&w<=8192&&h<=8192&&w*h<=32000000);return 16+w*h*4;
}
static B compressPixels(const B& b){
 check(b.size()==size_t(rawSize(b)));int n=int(b.size())-16;
 B z(16+LZ4_compressBound(n));memcpy(z.data(),b.data(),16);
 int k=LZ4_compress_default((char*)b.data()+16,(char*)z.data()+16,n,int(z.size())-16);
 check(k>0);z.resize(16+k);return z;
}
static B pixels(const B& z){
 B b(rawSize(z));memcpy(b.data(),z.data(),16);
 int k=LZ4_decompress_safe((char*)z.data()+16,(char*)b.data()+16,int(z.size())-16,int(b.size())-16);
 check(k==int(b.size())-16);return b;
}
struct HS {
 uint64_t token; HSNotify notify;
 std::atomic_bool stopped{false},ready{false};
 Sock wake=-1; sockaddr_in local{};
 std::mutex lock;std::deque<Packet> jobs;
 mbedtls_net_context net{},listener{};
 mbedtls_ssl_context ssl{};mbedtls_ssl_config cfg{};
 HS(uint64_t t,HSNotify f):token(t),notify(f){
  mbedtls_net_init(&net);mbedtls_net_init(&listener);
  mbedtls_ssl_init(&ssl);mbedtls_ssl_config_init(&cfg);
  static const int init=[]{
#ifdef _WIN32
   WSADATA d;if(WSAStartup(MAKEWORD(2,2),&d))return -1;
#endif
   return int(psa_crypto_init());
  }();ok(init);
  local.sin_family=AF_INET;local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  wake=socket(AF_INET,SOCK_DGRAM,0);
  socklen_t n=sizeof(local);
  if(bind(wake,(sockaddr*)&local,n)||getsockname(wake,(sockaddr*)&local,&n)){closesocket(wake);throw 1;}
 }
 ~HS(){mbedtls_ssl_free(&ssl);mbedtls_ssl_config_free(&cfg);mbedtls_net_free(&net);mbedtls_net_free(&listener);closesocket(wake);}
 void signal(){sendto(wake,"!",1,0,(sockaddr*)&local,sizeof(local));}
 int emit(int kind,const B& data={}){return !stopped&&notify(token,kind,data.data(),int(data.size()));}
 void waitSocket(int fd,bool write,int seconds,bool& readable,bool& writable){
  check(!stopped);
#ifndef _WIN32
  check(fd>=0&&fd<FD_SETSIZE&&wake<FD_SETSIZE);
#endif
  fd_set r,w;FD_ZERO(&r);FD_ZERO(&w);FD_SET(wake,&r);FD_SET(Sock(fd),&r);if(write)FD_SET(Sock(fd),&w);
  timeval tv{seconds,0};int n=select(int(std::max(Sock(fd),wake))+1,&r,&w,nullptr,seconds<0?nullptr:&tv);
  check(n>0&&!stopped);if(FD_ISSET(wake,&r)){char c;recv(wake,&c,1,0);}
  readable=FD_ISSET(fd,&r);writable=FD_ISSET(fd,&w);
 }
 void handshake(const char* host,const uint8_t* key){
  bool server=!host;
  if(server){
#ifdef HS_TEST
   ok(mbedtls_net_bind(&listener,"127.0.0.1","49384",MBEDTLS_NET_PROTO_TCP));
#else
   ok(mbedtls_net_bind(&listener,"0.0.0.0","49384",MBEDTLS_NET_PROTO_TCP));
#endif
   bool r=false,w;while(!r)waitSocket(listener.fd,false,-1,r,w);
   ok(mbedtls_net_accept(&listener,&net,nullptr,0,nullptr));mbedtls_net_free(&listener);
  }else ok(mbedtls_net_connect(&net,host,"49384",MBEDTLS_NET_PROTO_TCP));
  int yes=1;setsockopt(net.fd,IPPROTO_TCP,TCP_NODELAY,(char*)&yes,sizeof(yes));
  setsockopt(net.fd,SOL_SOCKET,SO_KEEPALIVE,(char*)&yes,sizeof(yes));
#ifndef _WIN32
  setsockopt(net.fd,SOL_SOCKET,SO_NOSIGPIPE,&yes,sizeof(yes));
#endif
  ok(mbedtls_ssl_config_defaults(&cfg,server?MBEDTLS_SSL_IS_SERVER:MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT));
  mbedtls_ssl_conf_rng(&cfg,[](void*,unsigned char*p,size_t n){return int(psa_generate_random(p,n));},nullptr);
  mbedtls_ssl_conf_min_tls_version(&cfg,MBEDTLS_SSL_VERSION_TLS1_3);
  mbedtls_ssl_conf_tls13_key_exchange_modes(&cfg,MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_PSK_EPHEMERAL);
  // Unpaired sessions have no privileges. Authenticate the ephemeral TLS
  // transcript on BOTH displays before permitting any clipboard operation.
  static const uint8_t bootstrap[32]="HoldShot Wire pairing v4";
  auto id=key?"trusted":"pair";
  ok(mbedtls_ssl_conf_psk(&cfg,key?key:bootstrap,32,(const uint8_t*)id,strlen(id)));
  mbedtls_ssl_conf_tls13_enable_signal_new_session_tickets(&cfg,0);
  if(server)mbedtls_ssl_conf_new_session_tickets(&cfg,0);
  ok(mbedtls_ssl_setup(&ssl,&cfg));mbedtls_ssl_set_bio(&ssl,&net,mbedtls_net_send,mbedtls_net_recv,mbedtls_net_recv_timeout);
  mbedtls_ssl_conf_read_timeout(&cfg,10000);
  ok(mbedtls_ssl_handshake(&ssl));check(!stopped);
  if(!key){
   mbedtls_ssl_conf_read_timeout(&cfg,90000);
   B secret(32),code(32);
   auto derive=[&](B& v,const char* label){ok(mbedtls_ssl_export_keying_material(&ssl,v.data(),v.size(),label,strlen(label),nullptr,0,0));};
   derive(secret,"EXPORTER-HoldShot-PSK");derive(code,"EXPORTER-HoldShot-SAS");
   char digits[7];snprintf(digits,7,"%06u",get(code.data())%1000000);
   check(emit(100,B(digits,digits+6)));
   uint8_t yes=1,peer=0;check(mbedtls_ssl_write(&ssl,&yes,1)==1&&mbedtls_ssl_read(&ssl,&peer,1)==1&&peer==1);
   int saved=emit(101,secret);mbedtls_platform_zeroize(secret.data(),32);check(saved);
   check(mbedtls_ssl_write(&ssl,&yes,1)==1&&mbedtls_ssl_read(&ssl,&peer,1)==1&&peer==1);
  }
  mbedtls_ssl_set_bio(&ssl,&net,mbedtls_net_send,mbedtls_net_recv,nullptr);ok(mbedtls_net_set_nonblock(&net));
 }
 void loop(fs::path inbox);
};
void HS::loop(fs::path inbox){
 std::deque<Packet> replies;
 B out,in(16);size_t sent=0,got=0;
 uint32_t serial=1,film=0,receiving=0;
 struct Pending {Clock::time_point sentAt;uint32_t tag;};
 std::map<uint32_t,Pending> pending;
 std::ifstream src;
 uint64_t left=0,expected=0;
 struct Partial{fs::path path;~Partial(){std::error_code e;if(!path.empty())fs::remove(path,e);}} partial;
 std::ofstream dst;
 std::map<uint32_t,Clock::time_point> pings;
 std::vector<uint32_t> samples;
 bool measuring=false;
 replies.push_back({1,0,{}});
 ready=true;emit(102);
 while(!stopped){
  if(!pending.empty())check(Clock::now()-pending.begin()->second.sentAt<30s);
  check(pending.size()<128 && replies.size()<128);
  if(sent==out.size()){
   Packet p{};bool localRequest=false;
   if(!replies.empty()){p=std::move(replies.front());replies.pop_front();}
   else{
    std::lock_guard<std::mutex> guard(lock);
    if(!jobs.empty()){p=std::move(jobs.front());jobs.pop_front();p.id=serial++;localRequest=true;}
   }
   if(p.type==1&&localRequest){
    if(measuring)continue;
    measuring=true;samples.clear();
   }
   if(p.type==32){
    if(left){emit(105);continue;}
    auto path=fs::u8path(std::string(p.data.begin(),p.data.end()));
    src.open(path,std::ios::binary|std::ios::ate);
    check(src.good());left=src.tellg();check(left&&left<=32ull<<30);src.seekg(0);
    film=p.id;p.data.clear();put(p.data,left>>32);put(p.data,uint32_t(left));
   }else if(!p.type&&left){
    size_t n=std::min<uint64_t>(32768,left);p={33,film,B(n)};
    check(bool(src.read((char*)p.data.data(),n)));left-=n;
    if(!left)src.close();
   }else if(p.type==17)p.data=compressPixels(p.data);
   if(p.type){
    if((p.type>=16&&p.type<32)||(p.type==33&&!left))pending[p.id]={Clock::now(),p.tag};
    if(p.type==1)pings[p.id]=Clock::now();
    out=frame(std::move(p));sent=0;
   }
  }
  bool r=mbedtls_ssl_check_pending(&ssl),w=sent<out.size();
  if(!r)waitSocket(net.fd,w,(got||w||!pending.empty()||expected||!pings.empty())?30:-1,r,w);
  if(w&&sent<out.size()){
   int n=mbedtls_ssl_write(&ssl,out.data()+sent,out.size()-sent);
   if(n>0)sent+=n;else check(n==MBEDTLS_ERR_SSL_WANT_WRITE||n==MBEDTLS_ERR_SSL_WANT_READ);
  }
  if(sent==out.size()&&sent>1048576){B().swap(out);sent=0;}
  if(!r)continue;
  int n=mbedtls_ssl_read(&ssl,in.data()+got,in.size()-got);
  if(n==MBEDTLS_ERR_SSL_WANT_READ||n==MBEDTLS_ERR_SSL_WANT_WRITE)continue;
  check(n>0);got+=n;if(got<in.size())continue;
  check(in[0]=='H'&&in[1]=='S'&&in[2]==4);
  int type=in[3];auto id=get(&in[4]),len=get(&in[8]);
  auto limit=type==16?262144u:type==17?129000000u:type==32?8u:type==33?32768u:0u;
  check(len<=limit);
  if(got==16&&len){in.resize(16+len);continue;}
  B data(in.begin()+16,in.end());check(crc(data)==get(&in[12]));got=0;
  if(in.capacity()>1048576)B(16).swap(in);else in.resize(16);
  if(type==1){replies.push_back({3,id,{}});continue;}
  if(type==3){
   auto it=pings.find(id);check(it!=pings.end());
   auto us=uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-it->second).count());
   pings.erase(it);B v;
   if(!id){put(v,us);emit(103,v);}
   else{
    samples.push_back(us);
    if(samples.size()<100)replies.push_back({1,serial++,{}});
    else{
     std::sort(samples.begin(),samples.end());put(v,samples[49]);put(v,samples[94]);
     measuring=false;emit(106,v);
    }
   }
   continue;
  }
  if(type==2||type==4){
   auto entry=pending.find(id);check(entry!=pending.end());
   B local;if(entry->second.tag)put(local,entry->second.tag);
   pending.erase(entry);emit(type==2?104:105,local);continue;
  }
  if(type==32){
   check(len==8&&!expected&&id);
   expected=(uint64_t(get(data.data()))<<32)|get(data.data()+4);check(expected&&expected<=32ull<<30);
   uint8_t random[16];ok(psa_generate_random(random,16));std::string name="Wire-";
   for(auto c:random){char t[3];snprintf(t,3,"%02x",c);name+=t;}
   partial.path=inbox/(name+".part");dst.open(partial.path,std::ios::binary);check(dst.good());receiving=id;continue;
  }
  if(type==33){
   check(len&&len<=expected&&id==receiving);dst.write((char*)data.data(),len);check(dst.good());expected-=len;
   if(expected)continue;
   dst.close();check(dst.good());auto dest=partial.path;dest.replace_extension(".mp4");
   fs::rename(partial.path,dest);partial.path.clear();auto path=dest.u8string();data.assign(path.begin(),path.end());
  }else{
   check(len&&(type==16||type==17));
   if(type==17)data=pixels(data);
  }
  replies.push_back({emit(type,data)?2:4,id,{}});
 }
}
extern "C" HS* hs_new(uint64_t t,HSNotify f){try{return new HS(t,f);}catch(...){return nullptr;}}
extern "C" void hs_stop(HS* h){h->stopped=true;h->signal();}
extern "C" void hs_free(HS* h){delete h;}
extern "C" void hs_run(HS* h,const char* ip,const uint8_t* key,const char* path){
 try{h->handshake(ip,key);h->loop(fs::u8path(path));}
 catch(int e){
#ifdef HS_TEST
 fprintf(stderr,"Wire ended: %d\n",e);
#endif
 }catch(...){}
 h->ready=false;
}
static int enqueue(HS* h,int type,const uint8_t* data,int n,uint32_t tag){
 try{
  if(type!=1&&type!=16&&type!=17&&type!=32)return 0;
  if(!h||!h->ready||h->stopped||n<0||n>128000016||(!n&&type!=1))return 0;
  std::lock_guard<std::mutex> guard(h->lock);
  if(h->jobs.size()>=8)return 0;
  size_t used=n;for(auto& p:h->jobs)used+=p.data.size();if(used>160000000)return 0;
  h->jobs.push_back({type,0,n?B(data,data+n):B(),tag});h->signal();return 1;
 }catch(...){return 0;}
}

extern "C" int hs_send(HS* h,int type,const uint8_t* data,int n){
 return enqueue(h,type,data,n,0);
}
extern "C" int hs_send_shot(HS* h,const uint8_t* data,int n,uint32_t tag){
 return tag ? enqueue(h,17,data,n,tag) : 0;
}
