#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern uint8_t M[1<<23]; extern uint32_t r[16],sp,HEAP; extern uint64_t N,Y,B; __attribute__((weak)) uint64_t FO;
static inline float F(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static inline uint32_t U(float f){uint32_t u;memcpy(&u,&f,4);return u;}
static inline int32_t FTI(float f){return f>=2147483648.f?2147483647:f<=-2147483648.f?(int32_t)0x80000000:(int32_t)f;}
#define AD(a,n) ({uint32_t q_=(a); if(q_<32||q_+(n)>sizeof M) abort(); q_;})
#define RD(a) ({uint32_t v_1;memcpy(&v_1,M+AD(a,4),4);v_1;})
#define RH(a) ({uint16_t v_1;memcpy(&v_1,M+AD(a,2),2);(uint32_t)v_1;})
#define RB(a) ((uint32_t)M[AD(a,1)])
#define W(a,v) do{uint32_t v_2=(v);memcpy(M+AD(a,4),&v_2,4);}while(0)
#define WH(a,v) do{uint16_t v_2=(uint16_t)(v);memcpy(M+AD(a,2),&v_2,2);}while(0)
#define WB(a,v) (M[AD(a,1)]=(uint8_t)(v))
#define C_memcpy() do{memcpy(M+AD(r[0],r[2]),M+AD(r[1],r[2]),r[2]);N+=r[2]/4*3;Y+=r[2]/4*30;}while(0)
#define C_memset() do{memset(M+AD(r[0],r[2]),r[1],r[2]);N+=r[2]/4*3;Y+=r[2]/4*20;}while(0)
void pi_load(void);
#define Hh(x) ((int32_t)(int16_t)((x)>>16))
#define Hl(x) ((int32_t)(int16_t)(x))
static inline uint32_t MACS(uint32_t a,int32_t x,int32_t y){int64_t s=(int64_t)(int32_t)a+(int64_t)x*y; if(s>2147483647||s<-2147483648LL)abort(); return (uint32_t)s;}
#define SAT16(x) ({int32_t v_3=(int32_t)(x); (uint32_t)(v_3>32767?32767:v_3<-32768?-32768:v_3);})
