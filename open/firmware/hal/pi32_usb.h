/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_USB_H
#define PI32_USB_H
#include <stdint.h>
/* The USB channels' inner loop for the AC79's cores (pi32v2): see usb.c uac_chan, whose sums in C these are, to the bit. */
#ifdef __PI32V2__
/* One value. Each output's four samples are the last one's a place on (P: the oldest, S: the newest; the next one is loaded into P's place):
 * one load a value for them, and all loads beside the sums. Ends as it begins after four */
#define PI32_USBR(P, Q, R, S) \
    "%[a] = %[" P "] - %[" Q "] (f) #\n\t%[w] = [%[c]++=4]\n\t" \
    "%[" P "] = %[" R "] - %[" Q "] (f)\n\t" \
    "%[a] = %[a] * %[w] (f) #\n\t%[w] = [%[c]++=4]\n\t" \
    "%[d] = %[" S "] - %[" Q "] (f)\n\t" \
    "%[" P "] = %[" P "] * %[w] (f) #\n\t%[w] = [%[c]++=4]\n\t" \
    "%[a] = %[" Q "] + %[a] (f)\n\t" \
    "%[d] = %[d] * %[w] (f)\n\t" \
    "%[a] = %[a] + %[" P "] (f) #\n\t%[" P "] = [%[p]++=4]\n\t" \
    "%[a] = %[a] + %[d] (f)\n\t" \
    "%[a] = %[a] * %[g] (f)\n\t" \
    "%[a] = %[a] + %[half] (f)\n\t" \
    "%[a] = ftoi(%[a]) (trunc)\n\t" \
    "%[a] = %[a] - %[lo]\n\t" \
    "%[a] = sat16(%[a]) (s)\n\t" \
    "h[%[o]++=%[st]] = %[a]\n\t"
/* four * 4 values into o; p: the first one's four samples. It reads one past the last one's, never used */
#define PI32_USB_ROW(o_, p_, c_, g_, four, step) do { \
    uint32_t m_ = (four); \
    const float half = 32768.5f; \
    const int32_t lo = 32768; \
    float a, d, w, x0 = (p_)[0], x1 = (p_)[1], x2 = (p_)[2], x3 = (p_)[3]; \
    p_ += 4; \
    __asm__ volatile( \
        ".Lmixr%=:\n\t%[m] = %[m] + -1\n\t" PI32_USBR("x0", "x1", "x2", "x3") PI32_USBR("x1", "x2", "x3", "x0") PI32_USBR("x2", "x3", "x0", "x1") \
        PI32_USBR("x3", "x0", "x1", "x2") "if (%[m] != 0) goto .Lmixr%=" \
        : [o] "+r"(o_), [p] "+w"(p_), [c] "+w"(c_), [m] "+r"(m_), [a] "=&r"(a), [d] "=&r"(d), [w] "=&w"(w), \
          [x0] "+w"(x0), [x1] "+w"(x1), [x2] "+w"(x2), [x3] "+w"(x3) \
        : [g] "r"(g_), [half] "r"(half), [lo] "r"(lo), [st] "i"((step) * 2u) : "memory"); \
    } while (0)
#endif
#endif
