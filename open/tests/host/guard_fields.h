/* SPDX-License-Identifier: GPL-3.0-only */
/* every float the sound engine remembers, by its place: what guard_test.c spoils one by one (from the debug information
 * of engine.c). F(field, how many in a row) */
#define STRIP_F(F) F(hpf.b0,1) F(hpf.b1,1) F(hpf.b2,1) F(hpf.a1,1) F(hpf.a2,1) F(band[0].b0,1) F(band[0].b1,1) \
    F(band[0].b2,1) F(band[0].a1,1) F(band[0].a2,1) F(band[1].b0,1) F(band[1].b1,1) F(band[1].b2,1) \
    F(band[1].a1,1) F(band[1].a2,1) F(band[2].b0,1) F(band[2].b1,1) F(band[2].b2,1) F(band[2].a1,1) \
    F(band[2].a2,1) F(hpf_w,1) F(hs[0].z1,1) F(hs[0].z2,1) F(hs[1].z1,1) F(hs[1].z2,1) F(bs[0][0].z1,1) \
    F(bs[0][0].z2,1) F(bs[0][1].z1,1) F(bs[0][1].z2,1) F(bs[1][0].z1,1) F(bs[1][0].z2,1) F(bs[1][1].z1,1) \
    F(bs[1][1].z2,1) F(bs[2][0].z1,1) F(bs[2][0].z2,1) F(bs[2][1].z1,1) F(bs[2][1].z2,1) F(drive,1) F(drv_in,1) \
    F(drv_out,1) F(thr_db,1) F(makeup_db,1) F(env_db,1) F(gr_w,1) F(a_rel,1) F(part_g,1) \
    F(dck[0].o,1) F(dck[0].e,1) F(dck[1].o,1) F(dck[1].e,1)
#define BUS_F(F) F(thr_lin,1) F(rho,1) F(bias,1) F(makeup,1) F(mix,1) F(k_att,1) F(k_rel,1) F(k_a1,1) F(k_a2,1) \
    F(k_l1,1) F(k_l2,1) F(k_leak,1) F(sc.b0,1) F(sc.b1,1) F(sc.b2,1) F(sc.a1,1) F(sc.a2,1) F(scs[0].z1,1) \
    F(scs[0].z2,1) F(scs[1].z1,1) F(scs[1].z2,1) F(v1,1) F(v2,1) F(gr_view,1) F(gr_pk,1) F(hold_v,1) \
    F(dck[0].o,1) F(dck[0].e,1) F(dck[1].o,1) F(dck[1].e,1)
