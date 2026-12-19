"""Exercise the ARM timing and silence policy with only the GU output stubbed."""
from pathlib import Path
from test_power import probe
import sys
p=Path(__file__).with_name('hunter_voice.inc')
code=p.read_text('utf8')
begin=code.index('    typedef void (*Speak)')
end=code.index('    effort.gap=',begin)
driver=r'''
#include <stdint.h>
#include <stdbool.h>
typedef uint32_t Word;
#define FIELD(T,a,o) (*(volatile T*)((a)+(o)))
#define forge_log(...)
#define EXPECT(c) do{if(!(c))return __LINE__;}while(0)
static unsigned hits,ids[4];
static const Word base=0x80000u-0x1896f5cu;
'''+code[:begin]+'''    ++hits;++ids[id];
'''+code[end:]+r'''
unsigned test(unsigned rate){
    Word a=0x60000,bank=0x70000;
    FIELD(Word,a,0x1290)=bank;
    FIELD(uint16_t,a,0x13d6)=100;
    FIELD(Word,base,0x1896f5c)=0x1234;
    FIELD(Word,bank,0)=base+0x1794210;
    FIELD(uint8_t,bank,0x50)=1;
    FIELD(Word,bank,0x68)=4;
    float step=rate==0?2.f:rate==1?1.f:.5f;
    for(float t=0;t<160;t+=step){
        effort_motion(a,157,t,t+step);
        effort_motion(a,157,t,t+step);
        effort_motion(a,157,t+step,t+step);
    }
    EXPECT(hits==1);
    effort_tick(95);effort_play(a,0,0,8,0);EXPECT(hits==1);
    effort_tick(205);
    effort_play(a,0,1,8,0);EXPECT(hits==2);
    effort_tick(78);effort_play(a,0,1,8,0);EXPECT(hits==2);
    effort_play(a,0,1,0,8);EXPECT(hits==3);
    effort_tick(162);effort_play(a,0,1,8,0);EXPECT(hits==4);
    effort_tick(300);
    effort.consumed=false;
    effort_motion(a,111,38,65);
    for(unsigned i=0;i<100;i++){
        effort_motion(a,106,0,80);effort_motion(a,117,0,55);
        effort_motion(a,118,0,55);effort_motion(a,145,0,155);
        effort_motion(a,181,0,70);effort_motion(a,182,0,100);
    }
    EXPECT(hits==4);
    for(unsigned i=0;i<256;i++){
        effort_tick(300);
        effort.consumed=false;
        effort_motion(a,102,35,37);
    }
    EXPECT(hits>40&&hits<95&&ids[0]>10&&ids[1]>10);
    unsigned n=hits;
    effort_tick(300);FIELD(uint16_t,a,0x13d6)=0;
    effort_play(a,0,0,8,0);EXPECT(hits==n);
    FIELD(uint16_t,a,0x13d6)=100;
    FIELD(Word,a,0x1290)=0;
    effort_play(a,0,0,8,0);EXPECT(hits==n);
    return 0;
}
'''
if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),driver,'probe_voice',3)
    print('ARM voice timing, silence, cooldowns and guards passed at 30/60/120 Hz')
