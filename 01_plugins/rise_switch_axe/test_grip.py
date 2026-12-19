"""Exercise the actual ARM socket sampler, parent changes and GU handback."""
from pathlib import Path
import sys
from test_power import probe

DRIVER=r"""
#include "rise.h"
#include "ground.inc"
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
#define NEAR(x,y) ((x)>(y)-.001f&&(x)<(y)+.001f)
enum {a=0xb0000,model=0xb5000,vt=0xb8000,mat=0xb9000};
static unsigned calls,attached,bad;
bool sa_back_motion(Word actor){return actor==a&&H(a,0x4b4)==0x508&&!(BYTE(a,0x2749)&1);}
static Word folded(Word m,Word actor,Word c,Word d){
    return m==model&&actor==a&&H(a,0x4b4)==65&&F(a,0x500)==0.f&&
           U(a,0x14dc)==1&&U(a,0x14ec)==2?55:0;
}
static Word joint(Word actor,Word j,Word c,Word d){return j==8?mat:0;}
static Word attach(Word m,Word actor,Word j,Word d){attached=j;return 1;}
static Word original(Word m,Word actor,Word c,Word d){
    ++calls;
    if(m==model&&(U(m,0x13cc)!=2||F(m,0x40)!=18||U(m,0x1408)!=91))++bad;
    return 42;
}
unsigned test(unsigned dummy){
    struct GripPose p;
    for(unsigned mid=0;mid<sizeof motions/sizeof *motions;mid++){
        if(!motions[mid].slot)continue;
        EXPECT(grip_clips[mid].count==motions[mid].length);
        EXPECT(grip_at(mid,9999,&p)&&p.joint);
    }
    EXPECT(!grip_at(319,1.9f,&p)&&grip_at(319,2,&p)&&p.joint==12);
    EXPECT(grip_at(319,34,&p)&&p.joint==8);
    EXPECT(grip_at(180,49.99f,&p)&&p.joint==8&&p.v[2]<20);
    EXPECT(grip_at(180,50,&p)&&p.joint==12&&p.v[0]<-35);
    EXPECT(grip_at(180,148,&p)&&p.joint==8);
    EXPECT(grip_at(145,110.5f,&p)&&p.joint==12);
    EXPECT(!grip_at(0,5,&p)&&!grip_at(1000,0,&p));
    struct GripPose u={{0,1,2,0,0,0,1},8},v={{2,1,2,0,0,0,-1},8};
    grip_mix(&u,&v,.5f);EXPECT(u.v[0]==1&&u.v[6]==1);
    U(a,0x23a0)=model;U(model,0x30)=a;U(a,0)=U(model,0)=vt;
    U(vt,0x48)=(Word)attach;U(vt,0xd0)=(Word)joint;
    F(mat,0)=F(mat,20)=F(mat,40)=1;F(mat,48)=10;
    F(model,0xb4)=2;F(model,0xc0)=-2;F(model,0xd8)=2;F(model,0xe0)=14;
    EXPECT(rebase_grip(a,model,8,&p)&&NEAR(p.v[0],4)&&NEAR(p.v[5],.7071f)&&NEAR(p.v[6],.7071f));
    combat.actor=a;combat.node=state_by_id(4133);
    H(a,0x4b4)=0x500+live_slot(combat.node);
    placement_next=original;
    U(model,0x13cc)=2;U(model,0x1408)=91;F(model,0x40)=18;F(model,0x60)=1.25f;
    EXPECT(placement(model,a,0,0)==42&&attached==12&&U(model,0x13cc)==12);
    EXPECT(F(model,0x40)<-21&&F(model,0x60)==1.25f);
    placement(model+0x2000,a,0,0);
    EXPECT(attached==12&&grip.model==model);
    combat.actor=0;H(a,0x2506)=1;BYTE(a,0x2749)=1;
    placement(model,a,0,0);
    EXPECT(attached==12&&grip.model==model);
    H(a,0x250a)=2;EXPECT(grip_motion(a));
    H(a,0x250a)=161;EXPECT(grip_motion(a));
    BYTE(a,0x2749)=0;EXPECT(!grip_motion(a));
    BYTE(a,0x2749)=1;H(a,0x250a)=6;EXPECT(!grip_motion(a));
    H(a,0x2506)=4;H(a,0x250a)=14;
    EXPECT(grip_motion(a)); /* still displaying the roll at a ledge */
    H(a,0x250a)=3;
    EXPECT(!grip_motion(a));
    H(a,0x250a)=1;H(a,0x4b4)++;
    EXPECT(!grip_motion(a)); /* native motion already replaced it */
    H(a,0x4b4)--;H(a,0x250a)=0;
    H(a,0x2506)=64; /* interrupted */
    placement(model,a,0,0);
    EXPECT(!grip.model&&attached==2&&calls==4&&!bad&&F(model,0x60)==1.25f);
    grip_owner=a;placement_next=equip_next=folded;
    BYTE(a,0x2749)=0;H(a,0x4b4)=0x508;F(a,0x500)=18.5f;
    U(a,0x14dc)=19;U(a,0x14ec)=7;
    for(int i=0;i<2;i++){
        EXPECT((i?placement:equipment)(model,a,0,0)==55);
        EXPECT(H(a,0x4b4)==0x508&&F(a,0x500)==18.5f&&U(a,0x14dc)==19&&U(a,0x14ec)==7);
    }
    BYTE(a,0x2749)=1;
    EXPECT(!placement(model,a,0,0)&&!equipment(model,a,0,0));
    return 0;
}
"""

if __name__=='__main__':
    probe(Path(sys.argv[1]).resolve(),DRIVER,'probe_grip',1)
    print('ARM grip: lengths, draw, wrist keys, subframes, rebase, scale, ownership, idle, interruption and restore passed')
