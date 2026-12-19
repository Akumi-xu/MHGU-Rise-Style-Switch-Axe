"""Run against the current SA runtime and its generated HUD after a plugin build."""
from pathlib import Path
import sys
from test_power import probe
root=Path(__file__).resolve().parent.parent
run=Path(sys.argv[1]).resolve()
c=(root/'rise_common/runtime.c').read_text('utf8')
h=(run/'gauge.inc').read_text('utf8')
def part(s,a,b):
    i=s.index(a)
    return s[i:s.index(b,i)]
driver='''
#include "rise.h"
#include "forge.h"
#include "../rise_shared_wire/wire_rules.h"
#include "redirection_recovery.h"
void forge_log(int level,const char *msg,...){}
bool sa_airborne(Word a){return false;}
float sa_wind_speed(Word a){return 1.f;}
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
''' + part(c,'enum {','static Word base;') + part(c,'static const RiseWeapon *active;', 'static bool weapon_commands_suppressed') + part(c,'static bool scroll_idle(', 'static Word scroll_actor;') + part(h,'static float hud_wire_fill(', 'static void draw_wirebugs(') + '''
unsigned test(unsigned x){
    Word a=0x40000;
    static const RiseWeapon w={.kind=8};
    ctx.actor=a;active=&w;
    FIELD(uint16_t,a,ACTION_GROUP)=2;
    for(unsigned n=0;n<16;n++){
        FIELD(uint16_t,a,ACTION_NO)=n;
        FIELD(uint8_t,a,DRAWN)=0;
        CHECK(scroll_idle(a)==(n<=5||n==9||n==11||n==12||n==13||n==15));
        FIELD(uint8_t,a,DRAWN)=1;
        CHECK(scroll_idle(a)==(n<=3));
    }
    CHECK(sa_pay(a,4,2,300)&&free_count()==1);
    CHECK(!sa_pay(a,4,2,300)&&free_count()==1);
    CHECK(hud_wire_fill(0)==0&&hud_wire_fill(1)==0&&hud_wire_fill(2)==1);
    tick_pool(a,125.f);
    CHECK(hud_wire_fill(0)==.5f&&hud_wire_fill(1)==0.f);
    CHECK(refund_redirection_bug(book_session.remaining,book_session.duration,3)==1);
    CHECK(book_session.remaining[1]==300.f);
    tick_pool(a,125.f);
    CHECK(free_count()==2&&hud_wire_fill(1)==.5f);
    book_session.wirefall_mask=2;
    FIELD(uint8_t,a,PHYSICS_MODE)=2;
    tick_pool(a,120.f);
    CHECK(free_count()==3);
    return 0;
}
'''
probe(run,driver,'probe_wire_pool',1)
print('ARM field gait, two-bug queue, HUD, refund, ground and air wirefall rates passed')

