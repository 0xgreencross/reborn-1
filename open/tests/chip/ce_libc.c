/* SPDX-License-Identifier: GPL-3.0-only */
/* tiny C library for the emulated simulator; na_*: done on the PC (native.c) */
#include <stdarg.h>
#include <stdint.h>
#include "stdio.h"
int na_open(const char*,const char*); int na_close(int); int na_get(int); int na_seek(int,int,int); int na_tell(int);
int na_wr(int,const void*,int); int na_rd(int,void*,int); void na_dbl(char*,int,double*); void na_dhex(double*,const char*); void na_exit(int);
int na_env(const char*,char*,int); int na_put(int,const char*,int);
struct ce_file{int h;}; static struct ce_file F_[16]; FILE ce_out={1},ce_err={2};
FILE*fopen(const char*p,const char*m){int h=na_open(p,m),i; if(h<0)return 0; for(i=0;i<16;i++)if(!F_[i].h){F_[i].h=h;return &F_[i];} return 0;}
int fclose(FILE*f){na_close(f->h);f->h=0;return 0;}
int fgetc(FILE*f){return na_get(f->h);}
int fputc(int c,FILE*f){char k=c;na_wr(f->h,&k,1);return c;}
int fseek(FILE*f,long o,int w){return na_seek(f->h,o,w);} long ftell(FILE*f){return na_tell(f->h);}
int fflush(FILE*f){return 0;}
unsigned fread(void*p,unsigned s,unsigned n,FILE*f){return na_rd(f->h,p,s*n)/s;}
unsigned fwrite(const void*p,unsigned s,unsigned n,FILE*f){return na_wr(f->h,p,s*n)/s;}
char*fgets(char*b,int n,FILE*f){int i=0,c; while(i+1<n){c=na_get(f->h);if(c<0)break;b[i++]=c;if(c=='\n')break;} b[i]=0;return i?b:0;}
int vsnprintf(char*o,unsigned m,const char*f,va_list a){unsigned n=0; char t[64]; const char*s; 
#define P(c) do{ if(n+1<m)o[n]=(c); n++; }while(0)
 for(;*f;f++){ int w=0,pr=-1,l=0,z=0,k,len,neg=0,left=0,plus=0; uint32_t v; if(*f!='%'){P(*f);continue;} f++;
  for(;;f++){if(*f=='0')z=1;else if(*f=='-')left=1;else if(*f=='+')plus=1;else break;}
  if(*f=='*'){w=va_arg(a,int);f++;} while(*f>='0'&&*f<='9')w=w*10+*f++-'0';
  if(*f=='.'){f++;pr=0;if(*f=='*'){pr=va_arg(a,int);f++;} while(*f>='0'&&*f<='9')pr=pr*10+*f++-'0';}
  while(*f=='l'||*f=='z'||*f=='h'){l+=*f=='l';f++;}
  s=t;
  if(*f=='s'){s=va_arg(a,const char*);if(!s)s="(null)";for(len=0;s[len]&&(pr<0||len<pr);len++);z=0;}
  else if(*f=='c'){t[0]=va_arg(a,int);len=1;z=0;}
  else if(*f=='%'){t[0]='%';len=1;}
  else if(*f=='f'||*f=='g'||*f=='e'){double d=va_arg(a,double);na_dbl(t,pr<0?6:pr,&d);for(len=0;t[len];len++);}
  else { uint32_t b=(*f=='x'||*f=='X')?16:10; char q[34]; if(l>1){uint64_t vv=va_arg(a,uint64_t);v=(uint32_t)vv;} else v=va_arg(a,uint32_t); if((*f=='d'||*f=='i')&&(int32_t)v<0){neg=1;v=-v;}
    k=0; do{uint32_t d=v%b;q[k++]=d<10?'0'+d:(*f=='X'?'A':'a')+d-10;v/=b;}while(v); while(k<pr)q[k++]='0'; if(pr>=0)z=0;
    len=0; if(neg)t[len++]='-'; else if(plus)t[len++]='+'; if(z&&w>0)while(k+len<w&&k<32)q[k++]='0'; while(k)t[len++]=q[--k]; }
  if(!left)for(k=len;k<w;k++)P(' '); for(k=0;k<len;k++)P(s[k]); if(left)for(k=len;k<w;k++)P(' ');
 }
 if(m)o[n<m?n:m-1]=0; return n;}
