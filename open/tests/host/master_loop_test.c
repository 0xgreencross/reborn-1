/* SPDX-License-Identifier: GPL-3.0-only */
/* The master's compressor and filter in passes (master.c: comp_even, pi32_svf) against the same sample by sample: the same to the bit */
#include "master.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float old_cf(master_t *m, float *xl, float *xr, int n){ const float gm = m->comp_on ? comp_part(m, xl, xr, n) : 0.0f;
 if (m->mode) { float g=m->g,a1=m->a1; int ch; for(ch=0;ch<2;ch++) filt_part(m, ch?xr:xl,n,ch?&m->ic1r:&m->ic1,ch?&m->ic2r:&m->ic2,&g,&a1); m->g=g;m->a1=a1; }
 else { m->ic1=m->ic1r=0; m->ic2=xl[n-1]; m->ic2r=xr[n-1]; } return gm; }
int main(void){ int t,bad=0,ev=0; long N=0; for(t=0;t<4000;t++){ master_t a,b; float l[256],r[256],l2[256],r2[256]; int i,k; srand(t); memset(&a,0,sizeof a); master_init(&a);
 for(i=0;i<MST_NPARAMS;i++) if(rand()&1) master_set(&a,i,rand()%(master_param(i)->max+1)); take_over(&a); a.seen=1; b=a;
 float amp=powf(10,(rand()%90-60)/20.f);
 for(k=0;k<60;k++){ int n=k%9==8?1+rand()%60:4*(1+rand()%64); if(k%9==8) n=(n+3)&~3; if(rand()%20==0) master_key(&a,0,1),b.pump_tgt=a.pump_tgt; for(i=0;i<n;i++){ l2[i]=l[i]=(k%7==3)?0:amp*(rand()/(float)RAND_MAX*2-1); r2[i]=r[i]=(rand()&1)?l[i]:0;}
 ev += a.comp_on && a.mix_c==a.mix && a.pump_tgt<=a.pump;
 float p=comp_filt(&a,l,r,n),q=old_cf(&b,l2,r2,n); N+=n;
 if(memcmp(l,l2,4*n)||memcmp(r,r2,4*n)||p!=q||memcmp(&a,&b,sizeof a)){bad++;if(bad<5)printf("t%d k%d n%d %g %g gr %g %g\n",t,k,n,p,q,a.gr,b.gr);break;} } }
 printf("bad %d of %d, %ld samples, even %d\n",bad,t,N,ev); return bad != 0;}