#define SLOT_F(F) F(level,1) F(lcur,1) F(lcs[0].z1,1) F(lcs[0].z2,1) F(lcs[0].x,1) F(lcs[0].y,1) F(lcs[1].z1,1) \
    F(lcs[1].z2,1) F(lcs[1].x,1) F(lcs[1].y,1) F(m.plate.decay,1) F(m.plate.damp,1) F(m.plate.bw,1) \
    F(m.plate.lp[0],2) F(m.plate.bwz,1) F(m.plate.fb[0],2) F(m.plate.pre_d,1) F(m.plate.mod_d,1) F(m.plate.lfo,1) \
    F(m.plate.lfo_inc,1) F(m.plate.dec_z[0],2) F(m.plate.half_in,1) F(m.plate.out_l0,1) F(m.plate.out_r0,1) \
    F(m.plate.out_l1,1) F(m.plate.out_r1,1) F(m.bbd.ph,1) F(m.bbd.inc,1) F(m.bbd.inc_tgt,1) F(m.bbd.fb,1) \
    F(m.bbd.mod,1) F(m.bbd.lfo,1) F(m.bbd.lfo_inc,1) F(m.bbd.width,1) F(m.bbd.cross,1) F(m.bbd.last[0],2) \
    F(m.bbd.prev[0],2) F(m.bbd.aa.b0,1) F(m.bbd.aa.b1,1) F(m.bbd.aa.b2,1) F(m.bbd.aa.a1,1) F(m.bbd.aa.a2,1) \
    F(m.bbd.rc.b0,1) F(m.bbd.rc.b1,1) F(m.bbd.rc.b2,1) F(m.bbd.rc.a1,1) F(m.bbd.rc.a2,1) F(m.bbd.aas[0].z1,1) \
    F(m.bbd.aas[0].z2,1) F(m.bbd.aas[0].x,1) F(m.bbd.aas[0].y,1) F(m.bbd.aas[1].z1,1) F(m.bbd.aas[1].z2,1) \
    F(m.bbd.aas[1].x,1) F(m.bbd.aas[1].y,1) F(m.bbd.rcs[0].z1,1) F(m.bbd.rcs[0].z2,1) F(m.bbd.rcs[0].x,1) \
    F(m.bbd.rcs[0].y,1) F(m.bbd.rcs[1].z1,1) F(m.bbd.rcs[1].z2,1) F(m.bbd.rcs[1].x,1) F(m.bbd.rcs[1].y,1) \
    F(m.bbd.hold[0],2) F(m.bbd.fbk[0],2) F(m.bbd.dc[0],2) F(m.echo.ph,1) F(m.echo.inc,1) F(m.echo.inc_tgt,1) \
    F(m.echo.swell,1) F(m.echo.wow,1) F(m.echo.lfo,1) F(m.echo.lfo_inc,1) F(m.echo.tone,1) F(m.echo.tz[0],2) \
    F(m.echo.last[0],4) F(m.echo.prev[0],4) F(m.echo.hp_z,1) F(m.echo.hp_k,1) F(m.echo.gl[0],4) F(m.echo.gr[0],4) \
    F(m.echo.fbg[0],4) F(m.echo.flut,1) F(m.echo.fph,1) F(m.echo.finc,1) F(m.echo.drive,1) F(m.echo.gap.b0,1) \
    F(m.echo.gap.b1,1) F(m.echo.gap.b2,1) F(m.echo.gap.a1,1) F(m.echo.gap.a2,1) F(m.echo.gaps[0].z1,1) \
    F(m.echo.gaps[0].z2,1) F(m.echo.gaps[0].x,1) F(m.echo.gaps[0].y,1) F(m.echo.hold,1) F(m.echo.to[0][0],12) \
    F(m.spring.ap[0][0],48) F(m.spring.a,1) F(m.spring.fb,1) F(m.spring.lp_k,1) F(m.spring.lp[0],2) \
    F(m.spring.hp[0],2) F(m.spring.ld[0],2) F(m.spring.dc[0],2) F(m.spring.half_in,1) F(m.spring.out_l0,1) \
    F(m.spring.out_r0,1) F(m.spring.out_l1,1) F(m.spring.out_r1,1) F(m.fdn.g[0],8) F(m.fdn.lp[0],8) \
    F(m.fdn.damp,1) F(m.fdn.pre_n,1) F(m.fdn.pre_c,1) F(m.fdn.env,1) F(m.fdn.gate,1) F(m.fdn.hold_n,1) \
    F(m.fdn.hold_c,1) F(m.fdn.rel_k,1) F(m.fdn.half_in,1) F(m.fdn.out_l0,1) F(m.fdn.out_r0,1) F(m.fdn.out_l1,1) \
    F(m.fdn.out_r1,1) F(m.ep3.d,1) F(m.ep3.d_tgt,1) F(m.ep3.rep,1) F(m.ep3.tone,1) F(m.ep3.tz,1) F(m.ep3.hz,1) \
    F(m.ep3.wob,1) F(m.ep3.lfo,1) F(m.ep3.fl,1) F(m.ep3.half_in,1) F(m.ep3.out0,1) F(m.ep3.out1,1) F(fin,1) \
    F(last[0],2) F(dck[0].o,1) F(dck[0].e,1) F(dck[1].o,1) F(dck[1].e,1)
