#pragma once
#include "sa_return.h"
#include "scene_tether.h"

static void sax_trim(SaxReturn *b,float advance,float history){
    unsigned n=0;
    for(unsigned j=0;j<b->n;j++){
        SaxPoint pt=b->sample[j];
        pt.age+=advance;
        if(pt.age<history)b->sample[n++]=pt;
    }
    b->n=n;
}
static void sax_sample(SaxReturn *b,ReVec tip,bool force){
    unsigned n=b->n;
    if(n){
        ReVec delta=re_mad(tip,b->sample[n-1].pos,-1);
        if(re_dot(delta,delta)>340.f*340.f)n=0;
        else if(b->sample[n-1].age<.49f&&!force)return;
    }
    if(n==24){memmove(b->sample,b->sample+1,23*sizeof(SaxPoint));n--;}
    b->sample[n++]=(SaxPoint){tip,0};
    b->n=n;
}

#include "scene_wrap.h"

/* 00_9150. The scale keys contract a world path towards joint 12.
 * Track the actual pose, so the ribbon stays behind a running hunter. */
static void sax_return_step(void){
    const SaxFrame *f=&sa_clock.f;
    sax_tether_step(f);
    ReVec wrist=sax_vec(f->hand);
    sax_wrap_step(f);
    for(unsigned i=0;i<3;i++){
        SaxReturn *b=sa_clock.bug+i;
        float left=f->inbound[i];
        bool arrived=f->ready&(1u<<i);
        if(left>0.f&&(b->left<=0.f||left>b->left)){
            b->n=0;
            uint32_t seed=re_noise(++sa_clock.seed);
            b->heading=6.2831853f*re_rand(&seed);
        }
        float advance=left>0.f&&b->left>left?b->left-left:f->step;
        sax_trim(b,advance,11.f);
        b->left=left;
        if(left<=0.f&&!arrived)continue;
        float age=60.f-left;
        unsigned k=age>=29;
        float u=k?(age-29.f)/31.f:age/29.f;
        ReVec s=re_mix(sa_return_curve[k],sa_return_curve[k+1],re_smoothstep(u));
        const ReLayer *l=sx.fx[SA_RETURN].layer+1;
        const uint8_t *shape=re_field(l,RE_SHAPE);
        ReVec offset=re_vec(re_f(shape)*s.x*cosf(b->heading),re_f(shape+8)*s.y,
                             re_f(shape+16)*s.z*sinf(b->heading));
        ReVec tip=arrived?wrist:re_mad(wrist,offset,100.f);
        sax_sample(b,tip,arrived);
    }
    SaxEmitter *glow=&sa_clock.arrival;
    if(f->ready){
        static const SaxProvider response={.file=SA_RETURN,.scale=1.f,.layers=0x1fc};
        const SaxAxes world={{{1,0,0},{0,1,0},{0,0,1}}};
        *glow=(SaxEmitter){&response,wrist,world,60,120,0,re_noise(++sa_clock.seed),f->serial,true};
    }else if(glow->provider){
        glow->at=wrist;
        if((glow->age+=f->step)>=glow->limit)glow->provider=NULL;
    }
}

/* Follow the animated anchor once. The head and tail colours belong to
 * one ribbon, not two overlaid strips or extra synthetic tip sprites. */
static void sax_follow(const SaxReturn *b,const ReLayer *l,float fade,float span,float history){
    if(b->n<2||fade<=0||!sax_room(6*(b->n-1),6*(b->n-1)))return;
    const ReTile *tile=sax_texture(l,0);
    if(!tile)return;
    ReDraw *d=&canvas.scratch;
    ReVec pos[24];
    float alpha[24],width[24];
    ReVec head=re_rgb(sa_color[0]),tail=re_rgb(sa_color[1]);
    for(unsigned k=0;k<b->n;k++){
        float u=re_unit(b->sample[k].age/history);
        pos[k]=b->sample[k].pos;
        width[k]=re_lerp(sa_taper[0],sa_taper[1],re_unit(2*u));
        alpha[k]=fade*(1-u);
    }
    re_strip(d,pos,alpha,b->n,span,width,tail,tile,1,0);
    for(unsigned i=0;i<d->n;i++){
        unsigned seg=i/6;
        float u=re_unit((b->sample[seg].age+b->sample[seg+1].age)/history);
        d->vertices[i].rgba=re_color(re_mix(head,tail,u),(d->vertices[i].rgba&255)/255.f);
    }
    sax_flush(true);
}
static void sax_return_draw(void){
    sax_tether_draw(&sa_clock.f);
    sax_wrap_draw();
    float f=sa_clock.wrap.age;
    if(sa_clock.wrap.kind)
        sax_follow(&sa_clock.bag,sx.fx[SA_WRAP].layer+1,re_fade(f,SA_BAG_RISE,SA_BAG_HOLD,SA_BAG_FADE),
                   SA_BAG_SIZE,SA_BAG_RISE+SA_BAG_HOLD);
    for(unsigned i=0;i<3;i++){
        const SaxReturn *b=sa_clock.bug+i;
        sax_follow(b,sx.fx[SA_RETURN].layer+1,re_unit((60-b->left)/30),SA_RECALL_SIZE,11.f);
    }
}
