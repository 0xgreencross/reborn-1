/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <math.h>
#include "pi.h"
uint8_t M[1<<23]; uint32_t r[16],sp,HEAP; uint64_t N,Y,B,FO;
static FILE*H[64]; static char**AV; static int AC;
#define S(i) ((char*)M+r[i])
void C_na_open(void){int i;for(i=3;H[i];i++);H[i]=fopen(S(0),S(1));r[0]=H[i]?i:-1;}
void C_na_close(void){fclose(H[r[0]]);H[r[0]]=0;}
void C_na_get(void){r[0]=fgetc(H[r[0]]);}
void C_na_seek(void){r[0]=fseek(H[r[0]],(int)r[1],r[2]);}
void C_na_tell(void){r[0]=ftell(H[r[0]]);}
void C_na_wr(void){r[0]=fwrite(S(1),1,r[2],H[r[0]]);}
void C_na_rd(void){r[0]=fread(S(1),1,r[2],H[r[0]]);}
void C_na_put(void){fwrite(S(1),1,r[2],r[0]==2?stderr:stdout);}
void C_na_dbl(void){double d;memcpy(&d,S(2),8);sprintf(S(0),"%.*f",(int)r[1],d);}
void C_na_dhex(void){double d=atof(S(1));memcpy(S(0),&d,8);}
void C_na_exit(void){fflush(0);if(getenv("CYC"))fprintf(stderr,"%.0f clocks\n",Y/8.);exit(r[0]);}
void C_na_env(void){char*e=getenv(S(0));if(e)strcpy(S(1),e);r[0]=e!=0;}
void C_na_args(void){strcpy(S(0),AV[1]);strcpy(S(1),AC>2?AV[2]:".");r[0]=3;}
/* doubles and 64-bit: low half in the lower register */
static double D(int i){uint64_t u=(uint64_t)r[i+1]<<32|r[i];double d;memcpy(&d,&u,8);return d;}
static void RD_(double d){uint64_t u;memcpy(&u,&d,8);r[0]=u;r[1]=u>>32;}
static uint64_t L(int i){return (uint64_t)r[i+1]<<32|r[i];} static void RL(uint64_t u){r[0]=u;r[1]=u>>32;}
#define OP(n,o) void C_##n(void){RD_(D(0) o D(2));}
OP(__adddf3,+) OP(__subdf3,-) OP(__muldf3,*) OP(__divdf3,/)
#define CM(n,e) void C_##n(void){double a=D(0),b=D(2);r[0]=(e);}
CM(__eqdf2,a!=b) CM(__nedf2,a!=b) CM(__ltdf2,a<b?-1:1) CM(__ledf2,a<=b?0:1) CM(__gtdf2,a>b?1:-1) CM(__gedf2,a>=b?0:-1) CM(__unorddf2,a!=a||b!=b)
void C___extendsfdf2(void){RD_(F(r[0]));} void C___truncdfsf2(void){r[0]=U((float)D(0));}
void C___fixdfsi(void){r[0]=(int32_t)D(0);} void C___fixunsdfsi(void){r[0]=(uint32_t)D(0);} void C___floatsidf(void){RD_((int32_t)r[0]);} void C___floatunsidf(void){RD_(r[0]);}
void C___floatundidf(void){RD_((double)L(0));} void C___floatdidf(void){RD_((double)(int64_t)L(0));} void C___fixunsdfdi(void){RL((uint64_t)D(0));} void C___fixdfdi(void){RL((int64_t)D(0));}
void C___floatdisf(void){r[0]=U((float)(int64_t)L(0));} void C___floatundisf(void){r[0]=U((float)L(0));}
void C___udivdi3(void){RL(L(0)/L(2));} void C___umoddi3(void){RL(L(0)%L(2));} void C___divdi3(void){RL((int64_t)L(0)/(int64_t)L(2));} void C___moddi3(void){RL((int64_t)L(0)%(int64_t)L(2));}
void C___muldi3(void){RL(L(0)*L(2));} void C___ashldi3(void){RL(L(0)<<r[2]);} void C___lshrdi3(void){RL(L(0)>>r[2]);} void C___ashrdi3(void){RL((int64_t)L(0)>>r[2]);}
void C___udivsi3(void){r[0]/=r[1];} void C___umodsi3(void){r[0]%=r[1];} void C___divsi3(void){r[0]=(int32_t)r[0]/(int32_t)r[1];} void C___modsi3(void){r[0]=(int32_t)r[0]%(int32_t)r[1];}
#define F1(n) void C_##n(void){r[0]=U(n(F(r[0])));}
#define D1(n) void C_##n(void){RD_(n(D(0)));}
F1(sinf) F1(cosf) F1(tanf) F1(expf) F1(exp2f) F1(logf) F1(log2f) F1(log10f) F1(sqrtf) F1(floorf) F1(ceilf) F1(tanhf) F1(roundf) D1(log10) D1(sin) D1(cos) D1(exp) D1(log) D1(sqrt) D1(floor)
void C_powf(void){r[0]=U(powf(F(r[0]),F(r[1])));} void C_pow(void){RD_(pow(D(0),D(2)));} void C_lrintf(void){r[0]=lrintf(F(r[0]));}
void C_ce_start(void); int main(int c,char**v){AC=c;AV=v;pi_load();C_ce_start();return 0;}
/* the slices' locks: one core here */
void C___sync_lock_test_and_set_4(void){uint32_t a=r[0],o=RD(a);W(a,r[1]);r[0]=o;}
void C___sync_val_compare_and_swap_4(void){uint32_t a=r[0],o=RD(a);if(o==r[1])W(a,r[2]);r[0]=o;}
void C___sync_lock_release_4(void){W(r[0],0);}
void C___sync_synchronize(void){}
void C___sync_fetch_and_add_4(void){uint32_t a=r[0],o=RD(a);W(a,o+r[1]);r[0]=o;}
