/* SPDX-License-Identifier: GPL-3.0-only */
/* The bus compressor's fast loop (mixer.c: bus_run) against the same sample by sample (bus_glide, as it was until 6552aff): the same to the bit,
 * every side chain, and while what it is held at comes and goes */
#include "mixer.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* the same sample by sample, with the reduction gliding to where it is held (mx_buscomp_hold) */
static __attribute__((noinline)) float bus_glide(mx_buscomp_t *c, float *l, float *r, int n)
{
    float v1 = c->v1, v2 = c->v2, peak = 0.0f;
    const float tl = c->thr_lin, rho = c->rho, bias = c->bias, mk = c->makeup, wet = c->mix, dry = 1.0f - c->mix,
                ka = c->k_att, kr = c->k_rel, kk = c->k_leak, ka2 = c->k_a2, kl1 = c->k_l1, kl2 = c->k_l2;
    const int autorel = c->autorel;
    const float hold = c->hold_on ? c->gr_pk : 0.0f, hk = c->hold_on ? 0.002f : 0.0002f;
    float hv = c->hold_v;
    int i;
    for (i = 0; i < n; i++) {
        float dl = l[i], dr = r[i], v = v1 + v2, sc, drive, cur, g;
        if (c->schpf_on) {
            dl = bq_tick(&c->sc, &c->scs[0], dl);
            dr = bq_tick(&c->sc, &c->scs[1], dr);
        }
        /* the side-chain VCA (the louder side, rectified) and the rectifier's charging voltage */
        sc = fm_maxf(fm_fabsf(dl), fm_fabsf(dr)) * tl * fm_db2lin(-rho * v);
        drive = BUS_GC * sc - bias;
        cur = drive > v ? (drive - v) * ka : 0.0f;          /* through the diode and ATTACK */
        if (autorel) {
            v1 += cur - v1 * kl1 - v * kk;
            v2 += (cur - v * kk) * ka2 - v2 * kl2;
        } else
            v1 += cur - v1 * (kr + kk);
        v1 = fm_maxf(v1, 0.0f);
        v2 = fm_maxf(v2, 0.0f);
        v = v1 + v2;
        if (hv != hold) {                                    /* (mx_buscomp_hold: as the master's) */
            hv += (hold - hv) * hk;
            if (fm_fabsf(hold - hv) < 1e-3f)
                hv = hold;
        }
        v = fm_maxf(v, hv);
        g = fm_db2lin(-v);
        l[i] = l[i] * (g * mk * wet + dry);
        r[i] = r[i] * (g * mk * wet + dry);
        if (v > peak)
            peak = v;
    }
    c->v1 = fm_flush(v1);
    c->v2 = fm_flush(v2);
    c->scs[0].z1 = fm_flush(c->scs[0].z1);
    c->scs[0].z2 = fm_flush(c->scs[0].z2);
    c->scs[1].z1 = fm_flush(c->scs[1].z1);
    c->scs[1].z2 = fm_flush(c->scs[1].z2);
    c->hold_v = hv;
    return peak;
}
int main(void){ int t,bad=0; long N=0; for(t=0;t<4000;t++){ mx_buscomp_t a,b; float l[64],r[64],l2[64],r2[64]; int i,k; srand(t); mx_buscomp_init(&a);
 for(i=0;i<mx_buscomp_nparams();i++) mx_buscomp_set(&a,i,rand()%(mx_buscomp_param(i)->max+1)); a.pot[MXB_IN]=1; if(t&1) a.pot[MXB_SCHPF]=rand()%2; bus_update(&a); a.dirty=0; b=a;
 float amp=powf(10,(rand()%100-70)/20.f);
 for(k=0;k<40;k++){ int n=1+rand()%64; for(i=0;i<n;i++){ l2[i]=l[i]=(k%7==3)?0:amp*(rand()/(float)RAND_MAX*2-1); r2[i]=r[i]=(rand()&1)?l[i]:0;} if(rand()%5==0){ int on=rand()&1; mx_buscomp_hold(&a,on); mx_buscomp_hold(&b,on); a.gr_pk=b.gr_pk=on?rand()%200/20.f:a.gr_pk; }
 float p=bus_run(&a,l,r,n),q=bus_glide(&b,l2,r2,n); N+=n;
 if(memcmp(l,l2,4*n)||memcmp(r,r2,4*n)||p!=q||a.v1!=b.v1||a.v2!=b.v2||a.hold_v!=b.hold_v||memcmp(a.scs,b.scs,sizeof a.scs)){bad++;if(bad<5)printf("t%d k%d %g %g %g %g\n",t,k,p,q,a.v1,b.v1);break;} } }
 printf("bad %d of %d, %ld samples\n",bad,t,N); return bad != 0;}
