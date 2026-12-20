"""Exercise the live chord resolver with GU pad snapshots on ARM."""
from pathlib import Path
import sys
from test_power import probe
common=Path(__file__).resolve().parent.parent/'rise_common'
runtime=(common/'runtime.c').read_text('utf8')
dispatch=(common/'dispatch.inc').read_text('utf8')
def part(src,start,end):
    i=src.index(start)
    return src[i:src.index(end,i)]
driver='''
#include "rise.h"
#include "forge.h"
#include "../rise_shared_wire/wire_rules.h"
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
''' + part(runtime,'enum {','static Word base;') + part(runtime,'static bool scroll_idle(', 'static Word scroll_actor;') + '''
static RiseContext ctx;
static unsigned casts,swaps,promoted,age;
enum { pad=0x50000,a=0x40000,DASH_AIM=10,DASH_LOW=11,DASH_HIGH=12 };
static Word gameplay_pad(void){return pad;}
static bool try_wirefall(Word actor){return false;}
static void swap_scroll(Word actor){swaps++;}
static void queue_wiredash_input(Word actor,unsigned key){casts+=10;}
static unsigned free_count(void){return 3;}
static bool dash_bound(Word actor){return false;}
static bool scroll_bound(Word actor){return false;}
void sa_capture_wire(Word actor,unsigned key,unsigned bugs,struct SaWirePress *p){
    unsigned n=FIELD(uint16_t,actor,ACTION_GROUP);
    *p=(struct SaWirePress){240,0,0,true,n==1&&FIELD(uint16_t,actor,ACTION_NO)==6,FIELD(float,actor,MAIN_FRAME)};
}
bool sa_request(const RiseContext *c,unsigned key,float elapsed,const struct SaWirePress *p){
    casts+=key+1;age=p->reserved?p->frame:elapsed;return true;
}
bool sa_promote_wire(const RiseContext *c,unsigned key,unsigned before){
    promoted+=key+1;return true;
}
''' + part(dispatch,'static struct RiseWireRequest recovery;', 'static Word allow_action(') + '''
static void tick(unsigned held,unsigned pressed){
    FIELD(Word,pad,PAD_HELD)=held;FIELD(Word,pad,PAD_PRESSED)=pressed;update_keys(a);
}
unsigned test(unsigned unused){
    ctx.step=1.f;ctx.actor=a;
    FIELD(uint16_t,a,ACTION_GROUP)=1;FIELD(uint8_t,a,DRAWN)=1;
    for(unsigned d=1;d<=5;d++){
        clear_keys();promoted=0;tick(0,0);tick(PAD_X,PAD_X);
        for(unsigned j=1;j<d;j++)tick(PAD_X,0);
        tick(PAD_X|PAD_ZL,PAD_ZL);
        for(unsigned j=0;j<6;j++)tick(PAD_X|PAD_ZL,0);
        CHECK(promoted==(d<=4)&&!casts);
    }
    tick(0,0);tick(PAD_ZL|PAD_A,PAD_ZL|PAD_A);tick(0,0);
    CHECK(casts==2&&age==1);
    tick(PAD_ZL|PAD_X,PAD_X);tick(PAD_ZL|PAD_X|PAD_A,PAD_A);
    CHECK(swaps==1&&casts==2);
    tick(0,0);tick(PAD_A,PAD_A);tick(0,0);tick(PAD_ZL,PAD_ZL);
    CHECK(!pending.face&&!promoted);
    tick(PAD_ZL|PAD_X,PAD_X);FIELD(uint8_t,a,DRAWN)=0;tick(PAD_ZL,0);
    CHECK(!pending.face&&casts==2);
    FIELD(uint8_t,a,DRAWN)=1;FIELD(uint16_t,a,ACTION_NO)=6;
    clear_keys();tick(0,0);
    FIELD(float,a,MAIN_FRAME)=35;tick(PAD_X,PAD_X);
    FIELD(float,a,MAIN_FRAME)=38;ctx.step=3.f;tick(PAD_X|PAD_ZL,PAD_ZL);
    CHECK(sa_chord_waiting(240)&&!sa_chord_waiting(4013));
    ctx.step=1.f;tick(PAD_X|PAD_ZL,0);
    CHECK(age==35&&casts==3&&!promoted&&!sa_chord_waiting(240));
    FIELD(uint16_t,a,ACTION_NO)=9;tick(0,0);tick(PAD_A,PAD_A);tick(PAD_A|PAD_ZL,PAD_ZL);
    CHECK(!pending.face&&casts==3);
    return 0;
}
'''
probe(Path(sys.argv[1]).resolve(),driver,'probe_chord',1)
print('ARM chord: late ZL 1-4, stale 5, tap age, swap, release, sheath, roll reservation and invalid link passed')