#define INS_F(F) F(mix,1) F(m.clip.x1[0],2) F(m.clip.drive,1) F(m.clip.knee,1) F(m.clip.ceil,1) F(m.clip.trim,1) \
    F(m.fat.env,1) F(m.fat.drive,1) F(m.fat.att,1) F(m.fat.rel,1) F(m.fat.color,1) F(m.fat.gain,1) \
    F(m.fat.makeup,1) F(m.fat.lo[0],2) F(m.dyn.e[0],3) F(m.dyn.k[0],6) F(m.dyn.thr,1) F(m.dyn.slope,1) \
    F(m.dyn.knee,1) F(m.dyn.makeup,1) F(m.dyn.out,1) F(m.dyn.in,1) F(m.dyn.color,1) F(m.dyn.gthr,1) \
    F(m.dyn.hp[0],2) F(m.dyn.hk,1) F(m.flt.q[0].b0,1) F(m.flt.q[0].b1,1) F(m.flt.q[0].b2,1) F(m.flt.q[0].a1,1) \
    F(m.flt.q[0].a2,1) F(m.flt.q[1].b0,1) F(m.flt.q[1].b1,1) F(m.flt.q[1].b2,1) F(m.flt.q[1].a1,1) \
    F(m.flt.q[1].a2,1) F(m.flt.q[2].b0,1) F(m.flt.q[2].b1,1) F(m.flt.q[2].b2,1) F(m.flt.q[2].a1,1) \
    F(m.flt.q[2].a2,1) F(m.flt.q[3].b0,1) F(m.flt.q[3].b1,1) F(m.flt.q[3].b2,1) F(m.flt.q[3].a1,1) \
    F(m.flt.q[3].a2,1) F(m.flt.z[0][0][0],8) F(m.flt.z[1][0][0],8) F(m.flt.z[2][0][0],8) F(m.flt.z[3][0][0],8) \
    F(m.flt.a[0],8) F(m.flt.st[0][0],8) F(m.fx2.st[0][0],16) F(m.fx2.e[0],6) F(m.fx2.a[0],12) F(m.fx2.q[0].b0,1) \
    F(m.fx2.q[0].b1,1) F(m.fx2.q[0].b2,1) F(m.fx2.q[0].a1,1) F(m.fx2.q[0].a2,1) F(m.fx2.q[1].b0,1) \
    F(m.fx2.q[1].b1,1) F(m.fx2.q[1].b2,1) F(m.fx2.q[1].a1,1) F(m.fx2.q[1].a2,1) F(m.fx2.z[0][0][0],8) \
    F(m.fx2.z[1][0][0],8) F(m.mod.ap[0][0],24) F(m.mod.st[0][0],8) F(m.mod.fb[0],2) F(m.mod.a[0],10) \
    F(m.mod.ph,1) F(m.mod.ph2,1) F(m.mod.env,1) F(m.mod.hold[0],2) F(dck[0].o,1) F(dck[0].e,1) F(dck[1].o,1) \
    F(dck[1].e,1)
#define B303_F(F) F(cutoff,1) F(reso,1) F(reso_c,1) F(env_scaler,1) F(env_offset,1) F(accent,1) F(tuning,1) \
    F(amp_scaler,1) F(decay_c,1) F(accdec_c,1) F(slew_c,1) F(drv_makeup,1) F(drv_x,1) F(drv_wet,1) F(vol_g,1) \
    F(slew_pw[0],5) F(env_pw[0],5) F(g1[0],5) F(g2[0],5) F(c_inc,1) F(c_b0,1) F(c_k,1) F(c_g2,1) F(c_a,1) \
    F(osc_freq,1) F(slew_y,1) F(phase,1) F(env_c,1) F(env_y,1) F(rc1_y,1) F(rc2_y,1) F(accent_gain,1) F(amp_y,1) \
    F(dc.x1,1) F(dc.x2,1) F(dc.y1,1) F(dc.y2,1) F(hp1_x1,1) F(hp1_y1,1) F(f_y1,1) F(f_y2,1) F(f_y3,1) F(f_y4,1) \
    F(fb_x1,1) F(fb_y1,1) F(hb1[0].x1,1) F(hb1[0].y1,1) F(hb1[1].x1,1) F(hb1[1].y1,1) F(hb1[2].x1,1) \
    F(hb1[2].y1,1) F(hb1[3].x1,1) F(hb1[3].y1,1) F(hb1[4].x1,1) F(hb1[4].y1,1) F(hb1[5].x1,1) F(hb1[5].y1,1) \
    F(ap_x1,1) F(ap_y1,1) F(hp2_x1,1) F(hp2_y1,1) F(nt.x1,1) F(nt.x2,1) F(nt.y1,1) F(nt.y2,1) F(s_pre.z1,1) \
    F(s_pre.z2,1) F(s_post.z1,1) F(s_post.z2,1) F(up_lp.z1,1) F(up_lp.z2,1) F(down_lp.z1,1) F(down_lp.z2,1) \
    F(s_gain,1) F(s_inv,1) F(r_b[0],4) F(r_a[0],4) F(r_z[0],3) F(r_corr_b1,1) F(r_corr_z,1) F(r_tone_b1,1) \
    F(r_tone_z,1) F(dcb_x1,1) F(dcb_y1,1)
#define RB_F(F) F(phase,1) F(env,1) F(env_decay,1) F(acc_amount,1) F(acc_env,1) F(acc_coef,1) F(cs1,1) F(cs2,1) \
    F(amp_in,1) F(amp_fb,1) F(gate,1) F(amp,1) F(y1,1) F(y2,1) F(s,1) F(o,1) F(coefs[0],4) F(buf[0],64)
