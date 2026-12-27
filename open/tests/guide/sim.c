#include "web/emu/x0x_web.c"
#define EX __attribute__((used,visibility("default")))
static char sb[20000];
EX void t_iface(int v){proj.set.iface=v;}
EX const char*t_state(void){
  char *q=sb; const char*V[]={"HOME","PART","SEQ","GEN","FX","MIX","SONG","GLO","PERF","LIVE"};
  q+=sprintf(q,"{\"view\":%d,\"home\":%d,\"part_\":%d,\"seq_\":%d,\"gen_\":%d,\"fx_\":%d,\"mix_\":%d,\"song_\":%d,\"glo_\":%d,\"perf_\":%d,\"live_\":%d,",ui.view,V_HOME,V_PART,V_SEQ,V_GEN,V_FX,V_MIX,V_SONG,V_GLO,V_PERF,V_LIVE);
  q+=sprintf(q,"\"part\":\"%s\",\"title\":\"%s\",\"page\":%d,\"pages\":%d,\"ov\":%d,\"playing\":%d,\"rec\":%d,\"iface\":%d,\"mute\":%u,\"solo\":%u,\"dirty\":%d,\"mixsel\":%d,\"pbank\":%d,\"spage\":%d,",PART_N[ui.part],pg.title[cur_page()],cur_page(),pg.n,ui.overlay,(int)seq.playing,ui.rec,proj.set.iface,(unsigned)seq.mute,(unsigned)seq.solo,ui.dirty,ui.mixsel,ui.pbank,ui.spage);
  q+=sprintf(q,"\"ppat\":[%d,%d,%d,%d],\"bpm\":%.1f,\"knobs\":[",seq.ppat[0],seq.ppat[1],seq.ppat[2],seq.ppat[3],seq.bpm);
  for(int i=0;i<4;i++){pref_t r=pg.r[cur_page()][i];char a[64]="",b[64]="",n[64]="";if(r.kind!=R_NONE){put_s(n,pref_name(r));pref_value(r,a,b);}q+=sprintf(q,"%s[\"%s\",\"%s%s%s\"]",i?",":"",n,a,b[0]?" ":"",b);}
  q+=sprintf(q,"],\"row\":");
  if(ui.overlay==O_LIST){pref_t r=list_rows[ui.list_sel];char a[64]="",b[64]="",n[64]="";put_s(n,pref_name(r));if(r.kind!=R_ACT)pref_value(r,a,b);q+=sprintf(q,"[%d,\"%s\",\"%s%s%s\"]",ui.list_sel,n,a,b[0]?" ":"",b);}else q+=sprintf(q,"null");
  sprintf(q,"}");return sb;}
/* the rows of the open list */
EX const char*t_list(void){char*q=sb;*q=0;if(ui.overlay!=O_LIST)return sb;for(int i=0;i<ui.list_n;i++){pref_t r=list_rows[i];char a[64]="",b[64]="",n[64]="";if(r.kind==R_HDR){hdr_name(r,n);q+=sprintf(q,"# %s\n",n);continue;}put_s(n,pref_name(r));if(r.kind!=R_ACT)pref_value(r,a,b);q+=sprintf(q,"%d %s = %s %s  (%d.%d.%d.%d)\n",i,n,a,b,r.kind,r.a,r.b,r.c);}return sb;}
/* the setting under knob k, or in the list's row (k<0) */
EX const char*t_ref(int k){pref_t r=k<0?(ui.overlay==O_LIST?list_rows[ui.list_sel]:NONE):pg.r[cur_page()][k];sprintf(sb,"%d.%d.%d.%d",r.kind,r.a,r.b,r.c);return sb;}
EX const char*t_filter(void){char a[64]="",b[64]="";pref_value(PR(R_ENG,T_MST,0,MST_DJF),a,b);char*q=b;while(*q==' ')q++;sprintf(sb,"%s",q);return sb;}
/* MIDI from the computer, and how much went out to it: notes, CCs, clocks */
EX void t_midi(int st,int a,int b){min_q[mi_w++%MQ]=(uint32_t)(st>=0xF8?15:st>>4)|(uint32_t)st<<8|(uint32_t)a<<16|(uint32_t)b<<24;}
EX uint32_t t_midi_out(int k){return k==0?note_ons:k==1?cc_outs:clock_out_count;}
/* everything a press can change, in groups (twin/press.py): the name and size of group k (0: no more), and all of them copied out */
static struct { const char *n; volatile void *p; unsigned len; } T_SNAP[] = {
#define G(n, x) {n, (volatile void *)&(x), sizeof(x)}
  G("settings", proj.set), G("sounds", proj.sound), G("patterns", proj.pat), G("song", proj.arr), G("part mutes", seq.mute), G("drum mutes", seq.vmute),
  G("solo", seq.solo), G("drop", seq.drop), G("pattern playing", seq.ppat), G("pattern cued", seq.pcue), G("chain from", seq.chain_a), G("chain to", seq.chain_b),
  G("song on", seq.song_on), G("song start", seq.song_start), G("tempo", seq.bpm), G("playing", seq.playing), G("recording", ui.rec), G("page", ui.view), G("part", ui.part), G("drum", ui.sel),
  G("knob page", ui.page), G("steps shown", ui.spage), G("bank", ui.pbank), G("mix part", ui.mixsel), G("octave", ui.oct), G("free play", ui.freeplay), G("window", ui.overlay)};
EX const char *t_group(int k) { return k < (int)(sizeof T_SNAP / sizeof *T_SNAP) ? T_SNAP[k].n : ""; }
EX unsigned t_group_len(int k) { return T_SNAP[k].len; }
EX void t_snap(uint8_t *o) { for (unsigned k = 0; k < sizeof T_SNAP / sizeof *T_SNAP; k++) { memcpy(o, (void *)T_SNAP[k].p, T_SNAP[k].len); o += T_SNAP[k].len; } }
