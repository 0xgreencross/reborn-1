/* SPDX-License-Identifier: GPL-3.0-only */
/* What an insert (stereo) and a send slot's effect cost, in quarters of a percent of one core's time: how
 * engine.c shares them over the two cores. They change nothing in the sound. The inserts': the clocks of the
 * chip's own instructions, over 154 random songs, seven in ten below it (2026-12-31), times the 1.22 measured on the FM-1 (its flash and RAM have to be waited for).
 * PUMP and AUTOFILT 4 more: together they took 8 more than that in the FM-1's timelines (measure-58511cf), from the flash. */
static const uint8_t FX_INS_COST[FXI_NMODELS] = {0, 21, 15, 15, 15, 17, 20, 12, 17, 18, 11, 9, 23, 19, 11, 7, 16,
    22, 17, 16, 17, 14, 16, 18, 10, 10, 21, 25, 24, 20, 11, 5, 11};
static const uint8_t FX_INS_MONO[FXI_NMODELS] = {0, 7, 7, 14, 12, 13, 16, 5, 16, 13, 5, 5, 10, 10, 6, 4, 8,
    11, 8, 13, 9, 7, 10, 11, 5, 5, 12, 14, 13, 17, 6, 4, 10};      /* a 303's */
static const uint8_t FX_SLOT_COST[FXS_NMODELS] = {0, 26, 30, 19, 19, 26, 20, 23, 15};
