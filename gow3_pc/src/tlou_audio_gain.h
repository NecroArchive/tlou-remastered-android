// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline int tlou_audio_percent(const char *value) {
    if (value && (!strcmp(value,"100") || !strcmp(value,"150") ||
                  !strcmp(value,"250") || !strcmp(value,"300"))) return atoi(value);
    return 200;
}

/* Process the existing 512-frame stereo block after mixing, outside the port locks.
 * A single ceiling for L/R preserves panning. No extra frames or buffering.
 * Lower gain immediately for a peak, recover smoothly over subsequent blocks. */
static inline void tlou_audio_output(const int32_t *in, int16_t *out, unsigned frames,
                                     int percent, float *gain) {
    if (percent==100) {
        for(unsigned i=0;i<2*frames;i++)
            out[i]=(int16_t)(in[i]>32767?32767:in[i]<-32768?-32768:in[i]);
        return;
    }
    int64_t peak=0;
    for(unsigned i=0;i<2*frames;i++) {
        int64_t a=in[i];
        if(a<0) a=-a;
        if(a>peak) peak=a;
    }
    float ceiling=percent*0.01f;
    if (peak*ceiling>32000.0f) ceiling=32000.0f/(float)peak;
    const float first=*gain<ceiling?*gain:ceiling;
    const float last=first+0.10f*(ceiling-first);
    for(unsigned i=0;i<frames;i++) {
        const float g=first+(last-first)*((float)(i+1)/frames);
        out[2*i]=(int16_t)(g*in[2*i]);
        out[2*i+1]=(int16_t)(g*in[2*i+1]);
    }
    *gain=last;
}
