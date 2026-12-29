#pragma once
#include "scene_assets.h"
typedef struct {ReVec a[3];} SaxAxes;
typedef struct {
    const SaxProvider *provider;
    ReVec at;
    SaxAxes axis;
    float age,limit,end;
    unsigned seed,serial;
    bool attached;
} SaxEmitter;
typedef struct {ReVec root,tip;float age;} SaxTrailPoint;
typedef struct {ReVec pos;float age;} SaxPoint;
typedef struct {
    float heading,left;
    unsigned n;
    SaxPoint sample[24];
} SaxReturn;
typedef struct {
    const SaxProvider *provider;
    unsigned serial,n;
    float end;
    SaxTrailPoint samples[72];
} SaxTrail;
typedef struct {
    ReVec tip,birth[32];
    unsigned serial,seed,kind,n,last;
    float age,detach;
} SaxPull;
static struct {
    SaxFrame f;
    SaxAxes weapon,edge,hinge;
    SaxEmitter one[40],mark[8],high,ready,sword,arrival;
    SaxReturn bug[3],bag;
    SaxPull pull;
    struct {unsigned seed,next,state;float time;} seek[2];
    struct {
        ReVec born[2][5],source[32],previous;
        unsigned ticks;
        unsigned next[2],kind,serial,seed;
        float age;
    } wrap;
    SaxTrail trail[2];
    unsigned seed;
} sa_clock;

static ReVec sax_vec(const float *p){return re_vec(p[0],p[1],p[2]);}
static ReVec sax_at(unsigned i){return sax_vec(sa_clock.f.joint[i]);}
static ReVec sax_axis(SaxAxes a,ReVec v){
    return re_mad(re_mad(re_mul(a.a[0],v.x),a.a[1],v.y),a.a[2],v.z);
}
static SaxAxes sax_axes(unsigned group){
    SaxAxes a;
    for(unsigned j=0;j<3;j++){
        a.a[j]=sax_vec(sa_clock.f.basis[group][j]);
        if(!re_normalize(a.a+j))a.a[j]=re_vec(j==0,j==1,j==2);
    }
    return a;
}
static SaxAxes sax_heading(void){
    float y=sa_clock.f.yaw,c=cosf(y),s=sinf(y);
    return (SaxAxes){{{c,0,-s},{0,1,0},{s,0,c}}};
}
static SaxAxes sax_pose(SaxAxes basis,const SaxProvider *p){
    if(!p||!re_dot(p->rotation,p->rotation))return basis;
    ReVec v=p->rotation;
    ReVec sn=re_vec(sinf(v.x),sinf(v.y),sinf(v.z));
    ReVec cs=re_vec(cosf(v.x),cosf(v.y),cosf(v.z));
    SaxAxes result;
    for(unsigned j=0;j<3;j++)
        result.a[j]=sax_axis(basis,re_rotate(re_vec(j==0,j==1,j==2),sn,cs));
    return result;
}
static unsigned sax_bottle(void){
    /* GU: power, element, paralysis, dragon, exhaust, poison.
     * EPV: power, dragon, paralysis, poison, exhaust, element. */
    static const unsigned map[]={0,5,2,1,4,3};
    return sa_clock.f.phial<6?map[sa_clock.f.phial]:0;
}
/* SlashAxeShell000/001/002 use separate HighElement dispatch tables.
 * Columns follow the GU burst cues: normal/small, attached normal/small,
 * compressed, soaring, secondary and counter. In the source .user.2,
 * Sleep is 20 for the ordinary small finisher and 22 for attached small.
 * Dedicated status phials do not use the green charge of 212 and 213. */
