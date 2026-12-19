"""Exercise the live ARM Zero Sum Discharge constraint on a moving bone."""
from pathlib import Path
import sys
from test_power import probe

DRIVER=r"""
#include "rise.h"
#include "ground.inc"
void sa_signal(unsigned e,Word a,unsigned i,float f,const float *p){}
void forge_log(int level,const char *msg,...){}
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
#define NEAR(v,w) ((v)>(w)-.05f&&(v)<(w)+.05f)
enum {a=0x40000,m=0x50000,vt=0x60000,status=0x61000,mat=0x62000,manager=0x70000};
static Word bone(Word enemy,Word j,Word c,Word d){
    return enemy==m&&j==7?mat:0;
}
static Word body_push(Word mgr,Word actor,Word enemy,Word arg){
    F(actor,0x1040)+=87.f;F(actor,0x1048)-=12.f;
    return 123;
}
unsigned test(unsigned unused){
    base=0x80000u-0x1851fe0u;
    U(base,0x1851fe0)=manager;U(manager,0x1c)=m;
    U(m,0)=vt;U(vt,0xd0)=(Word)bone;U(m,0x1428)=status;U(m,0x17b0)=500;
    U(m,0x490)=12;U(m,0x494)=mat;U(m,0x498)=0x64000;
    BYTE(0x64000,7)=7;
    F(mat,0)=F(mat,20)=F(mat,40)=1.f;
    F(mat,52)=140.f;
    U(a,0x30cc)=0x90000;H(0x90000,0)=7;
    BYTE(a,0x30d4)=1;U(a,0x30d0)=m;
    F(a,0x3040)=10.f;F(a,0x3044)=145.f;F(a,0x3048)=20.f;
    combat.actor=a;combat.node=state_by_id(4065);
    H(a,0x4b4)=0x500+live_slot(combat.node);
    H(a,0x2506)=combat.group=16;
    power_state.owner=a;power_state.high=100;
    for(unsigned i=0;i<8;i++)power_state.queue[i].target.ptr=m;
    combat.options=1u<<8;
    remember_hit(a,0,13,4065);resolve_hits(a);
    EXPECT(!power_state.grab);
    combat.options=0;H(0x90000,0)=8;
    remember_hit(a,0,13,4065);resolve_hits(a);
    EXPECT(!power_state.grab);
    H(0x90000,0)=7;
    remember_hit(a,0,13,4065);resolve_hits(a);
    EXPECT(power_state.grab&&power_state.attached.local[0]==10.f);
    F(a,0x3040)=99.f;
    remember_hit(a,0,13,4065);resolve_hits(a);
    EXPECT(power_state.attached.local[0]==10.f);
    F(a,0x40)=200.f;EXPECT(!begin_latch(a));
    F(a,0x40)=0.f;EXPECT(begin_latch(a));
    next_latch_push=body_push;
    combat.node=state_by_id(4132);H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x1040)=3.f;F(a,0x1048)=7.f;
    EXPECT(latch_push(manager,a,m,0)==123&&F(a,0x1040)==3.f&&F(a,0x1048)==7.f);
    EXPECT(latch_push(manager,a,m+4,0)==123&&F(a,0x1040)==90.f&&F(a,0x1048)==-5.f);
    combat.node=state_by_id(4134);H(a,0x4b4)=0x500+live_slot(combat.node);
    EXPECT(latch_push(manager,a,m,0)==123&&F(a,0x1040)==177.f&&F(a,0x1048)==-17.f);
    EXPECT(follow_latch(a,4132,0)&&NEAR(F(a,0x40),0));
    EXPECT(follow_latch(a,4132,20)&&NEAR(F(a,0x40),5)&&NEAR(F(a,0x48),-37.5f));
    EXPECT(follow_latch(a,4132,40)&&NEAR(F(a,0x40),10)&&NEAR(F(a,0x48),-75));
    F(mat,52)+=60.f;
    EXPECT(follow_latch(a,4133,0)&&NEAR(F(a,0x44),116)&&BYTE(a,0x2505)==2);
    /* Turn the target by 90 degrees and rotate the limb independently. */
    H(status,0x54)=16384;
    F(mat,0)=F(mat,40)=0.f;F(mat,8)=-1.f;F(mat,32)=1.f;
    EXPECT(follow_latch(a,4133,10)&&H(a,0xfec)==16384);
    EXPECT(NEAR(F(a,0x40),-75)&&NEAR(F(a,0x48),-10));
    F(mat,52)=75.f;F(a,0x10f0)=7.f;
    EXPECT(follow_latch(a,4141,10)&&F(a,0x44)==7.f&&!BYTE(a,0x2505));
    EXPECT(NEAR(power_state.blade_slide,10.f)&&NEAR(F(a,64),-84.46f));
    F(mat,52)=200.f;
    EXPECT(follow_latch(a,4133,11)&&power_state.blade_slide==0.f&&NEAR(F(a,64),-75));
    EXPECT(!latch_range(120.f,160.f,0.f)&&latch_range(199.99f,0.f,0.f));
    F(mat,48)=225.f;
    EXPECT(follow_latch(a,4133,12)&&power_state.catching_up&&NEAR(F(a,64),82.5f));
    F(mat,48)=382.f;
    EXPECT(!follow_latch(a,4133,13));
    F(mat,48)=0.f;
    EXPECT(follow_latch(a,4133,14)&&!power_state.catching_up);
    F(mat,0)=F(mat,40)=1.f;F(mat,8)=F(mat,32)=0.f;
    EXPECT(follow_latch(a,4133,15)&&H(a,0xfec)==16384-1092);
    F(mat,0)=F(mat,40)=0.f;F(mat,8)=-1.f;F(mat,32)=1.f;
    EXPECT(follow_latch(a,4133,16)&&H(a,0xfec)==16384);
    F(mat,48)=300.f;EXPECT(!follow_latch(a,4133,20)&&NEAR(F(a,0x40),-75));
    F(mat,48)=0.f;
    U(m,0x1428)++;EXPECT(!follow_latch(a,4133,20));
    U(m,0x1428)=status;U(m,0x494)++;EXPECT(!follow_latch(a,4133,20));
    U(m,0x494)=mat;BYTE(0x64000,7)=255;EXPECT(!follow_latch(a,4133,20));
    BYTE(0x64000,7)=7;BYTE(m,0x1054)=2;EXPECT(!follow_latch(a,4133,20));
    BYTE(m,0x1054)=0;U(m,0x17b0)=0;EXPECT(!follow_latch(a,4133,20));
    U(m,0x17b0)=10;power_event(RISE_AREA,a);
    EXPECT(!power_state.grab&&!power_state.attached.target.ptr&&!follow_latch(a,4133,20));
    Word hit=a+0x3020,shape=manager+0x2030;
    remember_hit(a,0,17,4132);
    U(manager,0x2020)=hit;BYTE(hit,5)=BYTE(hit,8)=1;U(hit,0x88)=7;
    EXPECT(active_shape(manager,a,0,7)==shape);
    H(hit,0x34)++;EXPECT(!active_shape(manager,a,0,7));H(hit,0x34)--;
    U(manager,0x2020)=0;EXPECT(!active_shape(manager,a,0,7));
    BYTE(shape,0)=2;F(shape,4)=50;F(shape,28)=170;
    float pos[3]={23,41,60};
    EXPECT(pin_blade(shape,pos)&&F(shape,4)==50&&F(shape,8)==23&&F(shape,24)==41);
    EXPECT(NEAR(F(shape,16),0)&&NEAR(F(shape,28),170));
    pos[2]=201;EXPECT(pin_blade(shape,pos)&&NEAR(F(shape,16),31)&&NEAR(F(shape,28),201));
    pos[0]+=200;EXPECT(!pin_blade(shape,pos)&&F(shape,20)==23);
    BYTE(shape,0)=1;EXPECT(!pin_blade(shape,pos));
    return 0;
}
"""

if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),DRIVER,'probe_latch',1)
    print('ARM latch: first contact, full queue, compressed exclusion, joint and yaw, lift, floor, range, skeleton identity, area reset and blade geometry passed')
