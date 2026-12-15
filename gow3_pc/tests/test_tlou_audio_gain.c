#include "../src/tlou_audio_gain.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    int32_t in[1024]={0};
    int16_t out[1024];
    assert(tlou_audio_percent(NULL)==200 && tlou_audio_percent("bad")==200);
    for(int pct=100;pct<=300;pct+=50) {
        float gain=pct*0.01f;
        in[0]=4000;in[1]=-2000;
        tlou_audio_output(in,out,512,pct,&gain);
        assert(out[0]==40*pct && out[1]==-20*pct);
        in[0]=64000;in[1]=-32000;
        tlou_audio_output(in,out,512,pct,&gain);
        assert(out[0]==(pct==100?32767:32000) && out[1]==(pct==100?-32000:-16000));
        in[0]=INT32_MIN;in[1]=INT32_MAX;
        tlou_audio_output(in,out,512,pct,&gain);
        assert(out[0]<0 && out[1]>0);
        in[0]=in[1]=0;
        for(int i=0;i<120;i++) {
            float prev=gain;
            tlou_audio_output(in,out,512,pct,&gain);
            assert(gain>=prev && gain<=pct*0.01f);
            assert(out[0]==0 && out[1]==0);
        }
        assert(gain>pct*0.0099f);
    }
    puts("Stereo gain: original path, five levels, channel balance, peaks and recovery passed");
}
