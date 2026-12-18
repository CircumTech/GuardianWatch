#include "../components/signal_processing/pulse.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint32_t samples[256];
    for (int bpm=45; bpm<=180; bpm+=15) {
        for (int head=0; head<256; ++head) {
            for(int i=0;i<256;i++)
                samples[(head+i)&255]=(uint32_t)(50000+2000*sin(i*6.283185307*bpm/3000));
            assert(fabsf(gw_pulse(samples,head)-bpm)<6);
        }
    }
    samples[100]=262143;
    assert(!gw_pulse(samples,0));
    for (int i=0;i<256;i++) samples[i]=50000;
    assert(!gw_pulse(samples,0));
    puts("Synthetic pulse checks passed");
}