static char big[4096];
int snprintf(char*o,unsigned m,const char*f,...){va_list a;int n;va_start(a,f);n=vsnprintf(o,m,f,a);va_end(a);return n;}
int printf(const char*f,...){va_list a;int n;va_start(a,f);n=vsnprintf(big,sizeof big,f,a);va_end(a);na_put(1,big,n);return n;}
int fprintf(FILE*g,const char*f,...){va_list a;int n;va_start(a,f);n=vsnprintf(big,sizeof big,f,a);va_end(a);if(g==&ce_err)na_put(2,big,n);else na_wr(g->h,big,n);return n;}
int perror_(const char*s){return printf("%s?\n",s);} void perror(const char*s){printf("%s: not opened\n",s);}
static int sp_(int c){return c==' '||c=='\n'||c=='\t'||c=='\r';}
int sscanf(const char*s,const char*f,...){va_list a;const char*s0=s;int n=0;va_start(a,f);
 for(;*f;f++){ int w=0; if(sp_(*f)){while(sp_(*s))s++;continue;} if(*f!='%'){if(*s!=*f)break;s++;continue;} f++; while(*f>='0'&&*f<='9')w=w*10+*f++-'0';
  if(*f=='n'){*va_arg(a,int*)=s-s0;continue;}
  while(sp_(*s))s++; if(!*s)break;
  if(*f=='s'){char*o=va_arg(a,char*);int i=0;while(*s&&!sp_(*s)&&(!w||i<w))o[i++]=*s++;o[i]=0;n++;}
  else {int g=0,v=0,b=*f=='x'?16:10,k=0;if(*s=='-'){g=1;s++;}else if(*s=='+')s++; for(;;s++,k++){int c=*s,d=c>='0'&&c<='9'?c-'0':b==16&&(c|32)>='a'&&(c|32)<='f'?(c|32)-'a'+10:99;if(d>=b)break;v=v*b+d;} if(!k)break; *va_arg(a,int*)=g?-v:v;n++;}
 } va_end(a); if(!n&&!*s)return -1; return n;}
long strtol(const char*s,char**e,int b){int g=0;uint32_t v=0;while(sp_(*s))s++;if(*s=='-'){g=1;s++;}else if(*s=='+')s++; if((b==0||b==16)&&s[0]=='0'&&(s[1]|32)=='x'){s+=2;b=16;} if(!b)b=*s=='0'?8:10;
 for(;;s++){int c=*s,d=c>='0'&&c<='9'?c-'0':(c|32)>='a'&&(c|32)<='z'?(c|32)-'a'+10:99;if(d>=b)break;v=v*b+d;} if(e)*e=(char*)s;return g?-v:v;}
unsigned long strtoul(const char*s,char**e,int b){return strtol(s,e,b);} int atoi(const char*s){return strtol(s,0,10);}
double atof(const char*s){double d;na_dhex(&d,s);return d;}
int strcmp(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return *(unsigned char*)a-*(unsigned char*)b;}
int strncmp(const char*a,const char*b,unsigned n){while(n&&*a&&*a==*b)a++,b++,n--;return n?*(unsigned char*)a-*(unsigned char*)b:0;}
char*strchr(const char*s,int c){for(;;s++){if(*s==(char)c)return(char*)s;if(!*s)return 0;}}
unsigned strlen(const char*s){unsigned n=0;while(s[n])n++;return n;}
char*strstr(const char*h,const char*q){unsigned n=strlen(q);for(;*h;h++)if(!strncmp(h,q,n))return(char*)h;return n?0:(char*)h;}
int memcmp(const void*a,const void*b,unsigned n){const unsigned char*p=a,*q=b;for(;n;n--,p++,q++)if(*p!=*q)return*p-*q;return 0;}
void*memmove(void*d,const void*s,unsigned n){char*p=d;const char*q=s;if(p<q)while(n--)*p++=*q++;else while(n--)p[n]=q[n];return d;}
static char envb[4][200];static int envi;char*getenv(const char*n){char*b=envb[envi++&3];return na_env(n,b,200)?b:0;}
static char hp[1<<20];static unsigned hn;void*malloc(unsigned n){void*p=hp+hn;hn+=(n+7)&~7u;if(hn>sizeof hp)na_exit(99);return p;} void free(void*p){}
void exit(int c){na_exit(c);}
float fabsf(float x){union{float f;uint32_t u;}q;q.f=x;q.u&=0x7fffffff;return q.f;}
float fmaxf(float a,float b){return a>b?a:b;} float fminf(float a,float b){return a<b?a:b;}
int clock_gettime(int c,void*t){((int*)t)[0]=0;((int*)t)[1]=0;((int*)t)[2]=0;((int*)t)[3]=0;return 0;}
int ce_main(const char*const*v,int n);
#ifdef EXT
extern const uint8_t ce_e0[],ce_e1[]; void rbd_ext_set(int,const uint8_t*);
#endif
int main(int,char**);
extern char ce_a1[],ce_a2[]; char ce_a1[300],ce_a2[300]; int na_args(char*,char*);
void ce_start(void){char*v[4];int c;v[0]="emu";v[1]=ce_a1;v[2]=ce_a2;v[3]=0;c=na_args(ce_a1,ce_a2);
#ifdef EXT
 rbd_ext_set(0,ce_e0);rbd_ext_set(1,ce_e1);
#endif
 na_exit(main(c,v));}
