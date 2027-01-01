/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* now and then in what takes long: the filter unit may want its next run (hal/fm1_eq.h) */
#ifdef __PI32V2__
extern void dsp_poll(void);
#define DSP_POLL() dsp_poll()
#else
#define DSP_POLL() ((void)0)
#endif
