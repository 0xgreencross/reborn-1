/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SPECFFT_H
#define SPECFFT_H
#include <stdint.h>
#define SPECFFT_N 8192
#define SPECFFT_WORK SPECFFT_N                     /* floats */
void specfft(void *work, const int16_t *h, uint32_t w);
#endif
