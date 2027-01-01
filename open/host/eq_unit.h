/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* the chip's filter unit as an FM-1's calculates (measure-03270d7): some 35 bits inside, rounded once at the end; 53 here. A sample in some 60 may
 * differ from the unit's by its last bit */
int plat_eq_start(const void *job)
{
    const mx_eqjob_t *j = (const mx_eqjob_t *)job;
    int s, k, i;
#ifdef X0X_HOST_NO_EQ
    return 0;                                            /* (an FM-1 whose unit gave up: the cores' own loops) */
#endif
    for (s = 0; s < j->sides; s++) {
        double c[4][5], z1[4], z2[4];
        float *x = j->x[s];
        for (k = 0; k < j->nq; k++) {
            const mx_bq_t *q = j->q[k];
            c[k][0] = q->b0;
            c[k][1] = q->b1 / q->b0;
            c[k][2] = q->b2 / q->b0;
            c[k][3] = q->a1;
            c[k][4] = q->a2;
            z1[k] = j->z[s][k]->z1;
            z2[k] = j->z[s][k]->z2;
        }
        for (i = 0; i < j->n; i++) {
            double v = x[i];
            for (k = 0; k < j->nq; k++) {
                const double w = c[k][0] * v, y = w + z1[k];
                z1[k] = c[k][1] * w - c[k][3] * y + z2[k];
                z2[k] = c[k][2] * w - c[k][4] * y;
                v = y;
            }
            x[i] = (float)v;
        }
        for (k = 0; k < j->nq; k++) {
            j->z[s][k]->z1 = (float)z1[k];
            j->z[s][k]->z2 = (float)z2[k];
        }
    }
    if (j->say)
        plat_cpu2_say(j->say, j->v);
    return 1;
}
