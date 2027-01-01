#include <stdio.h>
#include <stdint.h>
#include "fastmath.h"
static void cell(float *c, float y0, float y1, float d0, float d1, float inv){c[0]=y0;c[1]=d0*inv;c[2]=(3.0f*(y1-y0)-2.0f*d0-d1)*inv*inv;c[3]=(2.0f*(y0-y1)+d0+d1)*inv*inv*inv;}
int main(void){int i;puts("/* SPDX-License-Identifier: GPL-3.0-only */\n/* Made by tools/curve_th.c: curve.h's ce_th, tanh in cells of 1/16 up to 8 (value and slope right at every end), then flat */\nconst float ce_th[CE_TN + 1][4] = {");
for(i=0;i<128;i++){float c[4];const float a=fm_tanhf((float)i*0.0625f),b=fm_tanhf((float)(i+1)*0.0625f);cell(c,a,b,0.0625f*(1.0f-a*a),0.0625f*(1.0f-b*b),1.0f);printf("    {%af, %af, %af, %af},\n",c[0],c[1],c[2],c[3]);}
puts("    {1.0f, 0.0f, 0.0f, 0.0f},\n};");return 0;}
