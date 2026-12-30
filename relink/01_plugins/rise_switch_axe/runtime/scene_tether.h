#pragma once
/* PlayerHunterWireObj program 160, single tether. 20/21 are successive
 * phases of one line, not a pair of simultaneous wirebugs. The anchor
 * comes from GU's physical solver, never from an estimated cast vector. */
typedef struct {uint32_t color;float width,spin,profile[5];} SaxTether;
typedef struct {
    uint32_t color;
    unsigned cap,min,max,loops,rise,min_hold,max_hold,min_fade,max_fade;
    float inner,outer,gain;
} SaxScatter;
#include "sa_pull.h"
static const float sax_wire_depth[7][4]={
#include "sa_wire_fade.h"
};
static void sax_flush_wire(unsigned slot,bool add){
    ReDraw *d=&canvas.scratch;
    if(!sax_camera_opacity(d->vertices,d->n,sax_wire_depth[slot]))d->n=0;
    sax_flush(add);
}

static unsigned sax_wire_stage(float age){
    return age<=SA_TRAVEL?0:age<=SA_TRAVEL+SA_TAUT?1:2;
}
static bool sax_at_detach(const SaxFrame *f,unsigned kind){
    unsigned mid=f->motion;
    switch(kind){
        case 1:return (mid==157||mid==166)&&f->wire_frame>=70;
        case 2:return (mid==164||mid==165)&&f->wire_frame>=52;
        case 3:return (mid==186||mid==187||mid==189||mid==190)&&f->wire_frame>=52;
        case 4:return mid==161&&f->wire_frame>=10;
        case 5:return mid==168&&f->wire_frame>=58;
        default:return false;
    }
}
static void sax_tether_step(const SaxFrame *f){
    SaxPull *p=&sa_clock.pull;
    if(!f->drawn){p->kind=0;return;}
    if(f->cast>=1&&f->cast<=5){
        ReVec tip=sax_vec(f->anchor);
        /* Cast 4 continues into 4232/4239 with the same attachment. A
         * replayed sample or a stalled animation cannot emit twice. */
        bool continued=f->cast==4&&f->motion==161&&f->age>=55;
        if(p->kind!=f->cast||p->detach>=0||(!continued&&p->serial!=f->serial)||
           f->age<p->age||f->age-p->age>8){
            *p=(SaxPull){.kind=f->cast,.seed=re_noise(f->serial*23+f->cast),.tip=tip,
                         .detach=-1,.age=f->age};
        }
        unsigned now=(unsigned)f->age;
        for(unsigned k=p->n?p->last+1:now;k<=now;k++){
            float u=p->n?re_unit((k-p->age)/fmaxf(.001f,f->age-p->age)):1.f;
            p->birth[k%32]=re_mix(p->tip,tip,u);
            if(p->n<32)p->n++;
        }
        p->serial=f->serial;p->last=now;p->age=f->age;p->tip=tip;
        return;
    }
    if(!p->kind)return;
    /* A deliberate detach emits 22 and 23 at the last solved anchor.
     * A forced exit, target loss or serial change cancels that right. */
    if(p->serial!=f->serial||f->cast||!sax_at_detach(f,p->kind)){
        p->kind=0;return;
    }
    p->age+=f->step;
    if(p->detach<0)p->detach=p->age;
    const SaxScatter *a=sa_scatter;
    if(p->age-p->detach>a->rise+a->max_hold+a->max_fade)p->kind=0;
}
static void sax_wire_motes(const SaxPull *p,unsigned phase){
    const SaxScatter *a=sa_scatter+phase;
    if(!sax_room(6*a->cap,6*a->cap))return;
    unsigned waves=phase?a->loops:p->n,total=0;
    float elapsed=phase?p->age-p->detach:p->age;
    ReVec color=re_sdr(re_rgb(a->color),.11f);
    for(unsigned k=0;k<waves&&total<a->cap;k++){
        unsigned tick=phase?k:p->last-k;
        float age=elapsed-tick;
        if(age<0)continue;
        ReVec center=phase?p->tip:p->birth[tick%32];
        uint32_t seed=re_noise(p->seed+tick*4931u+phase*2521u);
        unsigned count=a->min+seed%(1+a->max-a->min);
        for(unsigned j=0;j<count&&total<a->cap;j++,total++){
            if(canvas.compact&&j%4)continue;
            uint32_t s=re_noise(seed+j*139u);
            float hold=re_lerp(a->min_hold,a->max_hold,re_rand(&s));
            float fade=re_lerp(a->min_fade,a->max_fade,re_rand(&s));
            float gain=re_fade(age,a->rise,hold,fade);
            if(gain<=0)continue;
            ReVec origin=center;
            float y=2*re_rand(&s)-1,phi=6.2831853f*re_rand(&s);
            float r=sqrtf(1-y*y),radius=100.f*re_lerp(a->inner,a->outer,re_rand(&s));
            if(phase){
                float speed=sa_bugs[3]+sa_bugs[4]*(2*re_rand(&s)-1);
                float drag=sa_bugs[5]+sa_bugs[6]*(2*re_rand(&s)-1);
                radius+=speed*(100.f/60.f)*(1.f-powf(drag,age))/(1.f-drag);
            }else{
                /* Approximate the original GPU attraction in world space.
                 * Keep emitted motes at their own birth positions on a rush. */
                float force=sa_bugs[1]+sa_bugs[2]*(2*re_rand(&s)-1);
                float t=force*age/60.f;
                phi+=t;radius*=.77f+.23f*cosf(t);
                origin.y+=sa_bugs[0]*100.f*re_unit(t);
            }
            ReVec pos=re_mad(origin,re_vec(r*cosf(phi),y,r*sinf(phi)),radius);
            float span=2.6f+re_rand(&s)*2.6f;
            re_sprite(&canvas.scratch,pos,span,span,phi,sx.pull[3+phase],re_color(color,gain*a->gain));
        }
    }
    /* These two GPU layers carry BlendFlags 64. An additive white core
     * clips on bright GU floors, so retain the source hue by alpha blend. */
    sax_flush_wire(3+phase,false);
}
static void sax_tether_draw(const SaxFrame *f){
    const SaxPull *p=&sa_clock.pull;
    if(!p->kind)return;
    if(p->detach<0){
        ReVec start=sax_vec(f->wrist),delta=re_mad(p->tip,start,-1.f);
        float d2=re_dot(delta,delta);
        if(d2<4||d2>1000.f*1000.f||!sax_room(24,24))return;
        unsigned stage=sax_wire_stage(p->age);
        const SaxTether *m=sa_lines+stage;
        float width=m->width;
        /* 1300's orthogonal wings are reduced to a single camera-facing
         * cross section. Use the larger projected half-width as it rolls. */
        float spin=m->spin*(stage?p->age-SA_TRAVEL:p->age);
        width*=fmaxf(fabsf(cosf(spin)),fabsf(sinf(spin)));
        /* Keep a subpixel line visible in the 540p GU render target. */
        const ReView *view=&canvas.scratch.view;
        float z=re_dot(view->z,re_mad(re_mix(start,p->tip,.5f),view->eye,-1.f));
        width=fmaxf(width,fminf(3.5f,z/(205.f*fmaxf(view->sy,.001f))));
        float gain=stage?.92f:re_lerp(sa_travel[0],sa_travel[1],p->age/SA_TRAVEL);
        ReVec points[5];float alpha[5];
        for(unsigned i=0;i<5;i++){
            points[i]=re_mad(start,delta,i*.25f);alpha[i]=m->profile[i]*gain;
        }
        re_strip(&canvas.scratch,points,alpha,5,width,NULL,re_sdr(re_rgb(m->color),.53f),sx.pull[stage],1,0);
        sax_flush_wire(stage,true);
        canvas.wire=true;
    }
    sax_wire_motes(p,0);
    if(p->detach<0)return;
    sax_wire_motes(p,1);
    float age=p->age-p->detach;
    if(!sax_room(12,12))return;
    for(unsigned k=2;k<4;k++){
        const SaxScatter *a=sa_scatter+k;
        float fade=re_fade(age,a->rise,a->min_hold,a->min_fade);
        if(fade<=0)continue;
        float scale=k==2?1.f:1.f+sa_bugs[7]*(1.f-powf(sa_bugs[8],age))/(1-sa_bugs[8]);
        float span=(k==2?33.f:26.f)*scale;
        re_sprite(&canvas.scratch,p->tip,span,span,0,sx.pull[k+3],
                  re_color(re_rgb(a->color),fade*a->gain));
        sax_flush_wire(k+3,true);
    }
}
