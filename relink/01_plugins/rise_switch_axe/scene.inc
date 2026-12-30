#include "runtime/scene_protocol.h"
#ifdef SA_SCENE
extern Word sa_scene(Word op,Word snapshot,Word camera);
extern float sa_guard_age(Word a);
static SaxFrame sax;
static bool sax_active;
static unsigned sax_native;
static float sax_previous;
static bool sa_weapon_in_hand(Word a);
static bool field_valid(void);
static void sax_reset(bool bind){
    sax.count=0;
    sax_native=0;
    av.ready=0;
    ++sax.serial;
    sax_active=sa_scene(SAX_RESET,0,0)&&bind;
}
static bool sax_push(unsigned kind,unsigned id,float offset,float end,const float *world){
    if(!sax_active||sax.count>=ARRAY_SIZE(sax.cue))return false;
    SaxCue *c=sax.cue+sax.count++;
    c->serial=sax.serial;
    c->kind=kind;c->id=id;c->offset=offset;c->end=end;
    for(unsigned k=0;k<3;k++)c->point[k]=world?world[k]:0.f;
    return true;
}
static void sax_draw_keys(Word a){
    static const struct {uint16_t action,clip,mid,key,id;} keys[]={
#include "sa_draw_fx.h"
    };
    unsigned old=sax_native;
    sax_native=0;
    if(FIELD(uint16_t,a,0x2506)!=1)return;
    unsigned n=FIELD(uint16_t,a,0x250a),clip=FIELD(uint16_t,a,0x4b4);
    float f=FIELD(float,a,MAIN_FRAME);
    if(!(f>=0&&f<=99.f))return;
    /* DRAWN is already zero during put-away. Match the current pose
     * instead. A late camera bind cannot replay all earlier sparks. */
    float before=old==clip&&sax_previous<=f?sax_previous:f-sax.step-.001f;
    for(unsigned i=0;i<ARRAY_SIZE(keys);i++){
        if(keys[i].action!=n||keys[i].clip!=clip)continue;
        sax.motion=keys[i].mid;sax.frame=f;
        sax_native=clip;sax_previous=f;
        float key=keys[i].key;
        if(before<key&&key<=f)(void)sax_push(SAX_KEY,keys[i].id,f-key,0,0);
    }
}
static void sax_frame(Word a,float step){
    if(!sax_active)return;
    if(!a||a!=av.actor||!field_valid()){
        sax_reset(a&&a==av.actor);
        return;
    }
    Word cams=FIELD(Word,base,0x184d750);
    Word view=cams?FIELD(Word,cams,0x54):0;
    if(!view||FIELD(Word,view,0x85c)!=a){
        if(sax.motion||sax.cast||sax.count||sax.drawn)sax_reset(true);
        sax.motion=sax.cast=sax.drawn=0;
        return;
    }
    sax.motion=av.mid;
    sax.frame=av.f;
    sax.step=step;
    sax_draw_keys(a);
    sax.rail=sa_rail_fraction(a);
    sax.high=sa_hud.high>0.f;
    sax.drawn=sa_weapon_in_hand(a);
    Word model=FIELD(Word,a,0x23a0);
    sax.ready=av.ready;av.ready=0;
    sax.yaw=FIELD(uint16_t,a,HEADING)*.00009587379924f;
    Word wrist=pin_joint_matrix(a,12);
    for(unsigned i=0;i<3;i++)sax.inbound[i]=av.inbound[i];
    joint_at(a,BODY,sax.joint[BODY]);
    for(unsigned i=0;i<3;i++)
        sax.hand[i]=wrist?FIELD(float,wrist,48+4*i):sax.joint[BODY][i];
    if(sax.drawn||sax.count){
        /* Resolve the GU equipment once for this sample, not once per spark. */
        Word table=FIELD(Word,a,0);
        Call query=(Call)(uintptr_t)FIELD(Word,table,0x15c);
        sax.phial=query(a,27,0,0);
        sax.element=sax.phial==1?query(a,17,0,0):0;
        if(sax.element>=1&&sax.element<=5){
            Call sealed=(Call)(uintptr_t)FIELD(Word,table,0x1b4);
            if(sealed(a,0x300,0,0)==1&&(call(0x2864c4,a,0xb9,0,0)!=1||sax.element!=4))
                sax.element=0;
        }
        for(unsigned i=BODY+1;i<=TIP;i++)joint_at(a,i,sax.joint[i]);
        if(model&&FIELD(Word,model,0x30)==a){
            for(unsigned j=0;j<3;j++){
                Word m=sa_joint(model,j==1?3:j==2?2:0);
                if(!m)m=model+0xb0;
                for(unsigned i=0;i<3;i++)for(unsigned k=0;k<3;k++)
                    sax.basis[j][i][k]=FIELD(float,m,16*i+4*k);
            }
        }
    }
    Word cog=pin_joint_matrix(a,0),spine=pin_joint_matrix(a,2);
    for(unsigned i=0;i<3;i++){
        if(cog)sax.joint[BODY][i]=FIELD(float,cog,48+4*i);
        sax.spine[i]=spine?FIELD(float,spine,48+4*i):sax.joint[BODY][i];
    }
    sax.strand=STRAND_NONE;
    sax.wrap_age=-1;
    if(sax.drawn&&spine){
        if((sax.motion==157||sax.motion==166)&&sax.frame>=0&&sax.frame<180){
            sax.strand=GAMBIT_WRAP;
            sax.wrap_age=sax.frame;
        }else if((sax.motion==184||sax.motion==185)&&(sax.wrap_age=sa_guard_age(a))>=0)
            sax.strand=COUNTER_WRAP;
    }
    sax.cast=0;
    /* update_silk samples 0x500 before the AV motion callback. At 60 Hz
     * the last AV frame can be a tick behind the real detach boundary. */
    sax.wire_frame=FIELD(float,a,0x500);
    if(sax.drawn&&silk.kind>=17&&silk.kind<=21&&silk_owner(a)){
        struct SaSilk art={0};
        Word hand=pin_joint_matrix(a,silk.wrist);
        if(hand&&sa_wire_visual(a,&art)&&art.kind+16==silk.kind&&art.wrist==silk.wrist){
            sax.cast=art.kind;sax.age=art.age;
            for(unsigned k=0;k<3;k++){
                sax.wrist[k]=FIELD(float,hand,48+4*k);
                sax.anchor[k]=silk.tip[k];
            }
        }
    }
    unsigned submitted=sa_scene(SAX_DRAW,(Word)(uintptr_t)&sax,view);
    if(!submitted)sax_active=false;
    sax.count=0;
}
#define SAX_NEXT() (++sax.serial)
#else
#define sax_active false
#define sax_push(...) false
#define sax_reset(bind) ((void)0)
#define SAX_NEXT() ((void)0)
#endif
