"""ARM checks of live guard packet decisions and Silkbind dispatch gates."""
from pathlib import Path
import sys
from test_power import probe

DRIVER=r"""
#include "rise.h"
#include "ground.inc"
void forge_log(int level,const char *msg,...){(void)level;(void)msg;}
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
static Word hp(Word a,Word value,Word c,Word d){return 0u-value;}
static Word packet(Word a,Word b,Word c,Word d){
    (void)b;(void)c;(void)d;
    if(attached_node(combat.node->id)){
        if(armor_actor)return 999;
        return sa_guard_hp(a,(Word)-25,0,1);
    }
    return !BYTE(a,0x31e0)?0:armor_actor==a?100-reduction:100;
}
static unsigned check(unsigned id,float f,int angle){
    Word a=0x40000;
    reset_wire();
    combat.actor=a;
    combat.node=state_by_id(id);
    H(a,0x2506)=combat.group=16;
    H(a,0x4b4)=0x500+motions[combat.node->mid].slot;
    BYTE(a,0x31e0)=1;
    H(a,0x3218)=angle;
    F(a,0x500)=f;
    damage_orig=packet;
    hp_orig=hp;
    return sa_damage(a,0,0,0);
}
unsigned test(unsigned unused){
    (void)unused;
    EXPECT(sa_art_id(0,0,0)==GAMBIT&&sa_art_id(0,0,1)==CHARGER);
    EXPECT(sa_art_id(0,1,0)==WIRE_STEP&&sa_art_id(0,1,1)==COUNTER);
    EXPECT(arts[COUNTER].cost==2&&arts[COUNTER].cooldown==300);
    EXPECT(arts[WYVERN_AIR].cooldown==800&&arts[WYVERN].cooldown==1000);
    EXPECT(sizeof sa_edges/sizeof *sa_edges==431);
    for(unsigned i=0;i<sizeof sa_edges/sizeof *sa_edges;i++){
        const struct SaArtEdge *w=sa_edges+i;
        for(unsigned id=0;id<5;id++){
            if(!(w->mask&(1u<<id))&&!(id==WYVERN&&w->mask==32))continue;
            float begin=(float)w->open-w->pre;
            EXPECT(wire_gate(w->source,id,w->open)==w);
            EXPECT(wire_gate(w->source,id,begin));
            EXPECT(!wire_gate(w->source,id,begin-1));
            if(w->end){
                EXPECT(wire_gate(w->source,id,w->end)==w);
                EXPECT(wire_gate(w->source,id,w->end+1)!=w);
            }
        }
    }
    EXPECT(wire_gate(4090,WYVERN,8)->open==12);
    EXPECT(wire_gate(4090,WYVERN,13)->open==54);
    EXPECT(!wire_gate(4134,GAMBIT,10)&&wire_gate(4134,WYVERN,10)->mask==32);
    EXPECT(!wire_gate(4464,CHARGER,0));
    const struct SaWirePress jump={4193,16384,SIDE,false,false,0},recoil={4141,0,NEUTRAL,false,false,0};
    const struct SaWirePress axe={553,0,NEUTRAL,false,false,0},idle={0};
    struct SaWirePress roll={240,16384,SIDE,true,true,30};
    EXPECT(accepts_wire_press(&roll,WIRE_STEP,wire_gate(240,WIRE_STEP,40)));
    EXPECT(!accepts_wire_press(&roll,WYVERN,wire_gate(4194,WYVERN,0)));
    roll.frame=29;
    EXPECT(!accepts_wire_press(&roll,WIRE_STEP,wire_gate(291,WIRE_STEP,0)));
    EXPECT(accepts_wire_press(&jump,WYVERN,wire_gate(4194,WYVERN,0)));
    EXPECT(accepts_wire_press(&recoil,WYVERN,wire_gate(4135,WYVERN,0)));
    EXPECT(!accepts_wire_press(&recoil,WYVERN,wire_gate(4164,WYVERN,36)));
    EXPECT(!accepts_wire_press(&axe,WYVERN,wire_gate(4193,WYVERN,0)));
    EXPECT(!accepts_wire_press(&idle,WYVERN,wire_gate(4134,WYVERN,0)));
    EXPECT(accepts_wire_press(&idle,WYVERN,wire_gate(4164,WYVERN,36)));
    EXPECT(check(4221,179,0)==70&&check(4222,180,0)==100);
    EXPECT(wire_step_node(false,16384)==4451&&wire_step_node(false,-16384)==4450);
    EXPECT(wire_step_node(true,16384)==4453&&wire_step_node(true,-16384)==4454);
    EXPECT(wire_step_node(true,0)==4454&&wire_step_node(false,-32768)==4450);
    EXPECT(wire_step_node(false,8191)==4450&&wire_step_node(true,8192)==4453);
    EXPECT(wire_step_node(false,24575)==4451&&wire_step_node(true,24576)==4454);
    EXPECT(check(4450,27,0)==0&&check(4451,28,0)==100);
    EXPECT(check(4454,27,0)==0&&check(4453,28,0)==100);
    EXPECT(check(4218,19,0)==0&&check(4219,20,0)==100);
    EXPECT(check(4464,21,16384)==50&&wire.counter_in);
    EXPECT(check(4464,21,16385)==100&&!wire.counter_in);
    EXPECT(check(4464,35,-16384)==50&&wire.counter_in);
    EXPECT(check(4464,36,0)==50&&!wire.counter_in);
    EXPECT(check(4464,59,0)==100&&!wire.counter_in);
    EXPECT(check(4465,9,0)==0&&check(4465,10,0)==100);
    EXPECT(check(4132,0,0)==20&&check(4132,91.9f,0)==20&&check(4132,92,0)==25);
    EXPECT(check(4133,0,32768)==20&&check(4133,179,0)==20&&check(4133,222,0)==25);
    EXPECT(check(4141,0,0)==25&&!debit_actor&&!armor_actor);
    EXPECT(check(4134,19,0)==80&&check(4134,20,0)==100);
    EXPECT(check(4135,1,0)==100&&check(4081,1,0)==100);
    return 0;
}
"""
if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),DRIVER,'probe_wire',1)
    print('ARM Silkbinds: 431 dispatch gates, scroll defaults, hit protection, front/rear and boundary frames passed')

