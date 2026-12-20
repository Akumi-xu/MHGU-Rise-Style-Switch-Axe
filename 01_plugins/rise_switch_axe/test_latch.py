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
    /* Diablos wing: reachable in flight, outside range after landing. */
    BYTE(a,0x2505)=2;F(a,68)=320.f;F(mat,52)=460.f;
    EXPECT(high_latch(a,4210)&&high_latch(a,4207)&&high_latch(a,4208));
    EXPECT(!high_latch(a,4065)&&begin_latch(a));
    F(a,68)=0.f;EXPECT(!high_latch(a,4210)&&!begin_latch(a));
    F(a,68)=120.f;F(mat,52)=140.f;EXPECT(!high_latch(a,4210));
    F(a,68)=0.f;BYTE(a,0x2505)=0;
    F(a,0x40)=200.f;EXPECT(!begin_latch(a));
    F(a,0x40)=0.f;EXPECT(begin_latch(a));
    /* Height is relative to terrain. A shallow dip is still valid. */
    F(mat,52)=-205.f;EXPECT(begin_latch(a));
    F(mat,52)=-205.25f;EXPECT(!begin_latch(a));
    F(mat,52)=140.f;EXPECT(begin_latch(a));
    next_latch_push=body_push;
    combat.node=state_by_id(4132);H(a,0x4b4)=0x500+live_slot(combat.node);
    F(a,0x1040)=3.f;F(a,0x1048)=7.f;
    EXPECT(latch_push(manager,a,m,0)==123&&F(a,0x1040)==3.f&&F(a,0x1048)==7.f);
    EXPECT(latch_push(manager,a,m+4,0)==123&&F(a,0x1040)==90.f&&F(a,0x1048)==-5.f);
    combat.node=state_by_id(4134);H(a,0x4b4)=0x500+live_slot(combat.node);
    EXPECT(latch_push(manager,a,m,0)==123&&F(a,0x1040)==177.f&&F(a,0x1048)==-17.f);
    /* The light follows the same stored surface point. It must stop
     * at the full finisher even if its damage record remains valid. */
    float light[3];
    EXPECT(!sa_latch_light(a,light));
    combat.node=state_by_id(4132);H(a,0x4b4)=0x500+live_slot(combat.node);
    EXPECT(follow_latch(a,4132,0)&&NEAR(F(a,0x40),0));
    for(unsigned i=1;i<=40;i++){
        /* A limb changing direction during the approach must not
         * transfer a 410-unit motion to the hunter at frame six. */
        F(mat,48)=i==5?-205.f:i==6?205.f:0.f;
        /* The same bone can remain continuous across an abrupt jump
         * of the monster's vertical origin. No second lift is due. */
        F(m,68)=i==18?275.f:0.f;
        EXPECT(follow_latch(a,4132,i));
        if(i==18)EXPECT(F(a,68)>25.f&&F(a,68)<28.f);
        if(i==6)EXPECT(F(a,64)>11.f&&F(a,64)<14.f);
        if(i==20)EXPECT(NEAR(F(a,64),2.855f)&&NEAR(F(a,72),-47.906f));
    }
    EXPECT(NEAR(F(a,64),5.71f)&&NEAR(F(a,72),-95.812f));
    EXPECT(NEAR(F(a,64)+22.f*.195f,10)&&NEAR(F(a,72)+95.f+22.f*.946f,20));
    combat.node=state_by_id(4133);H(a,0x4b4)=0x500+live_slot(combat.node);
    F(mat,52)+=60.f;
    EXPECT(follow_latch(a,4133,0)&&NEAR(F(a,0x44),121.654f)&&BYTE(a,0x2505)==2);
    /* Turn the target by 90 degrees and rotate the limb independently. */
    H(status,0x54)=16384;
    F(mat,0)=F(mat,40)=0.f;F(mat,8)=-1.f;F(mat,32)=1.f;
    EXPECT(follow_latch(a,4133,10)&&H(a,0xfec)==16384);
    EXPECT(NEAR(F(a,0x40),-95.812f)&&NEAR(F(a,0x48),-5.71f));
    EXPECT(sa_latch_light(a,light)&&NEAR(light[0],20)&&NEAR(light[1],205)&&NEAR(light[2],-10));
    EXPECT(NEAR(F(a,64)+95.f+22.f*.946f,light[0])&&NEAR(F(a,68)+89.f-22.f*.257f,light[1]));
    F(mat,52)=75.f;F(a,0x10f0)=7.f;
    EXPECT(follow_latch(a,4141,10)&&F(a,0x44)==7.f&&!BYTE(a,0x2505));
    EXPECT(NEAR(power_state.blade_slide,52.f)&&NEAR(F(a,64),-124.192f));
    F(mat,52)=59.f;F(a,0x10f0)=10.f;
    for(int i=0;i<3;i++)EXPECT(follow_latch(a,4133,11));
    EXPECT(NEAR(power_state.blade_slide,122.f)&&NEAR(F(a,68),10.f));
    EXPECT(sa_latch_light(a,light)&&NEAR(light[1],67.646f));
    EXPECT(sa_point(a,&power_state.attached,light)&&NEAR(light[1],64.f));
    F(mat,52)=200.f;
    for(int i=0;i<10;i++)EXPECT(follow_latch(a,4133,11));
    EXPECT(power_state.blade_slide==22.f&&NEAR(F(a,64),-95.812f));
    EXPECT(!latch_range(120.f,160.f,0.f)&&latch_range(199.99f,0.f,0.f));
    F(mat,48)=225.f;
    EXPECT(follow_latch(a,4133,12)&&power_state.catching_up&&NEAR(F(a,64),61.688f));
    F(mat,48)=382.f;
    EXPECT(!follow_latch(a,4133,13));
    F(mat,48)=0.f;
    EXPECT(follow_latch(a,4133,14)&&!power_state.catching_up);
    F(mat,0)=F(mat,40)=1.f;F(mat,8)=F(mat,32)=0.f;
    EXPECT(follow_latch(a,4133,15)&&H(a,0xfec)==16384-1092);
    F(mat,0)=F(mat,40)=0.f;F(mat,8)=-1.f;F(mat,32)=1.f;
    EXPECT(follow_latch(a,4133,16)&&H(a,0xfec)==16384);
    /* Two sampled frames of the tail sweep at F147 and F150. */
    combat.previous=147.17f;
    F(mat,48)=-317.f;F(mat,52)=218.f;F(mat,56)=63.f;
    power_state.travel[0]=152;power_state.travel[2]=-73;
    EXPECT(!follow_latch(a,4133,150.17f));
    power_state.travel[0]=-152;power_state.travel[2]=73;
    EXPECT(follow_latch(a,4133,150.17f)&&NEAR(F(a,64),-412.812f));
    F(a,64)=-95.812f;F(a,68)=121.654f;F(a,72)=-5.71f;
    combat.previous=16;
    /* Rathian tail during takeoff. Reject an accompanying warp. */
    F(mat,48)=-230;F(mat,52)=188;F(mat,56)=47;
    F(m,64)=100;F(m,68)=550;
    EXPECT(!follow_latch(a,4133,17));
    F(m,64)=114;F(m,68)=1100;
    EXPECT(follow_latch(a,4133,18)&&power_state.catching_up);
    EXPECT(NEAR(F(a,64),-325.812f));
    EXPECT(follow_latch(a,4133,19)&&!power_state.catching_up);
    F(m,64)=F(m,68)=0;F(mat,48)=F(mat,56)=0;F(mat,52)=200;
    F(a,64)=-95.812f;F(a,68)=121.654f;F(a,72)=-5.71f;
    EXPECT(follow_latch(a,4133,19.18f));
    /* Training rush at F19.18 -> F23.14. The step remains below 200
     * even when a moving root explains part of the 226-unit demand. */
    F(mat,48)=30.f;F(mat,52)=312.f;F(mat,56)=194.f;
    F(m,72)=138.f;combat.previous=22.14f;
    EXPECT(!follow_latch(a,4133,23.14f));
    F(m,72)=0.f;combat.previous=19.18f;
    EXPECT(!follow_latch(a,4133,23.14f)); /* Opposing root travel. */
    F(m,72)=138.f;
    EXPECT(follow_latch(a,4133,23.14f)&&power_state.catching_up);
    EXPECT(NEAR(F(a,64),-74.812f)&&NEAR(F(a,72),130.09f));
    EXPECT(follow_latch(a,4133,24.f)&&!power_state.catching_up);
    F(mat,48)=0.f;F(mat,52)=200.f;F(mat,56)=0.f;
    F(m,72)=0.f;combat.previous=25.f;
    F(a,64)=-95.812f;F(a,68)=121.654f;F(a,72)=-5.71f;
    F(mat,48)=300.f;EXPECT(!follow_latch(a,4133,20)&&NEAR(F(a,0x40),-95.812f));
    F(mat,48)=0.f;
    EXPECT(follow_latch(a,4133,21));
    /* Recorded unblended 10:7 head flinch. Same joint, same target. */
    H(m,0x73e0)=0x70a;
    F(mat,48)=-42.f;F(mat,52)=-34.f;F(mat,56)=363.f;
    F(a,0x10f0)=-150.f;
    EXPECT(follow_latch(a,4133,22)&&power_state.flinch_step);
    EXPECT(NEAR(F(a,72),139.49f));
    EXPECT(follow_latch(a,4133,23)&&!power_state.flinch_step);
    EXPECT(NEAR(F(a,72),270.17f));
    EXPECT(follow_latch(a,4133,24)&&!power_state.catching_up&&NEAR(F(a,72),357.29f));
    F(mat,56)=0.f;
    EXPECT(!follow_latch(a,4133,25));
    H(m,0x73e0)=0x80a;F(mat,56)=-117.f;
    EXPECT(!follow_latch(a,4133,26)); /* 480 or more, even on a flinch. */
    /* 10:20 also shifts the root on the final phial flinch.
     * A warp, a sustained shift or an unrelated action must not pass. */
    F(mat,48)=-12.f;F(mat,52)=79.f;F(mat,56)=117.f;
    H(m,0x73e0)=0x140a;F(m,72)=-400.f;
    EXPECT(!follow_latch(a,4133,27));
    H(m,0x73e0)=0x5607;F(m,72)=-80.f;
    EXPECT(!follow_latch(a,4133,28));
    H(m,0x73e0)=0x140a;F(m,72)=-400.f;
    EXPECT(follow_latch(a,4133,29)&&power_state.catching_up&&!power_state.flinch_step);
    EXPECT(NEAR(F(a,72),185.09f));
    EXPECT(follow_latch(a,4133,30)&&!power_state.catching_up&&NEAR(F(a,72),111.29f));
    /* The same knockdown can restart (0201140a -> 140a140a).
     * Continuous motion within that action gets no new allowance. */
    U(m,0x73e0)=0x0201140a;
    EXPECT(follow_latch(a,4133,31));
    U(m,0x73e0)=0x140a140a;
    EXPECT(follow_latch(a,4133,31.5f)&&power_state.flinch_wait);
    F(a,0x10f0)=-500.f;
    F(mat,48)-=76.f;F(mat,52)-=328.f;F(mat,56)-=116.f;
    EXPECT(follow_latch(a,4133,32)&&power_state.flinch_step);
    EXPECT(follow_latch(a,4133,33)&&power_state.catching_up);
    EXPECT(follow_latch(a,4133,34)&&!power_state.catching_up);
    F(mat,52)+=328.f;
    EXPECT(!follow_latch(a,4133,35));
    F(mat,52)-=328.f;
    /* A buried contact stops driving the hunter and the short explosion. */
    struct SaPending saved=power_state.attached;
    float old_y=F(mat,52),old_x=F(a,64);
    F(mat,52)=-706.f;
    EXPECT(follow_latch(a,4133,36)&&power_state.attached.surface);
    EXPECT(!power_state.hit[0].live&&power_state.floor_lift==0.f);
    EXPECT(sa_point(a,&power_state.attached,light));
    float anchor=light[1];
    F(mat,52)=900.f;
    EXPECT(follow_latch(a,4141,12)&&F(a,64)==old_x);
    EXPECT(sa_point(a,&power_state.attached,light)&&light[1]==anchor);
    U(m,0x1428)++;EXPECT(!follow_latch(a,4141,13));U(m,0x1428)=status;
    power_state.attached=saved;F(mat,52)=old_y;
    U(m,0x1428)++;EXPECT(!follow_latch(a,4133,20)&&!sa_latch_light(a,light));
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
