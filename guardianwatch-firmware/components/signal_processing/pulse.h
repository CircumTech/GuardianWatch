#pragma once
#include <stdint.h>
#include <math.h>

/* Engineering estimate at 50 samples/sec. One contiguous window, oldest
 * sample at head. Reject clipping, weak modulation and inconsistent spacing.
 * A zero return represents no estimate. This is not a rhythm classifier. */
static inline float gw_pulse(const uint32_t *ir, int head)
{
    float mean = 0;
    for (int i=0; i<256; ++i) {
        if (ir[i]<=100 || ir[i]>=260000) return 0;
        mean += ir[i];
    }
    mean /= 256;
    float energy=0;
    for (int i=0; i<256; ++i) {
        float d = ir[i]-mean;
        energy += d*d;
    }
    const float rms=sqrtf(energy/256);
    if (rms < mean*0.001f) return 0;
    int gaps[20], count=0, last=-1;
    int armed=1;
    for (int i=2; i<254; ++i) {
        int j=head+i;
        float smooth=(ir[(j-2)&255]+2*ir[(j-1)&255]+3*ir[j&255]+
                      2*ir[(j+1)&255]+ir[(j+2)&255])/9.0f - mean;
        if (smooth < -0.25f*rms) armed=1;
        if (!armed || smooth<0.5f*rms) continue;
        armed=0;
        if (last>=0) {
            int delta=i-last;
            if (delta<14 || delta>100 || count>=20) return 0;
            int k=count++;
            while (k>0 && gaps[k-1]>delta) {
                gaps[k]=gaps[k-1];
                --k;
            }
            gaps[k]=delta;
        }
        last=i;
    }
    if (count<2) return 0;
    float median=(gaps[count/2]+gaps[(count-1)/2])/2.0f;
    if (gaps[0]<0.8f*median || gaps[count-1]>1.2f*median) return 0;
    return 3000.0f/median;
}
