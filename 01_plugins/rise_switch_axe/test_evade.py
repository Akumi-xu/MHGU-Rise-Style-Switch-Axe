"""Exercise the live directional, mobility and timer selectors on ARM."""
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
static const struct Gate *gate(unsigned id,unsigned k,unsigned dir,float f,unsigned value){
    return choose_gate(state_by_id(id),(struct Intent){0,k,dir},(struct Gauge){value,0},0,f);
}
static unsigned route(unsigned id,unsigned k,unsigned dir,float f,unsigned value){
    const struct Gate *g=gate(id,k,dir,f,value);
    return g?g->neutral&&!dir?g->neutral:g->target:0;
}
static unsigned hint(Word a,unsigned id,float f,unsigned zl,struct SaAirGuide *out){
    combat.node=state_by_id(id);
    H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x500)=f;
    *out=(struct SaAirGuide){0};
    return sa_air_guide(a,zl,true,3,out);
}
unsigned test(unsigned unused){
    static const unsigned directions[][5]={{241,240,238,239,243},{3996,3994,3993,3995,4004},
                                    {2936,2937,2940,2938,2939},{4469,4476,4478,4477,4479}};
    static const int angle[]={0,8191,-8191,8192,-8192,16384,-16384,24575,-24575,24576,-24576,-32768};
    static const unsigned which[]={1,1,1,2,3,2,3,2,3,4,4,4};
    EXPECT(COUNT(escape_nodes)==17&&COUNT(escape_routes)==4&&COUNT(escape_turns)==17);
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<COUNT(angle);j++){
        const struct Escape *e=escape_target(directions[i][0],angle[j]);
        EXPECT(e&&e->id==directions[i][which[j]]);
        EXPECT(e->inv==(i<2?7.9f:28.f));
        EXPECT(evade_invulnerability(e,12)==e->inv&&evade_invulnerability(e,6)==6.f);
        EXPECT(evade_invulnerability(e,20)==e->inv+8.f&&evade_invulnerability(e,24)==e->inv+12.f);
        EXPECT(escape_target(240,angle[j])->id==240&&escape_target(4013,angle[j])->id==4013);
    }
    EXPECT(!escape_target(42,0));
    EXPECT(!can_evade(0)&&!can_evade(44)&&!can_evade(149.99f)&&can_evade(150)&&can_evade(600));
    EXPECT(step_start(false,7281,0)==1887&&step_start(false,7282,0)==1891);
    EXPECT(step_start(false,-7282,0)==1890&&step_start(true,8192,0)==4318);
    EXPECT(step_start(true,8193,0)==4320&&step_start(true,-8193,0)==4321);
    EXPECT(step_start(true,24577,0)==4323&&step_start(true,-24577,1)==4322);
    EXPECT(turned_heading(turn_for(186),32768,40)==49152);
    EXPECT(turned_heading(turn_for(187),32768,40)==16384);
    EXPECT(turned_heading(turn_for(189),32768,105)==49152);
    EXPECT(turned_heading(turn_for(190),32768,105)==16384);
    EXPECT(turned_heading(turn_for(344),32768,40)==0);
    EXPECT(turned_heading(turn_for(346),32768,40)==0);
    EXPECT(turned_heading(turn_for(344),32768,16)!=turned_heading(turn_for(346),32768,16));
    EXPECT(turned_heading(turn_for(15),32768,40)==0);
    EXPECT(turned_heading(turn_for(6),32768,24)==49152);
    EXPECT(turned_heading(turn_for(7),32768,24)==16384);
    EXPECT(turned_heading(turn_for(18),32768,60)==16384);
    EXPECT(turned_heading(turn_for(21),32768,60)==0);
    EXPECT(!walk_gate(240,37.75f,true)&&walk_gate(240,38,true)->back==293);
    EXPECT(walk_gate(240,38,true)->front==291&&!walk_gate(240,38,false));
    EXPECT(!walk_gate(291,14.75f,false)&&walk_gate(291,15,false)->front==1884);
    EXPECT(!walk_gate(293,25.75f,false)&&walk_gate(293,26,false)->front==1884);
    EXPECT(walk_gate(293,38,true)->start==8&&walk_gate(291,38,true)->start==2);
    EXPECT(!walk_gate(4323,13.75f,true)&&walk_gate(4323,14,true)->start==30);
    EXPECT(walk_gate(797,7,false)->front==1884&&walk_gate(4249,45,false)->front==4315);
    EXPECT(walk_gate(1884,0,true)&&walk_gate(4315,0,true));
    EXPECT(!walk_gate(1884,0,false)&&!walk_gate(4315,0,false));
    EXPECT(!walk_gate(238,41.75f,true)&&walk_gate(238,42,true));
    EXPECT(!walk_gate(243,80.75f,true)&&walk_gate(243,81,true));
    EXPECT(!walk_gate(4013,65.75f,true)&&walk_gate(4013,66,true));
    EXPECT(route(4081,24,SIDE,60,80)==241&&route(4042,24,BACK,42,80)==3996);
    EXPECT(route(531,24,SIDE,0,80)==240&&route(4151,24,BACK,0,80)==4013);
    EXPECT(route(3994,24,0,20,80)==4013&&!route(3994,24,0,19.75f,80));
    EXPECT(!route(4004,24,BACK,25.75f,80)&&route(4004,24,BACK,26,80)==4013);
    EXPECT(!route(4013,24,0,49.75f,80)&&route(4013,24,0,50,80)==4013);
    EXPECT(!route(3994,23,0,36,80)&&!route(4013,23,0,55.75f,80));
    EXPECT(gate(4013,23,0,56,80)->cmd==23&&!gate(291,23,0,0,80)->target);
    EXPECT(route(238,8,FORWARD,20,36)==4046&&route(239,8,0,20,36)==299);
    EXPECT(route(238,8,FORWARD,20,35)==3985&&route(243,8,0,50,35)==3985);
    EXPECT(!route(240,8,0,35.75f,35)&&route(240,8,0,36,35)==3985);
    EXPECT(route(4004,8,0,20,0)==4110&&!route(4004,2,0,20,0));
    EXPECT(gate(240,1,0,30,80)->start==10&&gate(3993,2,FORWARD,20,80)->start==10);
    EXPECT(route(4013,4,0,18,80)==4065&&route(291,2,0,16,80)==4085);
    EXPECT(route(291,2,0,17,80)==4081&&route(291,2,FORWARD,17,80)==4085);
    EXPECT(route(291,1,0,16,80)==4103&&route(291,1,0,17,80)==4098);
    EXPECT(route(2937,8,0,70,80)==4055&&route(2937,8,0,70.25f,80)==4045);
    EXPECT(route(2939,8,0,89.75f,80)==4045&&route(2939,8,0,90,80)==4055);
    EXPECT(command(B,0)==0&&command(B,B)==SA_DODGE&&!command(L|B,B)&&!command(ZL|B,B));
    Word a=0x40000;
    combat.actor=a;combat.action=H(a,0x250a)=6;combat.group=H(a,0x2506)=1;
    combat.alias=5;
    U(a,0x332c)=80;
    struct SaAirGuide out;
    EXPECT(hint(a,238,19.75f,0,&out)==SA_GUIDE_COMMANDS&&!out.ready[2]&&out.names[2]);
    EXPECT(hint(a,238,20,0,&out)==SA_GUIDE_COMMANDS&&out.ready[2]&&out.ready[0]&&out.ready[1]);
    EXPECT(hint(a,240,30,0,&out)==SA_GUIDE_COMMANDS&&out.ready[0]&&out.ready[2]);
    U(a,0x332c)=35;
    EXPECT(hint(a,240,30,0,&out)==SA_GUIDE_COMMANDS&&!out.ready[2]&&out.names[2]);
    EXPECT(hint(a,240,36,0,&out)==SA_GUIDE_COMMANDS&&out.ready[2]);
    EXPECT(hint(a,3993,20,1,&out)==SA_GUIDE_WIRE&&out.ready[1]);
    EXPECT(hint(a,4477,20,1,&out)==SA_GUIDE_WIRE&&!out.ready[1]);
    F(a,0x13e0)=150.f;
    EXPECT(hint(a,2947,35.75f,0,&out)==SA_GUIDE_COMMANDS&&!out.ready[1]&&out.keys[1][0]=='B');
    EXPECT(hint(a,2946,36,0,&out)==SA_GUIDE_COMMANDS&&out.ready[1]);
    EXPECT(hint(a,4475,36,0,&out)==SA_GUIDE_COMMANDS&&out.ready[1]&&out.keys[1][0]=='B');
    EXPECT(hint(a,4474,56,0,&out)==SA_GUIDE_COMMANDS&&out.ready[1]);
    F(a,0x13e0)=149.f;
    EXPECT(hint(a,4474,56,0,&out)==SA_GUIDE_COMMANDS&&!out.ready[1]);
    EXPECT(owns_ground(a)); H(a,0x2506)=64;EXPECT(!owns_ground(a));
    H(a,0x2506)=1;H(a,0x4b4)=28;EXPECT(!owns_ground(a));
    return 0;
}
"""
if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),DRIVER,'probe_evade',1)
    print('ARM evasion: 17 evades, 48 sector samples, skill timers, movement, morph, swap, inputs and contextual hints passed')
