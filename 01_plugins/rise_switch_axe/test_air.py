"""Run the live ARM air selectors against the local Slash Axe state tables."""
from pathlib import Path
import sys
from test_power import probe

DRIVER=r"""
#include "rise.h"
#include "ground.inc"
void sa_signal(unsigned e,Word a,unsigned i,float f,const float *p){}
void forge_log(int level,const char *msg,...){}
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
#define COUNT(x) (sizeof(x)/sizeof(*(x)))
static unsigned route(unsigned n,unsigned k,unsigned value,unsigned opt,float f){
    const struct Gate *w=choose_gate(state_by_id(n),(struct Intent){0,k,NEUTRAL},
                                     (struct Gauge){value,0},opt,f);
    return w?w->target:0;
}
static unsigned hint(Word a,unsigned id,float f,unsigned zl,unsigned bugs,struct SaAirGuide *out){
    combat.node=state_by_id(id);
    H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x500)=f;
    *out=(struct SaAirGuide){0};
    return sa_air_guide(a,zl,true,bugs,out);
}
unsigned test(unsigned unused){
    Word a=0x40000;
    EXPECT(COUNT(air_draws)==90&&COUNT(air_touch)==25&&COUNT(air_vectors)==14);
    for(unsigned i=0;i<COUNT(air_draws);i++){
        const struct SaDraw *w=air_draws+i;
        unsigned r=w->cmd==22;
        float start=(float)w->open-w->pre;
        if(start>0)EXPECT(!sa_draw_gate(w->source,r,start-.25f));
        EXPECT(sa_draw_gate(w->source,r,start)==(w->pre?1:2));
        EXPECT(sa_draw_gate(w->source,r,w->open)==2);
        if(w->end)EXPECT(!sa_draw_gate(w->source,r,w->end+.25f));
    }
    EXPECT(!sa_draw_gate(1166,0,3.99f)&&sa_draw_gate(1166,0,4)==1);
    EXPECT(sa_draw_gate(1166,1,6)==2&&sa_draw_gate(1166,0,6)==1);
    EXPECT(!sa_draw_gate(668,0,19.99f)&&sa_draw_gate(668,0,20)==1);
    EXPECT(sa_draw_gate(456,1,39.99f)==1&&sa_draw_gate(456,1,40)==2);
    EXPECT(!sa_draw_gate(470,0,5.99f)&&sa_draw_gate(470,1,6)==2);
    struct Gauge ok={36,0},low={35,0},free={0,1};
    EXPECT(draw_target(SA_DRAW_R,ok)==4178&&draw_target(SA_DRAW_R,low)==4185);
    EXPECT(draw_target(SA_WIRE_R,ok)==4179&&draw_target(SA_WIRE_R,free)==4179);
    EXPECT(draw_target(SA_WIRE_X,low)==4168&&draw_target(SA_HANG_R,low)==4185);
    EXPECT(draw_target(SA_DRAW_X,ok)==4161&&!draw_target(0,ok));
    EXPECT(command(X|A,X)==SA_BOTH&&command(ZL|X,X)==0&&command(X|R,R|X)==SA_R);
    for(unsigned i=0;i<COUNT(air_touch);i++){
        const struct SaTouch *w=air_touch+i;
        EXPECT(flight_id(w->source)&&!flight_id(w->land));
        EXPECT(state_by_id(w->land)->id==w->land);
        EXPECT(touch_gate(w->source,w->source==4185&&w->land==4189?28.25f:w->first)==w);
    }
    EXPECT(!touch_gate(4135,31.99f)&&touch_gate(4135,32)->land==4139);
    EXPECT(touch_gate(4185,28)->land==4187&&touch_gate(4185,29)->start==68);
    EXPECT(touch_gate(4162,0)->close==20&&touch_gate(4174,0)->close==12);
    EXPECT(!touch_gate(4206,21)&&touch_gate(4210,0)->start==80);
    EXPECT(source_vector(553)->up==10.52f&&source_vector(4148)->gravity==-.227f);
    EXPECT(source_vector(4306)->drive==1.f&&source_vector(4372)->up==-22.f);
    EXPECT(ledge_land(529,0,0)==540&&ledge_land(528,1,1)==537);
    EXPECT(ledge_land(553,0,1)==559&&ledge_land(555,1,0)==566);
    EXPECT(ledge_land(4148,0,0)==4153&&ledge_land(4149,1,1)==4156);
    EXPECT(ledge_land(4193,0,1)==4203&&ledge_land(4194,1,0)==4196);
    EXPECT(sa_shape[43]==10&&sa_shape[54]==10&&sa_shape[33]==11&&sa_shape[36]==11&&sa_shape[52]==9);
    EXPECT(sa_shape[31]==8&&sa_shape[23]==9&&sa_shape[25]==6&&sa_shape[15]==6);
    EXPECT(carries_cut(4164,31)&&carries_cut(4163,40)&&!carries_cut(4164,23));
    EXPECT(carries_cut(4176,39)&&carries_cut(4175,23)&&carries_cut(4229,25));
    EXPECT(route(529,SA_R,35,0,0)==4185&&route(529,SA_R,36,0,0)==4184);
    EXPECT(route(553,SA_BOTH,36,0,0)==4206&&route(555,SA_BOTH,35,0,0)==4185);
    EXPECT(route(4148,SA_BOTH,1,0,0)==4205&&!route(4148,SA_BOTH,0,0,0));
    EXPECT(route(4193,SA_R,0,0,0)==4166&&route(4193,SA_X,36,0,0)==4173);
    EXPECT(!route(4072,SA_X,50,0,95.75f)&&route(4072,SA_X,50,0,96)==4066);
    EXPECT(route(4072,SA_X,50,2,80)==4073&&!route(4072,SA_X,50,2,96.25f));
    EXPECT(can_reserve(state_by_id(4206),SA_X,20)&&can_reserve(state_by_id(4208),SA_X,1));
    EXPECT(!route(4232,SA_X,50,0,39.75f)&&route(4232,SA_X,50,0,40)==4231);
    EXPECT(route(4239,SA_X,3,0,40)==4161&&route(4233,SA_X,30,0,0)==4231);
    EXPECT(!wire_gate(529,WYVERN,20)&&!wire_gate(4148,WYVERN,20));
    EXPECT(wire_gate(4193,WYVERN,0)->mask==32&&!wire_gate(4193,GAMBIT,0));
    EXPECT(wire_gate(4135,WYVERN,18)->mask==32&&wire_gate(4136,WYVERN,0)->mask==32);
    EXPECT(route(4164,SA_BOOK,40,0,16)==2946&&!route(4164,SA_BOOK,40,0,15.75f));
    EXPECT(route(4176,SA_BOOK,40,0,10)==4474&&!route(4176,SA_BOOK,40,0,9.75f));
    EXPECT(route(4229,SA_BOOK,40,0,40)==4474&&!route(4229,SA_BOOK,40,0,39.75f));
    EXPECT(!route(4474,SA_X,40,0,49.75f)&&route(4474,SA_X,40,0,50)==4042);
    EXPECT(!route(2947,SA_R,40,0,44.75f)&&route(2947,SA_R,40,0,45)==4044);
    EXPECT(!route(2947,SA_SHEATHE,40,0,59.75f));
    EXPECT(choose_gate(state_by_id(2947),(struct Intent){0,SA_SHEATHE,NEUTRAL},ok,0,60)->cmd==23);
    combat.actor=a;
    H(a,0x2506)=combat.group=16;H(a,0x250a)=combat.action=2;
    combat.node=state_by_id(4231);
    H(a,0x4b4)=0x500+live_slot(combat.node);
    H(a,0xfec)=32768;
    F(a,0x1c)=1.f;
    F(a,0x44)=1064.f;
    flight_vector(a,4306);
    F(a,0x1014)=-62.f;
    remember_flight(a);
    F(a,0x44)=1060.f;F(a,0x10f0)=990.f;
    F(a,0x1024)=F(a,0x1014)=0.f;
    EXPECT(sa_keep_terrain(a)&&F(a,0x44)==1001.f&&F(a,0x1014)==-64.f&&F(a,0x1024)==-2.f);
    remember_flight(a);F(a,0x10f0)=957.f;
    F(a,0x1024)=F(a,0x1014)=0.f;
    EXPECT(sa_keep_terrain(a)&&F(a,0x44)==957.f&&!BYTE(a,0x2505));
    combat.node=state_by_id(4229);H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x44)=125.f;F(a,0x10f0)=4.f;
    EXPECT(!sa_keep_terrain(a));
    F(a,0x44)=124.f;EXPECT(sa_keep_terrain(a)&&F(a,0x44)==4.f);
    F(a,0x44)=34.f;EXPECT(!sa_keep_terrain(a));
    combat.node=state_by_id(4081);H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x44)=64.f;EXPECT(!sa_keep_terrain(a));
    static const unsigned morph[]={4080,4109,4110,4112,4113,4114,4115,4326,4410,4412,4442,4218,4219,4221,4222,4450,4451,4453,4454};
    for(unsigned i=0;i<sizeof morph/sizeof *morph;i++){
        combat.node=state_by_id(morph[i]);H(a,0x4b4)=0x500+live_slot(combat.node);
        F(a,0x44)=125.f;EXPECT(!sa_keep_terrain(a));
        BYTE(a,0x2505)=2;F(a,0x44)=64.f;U(a,0x332c)=25;
        EXPECT(sa_keep_terrain(a)&&F(a,0x44)==4.f&&!BYTE(a,0x2505)&&U(a,0x332c)==25);
    }
    combat.node=state_by_id(4081);H(a,0x4b4)=0x500+live_slot(combat.node);
    power_state.owner=a;
    BYTE(a,0x3025)=1;
    H(a,0x3054)=13;
    remember_hit(a,0,23,4174);
    H(a,0x3054)=14;
    close_flight_hit(a);
    EXPECT(BYTE(a,0x3025)==1);
    H(a,0x3054)=13;
    close_flight_hit(a);
    EXPECT(!BYTE(a,0x3025)&&!power_state.hit[0].live);
    struct SaAirGuide h;
    combat.options=1u<<10;
    U(a,0x332c)=70;
    EXPECT(hint(a,529,5,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[0]&&h.ready[1]&&h.ready[2]);
    EXPECT(hint(a,4162,5,0,1,&h)==SA_GUIDE_COMMANDS&&!h.ready[0]&&h.keys[2]);
    EXPECT(hint(a,4164,15.99f,0,1,&h)==SA_GUIDE_COMMANDS&&!h.ready[0]);
    EXPECT(hint(a,4164,16,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[0]&&h.ready[2]);
    U(a,0x332c)=35;
    EXPECT(hint(a,4164,16,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[0]&&!h.ready[2]);
    EXPECT(hint(a,4164,36,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[2]);
    EXPECT(hint(a,4176,10,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[0]&&h.ready[2]);
    EXPECT(hint(a,4177,74,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[0]&&!h.keys[1]&&h.ready[2]);
    EXPECT(hint(a,4232,39,1,1,&h)==SA_GUIDE_COMMANDS&&!h.ready[1]&&h.keys[1]&&!h.keys[0]);
    EXPECT(hint(a,4232,40,1,1,&h)==SA_GUIDE_COMMANDS&&h.ready[1]);
    EXPECT(hint(a,4208,1,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[1]);
    EXPECT(hint(a,4132,0,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[1]&&!h.keys[2]);
    EXPECT(hint(a,4133,179,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[1]&&h.ready[2]);
    EXPECT(hint(a,4133,180,0,1,&h)==SA_GUIDE_COMMANDS&&!h.ready[1]&&!h.ready[2]);
    EXPECT(hint(a,4133,20,1,3,&h)==SA_GUIDE_WIRE&&!h.ready[0]&&!h.ready[1]&&!h.ready[2]);
    EXPECT(hint(a,4134,8,0,0,&h)==SA_GUIDE_COMMANDS&&!h.ready[1]&&h.keys[1]);
    EXPECT(hint(a,4134,8,0,1,&h)==SA_GUIDE_COMMANDS&&h.ready[1]);
    EXPECT(hint(a,4193,8,1,1,&h)==SA_GUIDE_WIRE&&h.ready[0]&&!h.ready[1]&&!h.ready[2]);
    EXPECT(hint(a,4148,8,1,1,&h)==SA_GUIDE_WIRE&&!h.ready[0]);
    BYTE(a,0x2505)=0;
    EXPECT(hint(a,4229,39,1,1,&h)==SA_GUIDE_WIRE&&!h.ready[1]);
    EXPECT(hint(a,4229,40,1,1,&h)==SA_GUIDE_WIRE&&h.ready[1]&&!h.ready[0]);
    EXPECT(hint(a,4081,40,0,1,&h)==SA_GUIDE_BASE);
    /* A native jump retry may be suppressed only with a valid local
     * weapon bank and an undrawn hunter in a supported aerial action. */
    base=0x20000;
    equip_next=(Call)(uintptr_t)1;
    H(a,0x2506)=4;H(a,0x250a)=0;
    BYTE(a,0x2505)=2;BYTE(a,0x2749)=0;
    EXPECT(!sa_draw_owned(a));
    U(a,0xf18)=0x60000;
    combat.bank=U(0x60000,0x64)=0x65000;
    combat.valid=1;
    EXPECT(!sa_draw_owned(a)); /* no placement hook yet */
    placement_next=(Call)(uintptr_t)1;
    EXPECT(sa_draw_owned(a));
    H(a,0x250a)=1;EXPECT(sa_draw_owned(a));
    H(a,0x250a)=14;EXPECT(sa_draw_owned(a));
    H(a,0x250a)=2;EXPECT(!sa_draw_owned(a));
    H(a,0x250a)=0;BYTE(a,0x2749)=1;EXPECT(!sa_draw_owned(a));
    BYTE(a,0x2749)=0;BYTE(a,0x2505)=0;EXPECT(!sa_draw_owned(a));
    BYTE(a,0x2505)=2;H(a,0x2506)=16;EXPECT(!sa_draw_owned(a));
    return 0;
}
"""
if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),DRIVER,'probe_air',1)
    print('ARM air: 90 draw windows, 25 touchdown links, 14 motion vectors, forms, morph/reload, discharge, Wyvern, landing swap, contextual hints, slope and native draw ownership passed')