static unsigned sax_shell(unsigned row){
    static const uint16_t base[]={0,10,0,10,100,60,200,5000};
    static const uint16_t elem[9][8]={
        { 5,15, 5,15,105,65,205,5005}, /* GU fire */
        { 6,16, 6,16,106,66,206,5006},
        { 7,17, 7,17,107,67,207,5007},
        { 9,19, 9,19,109,69,209,5009}, /* dragon before ice */
        { 8,18, 8,18,108,68,208,5008},
        { 3,13, 3,13,103,63,213,5003}, /* poison */
        { 2,12, 2,12,102,62,212,5002}, /* paralysis */
        {20,20,20,22,110,70,210,5010}, /* sleep */
        {21,23,21,23,111,71,211,5011}, /* blast */
    };
    unsigned b=sax_bottle(),e=sa_clock.f.element;
    if(b!=5)return base[row]+b;
    return e>=1&&e<=9?elem[e-1][row]:base[row];
}
static void sax_start(SaxEmitter *p,unsigned table,unsigned id,float age,float limit,
                      ReVec pos,SaxAxes axis,bool attached){
    *p=(SaxEmitter){sax_find(table,id),pos,axis,age,limit,0,re_noise(++sa_clock.seed),
                    sa_clock.f.serial,attached};
    p->axis=sax_pose(axis,p->provider);
}
static SaxEmitter *sax_slot(void){
    SaxEmitter *old=sa_clock.one;
    for(unsigned i=0;i<40;i++){
        SaxEmitter *e=sa_clock.one+i;
        if(!e->provider)return e;
        if(e->age>old->age)old=e;
    }
    return old;
}
static void sax_hold(SaxEmitter *e,bool on,unsigned id,ReVec pos,SaxAxes axis){
    if(!on){e->provider=NULL;return;}
    if(!e->provider||e->provider->id!=id)sax_start(e,SA_PRG,id,0,0,pos,axis,true);
    else{
        e->at=pos;e->axis=axis;
        e->age+=sa_clock.f.step;
    }
}
static void sax_trail_point(SaxTrail *t){
    const SaxFrame *f=&sa_clock.f;
    if(!t->provider)return;
    if(!f->drawn||f->serial!=t->serial){t->provider=NULL;return;}
    const ReLayer *l=sx.fx[t->provider->file].layer+1;
    const uint8_t *life=re_field(l,RE_LIFE);
    float lifetime=life?(float)(re_u(life)+re_u(life+8)+re_u(life+16)):0;
    if(!life||lifetime<=0){t->provider=NULL;return;}
    unsigned n=0;
    for(unsigned i=0;i<t->n;i++){
        SaxTrailPoint p=t->samples[i];p.age+=f->step;
        if(p.age<lifetime)t->samples[n++]=p;
    }
    t->n=n;
    if(t->end>0&&f->frame>=t->end){
        if(!n)t->provider=NULL;
        return;
    }
    bool polygon=t->provider->table==SA_MOT;
    /* 50:53 and 50:5001 specify a -0.5 m translation and a 4 m
     * polygon along weapon axis 2. Program 150:0/5 instead starts
     * at sub-object 80 + (0,0,2) regardless of collision reach. */
    ReVec origin=re_mad(sax_at(SA_AT_VENT),sa_clock.weapon.a[0],50);
    ReVec root=origin,tip;
    if(polygon){
        const uint8_t *tr=re_field(l,RE_TRANSFORM),*poly=re_field(l,66);
        if(!tr||!poly||re_u(poly+32)>2)return;
        root=re_mad(origin,sax_axis(sa_clock.weapon,re_v3(tr)),100.f);
        tip=re_mad(root,sa_clock.weapon.a[re_u(poly+32)],100.f*re_f(poly+36));
    }else tip=re_mad(origin,sa_clock.weapon.a[2],200.f);
    if(n){
        ReVec delta=re_mad(tip,t->samples[n-1].tip,-1);
        if(re_dot(delta,delta)>420.f*420.f)n=0;
        /* One sample per half tick at most, independent of display Hz. */
        else if(t->samples[n-1].age<.49f)return;
    }
    if(n==72){memmove(t->samples,t->samples+1,71*sizeof *t->samples);n--;}
    t->samples[n++]=(SaxTrailPoint){root,tip,0};
    t->n=n;
}
static unsigned sax_mount(unsigned id){
    if(!id)return SA_AT_HINGE;
    if(id==1||id==100)return SA_AT_BLADE;
    if(id==2||id==3)return SA_AT_LOCK;
    return SA_AT_NOZZLE;
}
static SaxAxes sax_orientation(unsigned mount){
    if(mount==SA_AT_HINGE)return sa_clock.hinge;
    if(mount==SA_AT_BLADE||mount==SA_AT_ELECTRIC)return sa_clock.edge;
    return sa_clock.weapon;
}
static unsigned sax_burst_end(const ReLayer *l){
    const uint8_t *sp=re_field(l,RE_SPAWN),*life=re_field(l,RE_LIFE);
    if(!sp||!life||!re_u(sp+36))return 0;
    unsigned last=re_u(sp+48)+(re_u(sp+36)-1)*re_u(sp+20)+
                  re_u(life+4)+re_u(life+12)+re_u(life+20);
    return last<=600?last:0;
}
static void sax_cue(const SaxCue *q){
    const SaxFrame *f=&sa_clock.f;
    const SaxAxes world={{{1,0,0},{0,1,0},{0,0,1}}};
    switch(q->kind){
    case SAX_KEY:{
        const SaxProvider *p=sax_find(SA_MOT,q->id);
        if(!p)return;
        if(p->file==SA_COUNTER_TRAIL||p->file==SA_SWEEP){
            if(f->serial!=q->serial||!f->drawn)return;
            SaxTrail *t=sa_clock.trail;
            t->serial=q->serial;t->provider=p;t->end=q->end;t->n=0;
            return;
        }
        bool follow=q->end>0;
        if(follow&&(!f->drawn||f->serial!=q->serial))return;
        unsigned mount=sax_mount(q->id);
        SaxEmitter *e=sax_slot();
        sax_start(e,SA_MOT,q->id,fmaxf(q->offset,0),follow?440.f:70.f,
                  sax_at(mount),sax_orientation(mount),follow);
        e->end=q->end;
        break;
    }
    case SAX_BURST:{
        if(q->id>=8)return;
        unsigned id=sax_shell(q->id);
        /* 4467 is a one-shot on shell creation. Holding the stance does
         * not repeatedly issue 150:1000, nor reissue it on success. */
        if(q->id==7)
            sax_start(sax_slot(),SA_PRG,1000,0,35.f,sax_at(SA_AT_BODY),sax_heading(),false);
        bool follow=q->id==6;
        /* GU already resolved the impact centre (including attached targets).
         * Rotate its EFX in place. Never displace the hit onto a second socket. */
        bool forward=q->id==0||q->id==1||q->id==4||q->id==7;
        SaxEmitter *em=sax_slot();
        sax_start(em,SA_SHELL,id,follow?20.f:0.f,follow?84.f:110.f,
                  sax_vec(q->point),forward?sax_heading():world,false);
        /* 10_0000 and 10_0060 layer 2 can outlive frame 110. A later
         * deadline does not stretch the independently sampled EFX life. */
        if(em->provider&&(em->provider->file==SA_EXPLOSION||em->provider->file==SA_DIVE_BLAST))
            em->limit=fmaxf(em->limit,(float)sax_burst_end(sx.fx[em->provider->file].layer+2));
        break;
    }
    case SAX_WYVERN:case SAX_FOLLOW:{
        if(q->id>=8)return;
        bool follow=q->kind==SAX_FOLLOW;
        SaxEmitter *e=sa_clock.mark+q->id;
        unsigned id=follow?sax_shell(6):50+sax_bottle();
        float age=fmaxf(0,(follow?20.f:150.f)-q->offset);
        if(!e->provider||e->provider->id!=id||age+.001f<e->age)
            sax_start(e,SA_SHELL,id,age,0,sax_vec(q->point),world,false);
        e->age=age;e->at=sax_vec(q->point);e->limit=1;
        break;
    }
    case SAX_COUNTER:{
        /* 10_0081.0 starts at +20, emits 8 groups 4 frames apart and
         * each spark has up to 30 + 30 frames. The one-shot is world
         * bound. The weapon changing form must not truncate its tail. */
        const ReLayer *l=sx.fx[SA_COUNTER_FLASH].layer;
        unsigned end=sax_burst_end(l);
        if(re_field(l,221)&&end>0&&q->offset>=0&&q->offset<end)
            sax_start(sax_slot(),SA_PRG,1001+sax_bottle(),q->offset,(float)end,sax_at(SA_AT_BODY),sax_heading(),false);
        break;
    }
    case SAX_SLASH:{
        if(!f->drawn||f->serial!=q->serial||f->motion==151||f->motion==185)break;
        SaxTrail *t=sa_clock.trail+1;
        const SaxProvider *p=sax_find(SA_PRG,f->high?0:5);
        if(!p)break;
        /* A second collider in the same swing must not erase its history. */
        if(t->serial!=q->serial||t->provider!=p||q->offset>t->end)t->n=0;
        t->provider=p;t->serial=q->serial;
        t->end=p->detach>0?q->offset+p->detach:fminf(q->end,q->offset+30.f);
        break;
    }
    }
}
static void sax_advance(void){
    const SaxFrame *f=&sa_clock.f;
    sa_clock.weapon=sax_axes(0);sa_clock.edge=sax_axes(1);sa_clock.hinge=sax_axes(2);
    for(unsigned i=0;i<40;i++){
        SaxEmitter *e=sa_clock.one+i;
        if(!e->provider)continue;
        if((e->age+=f->step)>=e->limit){e->provider=NULL;continue;}
        if(e->attached){
            if(!f->drawn||f->serial!=e->serial||(e->end>0&&f->frame>=e->end)){
                e->provider=NULL;continue;
            }
            unsigned mount=sax_mount(e->provider->id);
            e->at=sax_at(mount);
            e->axis=sax_pose(sax_orientation(mount),e->provider);
        }
    }
    /* The contact queue must renew each live bone. A destroyed monster,
     * cancelled target or completed blast cannot leave a stale charge. */
    if(f->step>0)for(unsigned i=0;i<8;i++)sa_clock.mark[i].limit=0;
    for(unsigned i=0;i<f->count;i++)sax_cue(f->cue+i);
    for(unsigned i=0;i<8;i++)if(!sa_clock.mark[i].limit)sa_clock.mark[i].provider=NULL;
    bool stance=f->drawn&&(f->motion==181||f->motion==182);
    sax_hold(&sa_clock.ready,stance,5000+sax_bottle(),sax_at(SA_AT_BLADE),sa_clock.edge);
    /* Independent live handles in SlashAxe.updateSwordEffect and
     * updateBottleAwakeEffect. A hit creates neither of these effects. */
    sax_hold(&sa_clock.sword,f->drawn&&f->rail>=.5f,300+sax_bottle(),
             sax_at(SA_AT_BLADE),sa_clock.edge);
    sax_hold(&sa_clock.high,f->drawn&&f->high,(f->rail>=.5f?100:200)+sax_bottle(),
             sax_at(SA_AT_BLADE),sa_clock.edge);
    for(unsigned i=0;i<2;i++)sax_trail_point(sa_clock.trail+i);
}
