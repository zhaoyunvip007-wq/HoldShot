#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Application callbacks run on the connection thread. Only acknowledged
// deliveries count. 100=verify SAS, 101=store PSK, 102=online, 103=RTT µs,
// 104=acknowledged, 105=failed, 106=100 RTTs (P50 and P95 in µs). Never release a session before run returns.
typedef int (*HSNotify)(uint64_t token,int event,const uint8_t *data,int size);
typedef struct HS HS;
HS* hs_new(uint64_t token,HSNotify notify);
void hs_run(HS*,const char* ipv4,const uint8_t* psk,const char* inbox);
void hs_stop(HS*);
void hs_free(HS*);
// Optional local correlation tag for a screenshot. Echoed as 4 big-endian
// bytes in the local 104/105 callback only; never transmitted to the peer.
int hs_send_shot(HS*,const uint8_t*,int size,uint32_t tag);
int hs_send(HS*,int type,const uint8_t*,int size);
#ifdef __cplusplus
}
#endif