#define VOICE_F(F) F(g,1) F(m,1) F(g2,1) F(c,1) F(y,1) F(cg,1) F(cm,1) F(atk,1) F(atk_m,1) F(swp,1) F(swp_m,1) \
    F(out,1) F(inv,1) F(go,1) F(gr,1) F(gd,1) F(shape.k,1) F(shape.g,1) F(shape.c1,1) F(shape.c2,1) F(crush[0],2)
#define FX_F(F) F(rv_cur,1) F(ddck[0].o,1) F(ddck[0].e,1) F(ddck[1].o,1) F(ddck[1].e,1) F(tdck[0].o,1) \
    F(tdck[0].e,1) F(tdck[1].o,1) F(tdck[1].e,1) F(rv_level,1) F(rv_hp.b0,1) F(rv_hp.b1,1) F(rv_hp.b2,1) \
    F(rv_hp.a1,1) F(rv_hp.a2,1) F(rv_hp.x1,1) F(rv_hp.x2,1) F(rv_hp.y1,1) F(rv_hp.y2,1) F(rv_hp2.b0,1) \
    F(rv_hp2.b1,1) F(rv_hp2.b2,1) F(rv_hp2.a1,1) F(rv_hp2.a2,1) F(rv_hp2.x1,1) F(rv_hp2.x2,1) F(rv_hp2.y1,1) \
    F(rv_hp2.y2,1) F(dl_time_ms,1) F(dl_fdbk,1) F(dl_tone,1) F(dl_level,1) F(bpm,1) F(wear,1) F(dl_hp.b0,1) \
    F(dl_hp.b1,1) F(dl_hp.b2,1) F(dl_hp.a1,1) F(dl_hp.a2,1) F(dl_hp.x1,1) F(dl_hp.x2,1) F(dl_hp.y1,1) \
    F(dl_hp.y2,1) F(dcur,1) F(lp,1) F(tape_hp,1) F(dl_wa,1) F(dl_wb,1) F(drive,1) F(volume,1) F(comp,1) \
    F(shape.k,1) F(shape.g,1) F(shape.c1,1) F(shape.c2,1) F(crush_st[0],2) F(crush_str[0],2) F(comp_env_db,1) \
    F(comp_det,1) F(c_thr,1) F(c_slope,1) F(c_makeup,1) F(c_drel,1) F(c_atk,1) F(c_rel,1) F(room.stage[0][0],128) \
    F(room.read[0][0],128) F(room.c[0],8) F(room.a[0],8) F(room.lp[0],8) F(room.tap_a,1) F(room.tap_k,1) \
    F(room.tap_zl,1) F(room.tap_zr,1) F(room.emph_x,1) F(room.emph_l,1) F(room.emph_r,1) F(room.out_gain,1)
#define MASTER_F(F) F(thr_db,1) F(slope,1) F(knee,1) F(a_att,1) F(a_rel,1) F(makeup,1) F(mix,1) F(thr_c,1) \
    F(slope_c,1) F(mk_c,1) F(mix_c,1) F(gr,1) F(gr_pk,1) F(hold_db,1) F(ms,1) F(a_det,1) F(want,1) F(g_lin,1) \
    F(g_step,1) F(pump_db,1) F(pump,1) F(pump_tgt,1) F(a_pump,1) F(gr_view,1) F(g,1) F(g_t,1) F(k,1) F(a1,1) \
    F(ic1,1) F(ic2,1) F(ic1r,1) F(ic2r,1) F(vol_cur,1) F(env,1) F(gain,1) F(inv_env,1) F(env_slow,1) F(la[0],64) \
    F(la_r[0],64) F(last[0],2) F(dck[0].o,1) F(dck[0].e,1) F(dck[1].o,1) F(dck[1].e,1) F(ldck[0].o,1) \
    F(ldck[0].e,1) F(ldck[1].o,1) F(ldck[1].e,1)
#define D808_F(F) F(pan_l[0],11) F(pan_r[0],11) F(pan_lc[0],11) F(pan_rc[0],11) F(kit_l,1) F(kit_r,1) F(semis,1)
#define D909_F(F) F(pan_l[0],11) F(pan_r[0],11) F(pan_lc[0],11) F(pan_rc[0],11) F(kit_l,1) F(kit_r,1) F(semis,1)
