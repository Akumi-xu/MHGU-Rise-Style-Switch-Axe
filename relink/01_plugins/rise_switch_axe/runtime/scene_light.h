#pragma once
/* SDR adaptation for the W08 additive pass. Keep the EPV colours and
 * authored FadeByDepth. The material response uses projected size and
 * the current luminous neighbours only; no previous-frame exposure. */
typedef struct {float x,y,r,close,overlap,weight;} SaxLight;
static float sax_depth_at(ReVec p){
    const ReView *v=&canvas.scratch.view;
    return re_dot(v->z,re_mad(p,v->eye,-1.f));
}
/* A metre at the emitter, as a fraction of view height. Wider camera
 * angles naturally need less compensation at the same GU distance. */
static float sax_close(float d){
    return re_smoothstep((50.f*canvas.scratch.view.sy/fmaxf(1.f,d)-.15f)/.34f);
}
/* Only an active luminous core can contribute extra load. In particular
 * a 110-frame shell handle may consist entirely of smoke after its burst.
 * Values here fit the SDR target; lifetimes follow the source EFX rows. */
static float sax_core_weight(const SaxEmitter *e,const ReLayer **source){
    unsigned file=e->provider->file,layer;
    float strength;
    switch(file){
    case SA_OVERDRIVE:
        layer=e->provider->layers&(1u<<2)?2:4;strength=.72f;break;
    case SA_HIT:layer=2;strength=.22f;break;
    case SA_COUNTER_FLASH:layer=1;strength=re_fade(e->age,0,0,16);break;
    case SA_WAITING:layer=7;strength=re_fade(e->age-8,8,0,30);break;
    case SA_SECONDARY:
        layer=e->age<20?1:18;
        strength=e->age<20?.27f*re_unit(e->age/20):re_fade(e->age-20,0,4,8);
        break;
    case SA_EXPLOSION:case SA_DIVE_BLAST:layer=8;strength=re_fade(e->age,0,8,8);break;
    case SA_COUNTER_HIT:layer=0;strength=re_fade(e->age,0,8,14);break;
    default:return 0;
    }
    if(!(strength>0)||!(e->provider->layers&(1u<<layer)))return 0;
    *source=sx.fx[file].layer+layer;
    return strength;
}
static SaxLight sax_light_source(const SaxEmitter *e){
    const ReLayer *source=NULL;
    float weight=sax_core_weight(e,&source);
    if(!source)return (SaxLight){0};
    const ReView *v=&canvas.scratch.view;
    ReVec delta=re_mad(e->at,v->eye,-1);
    float d=re_dot(v->z,delta);
    if(!(d>v->near_z&&d<v->far_z))return (SaxLight){0};
    /* This fade only estimates light reaching a neighbouring material.
     * The layer's own particle opacity is still faded once at submission. */
    weight*=re_layer_fade(source,d);
    if(!(weight>0.f))return (SaxLight){0};
    float q=.5f*v->sy/d;
    return (SaxLight){re_dot(delta,v->x)*q,re_dot(delta,v->y)*q,
                       q*64.f,sax_close(d),0,weight};
}
static void sax_share_light(SaxLight *a,SaxLight *b){
    if(!a->weight||!b->weight)return;
    float x=a->x-b->x,y=a->y-b->y,r=a->r+b->r;
    float d2=x*x+y*y;
    if(d2>=r*r)return;
    float overlap=1.f-re_smoothstep(d2/(r*r));
    a->overlap+=overlap*b->weight;
    b->overlap+=overlap*a->weight;
}
static float sax_bolt_gain(unsigned file,SaxLight light,float neighbours){
    /* The corona, middle stroke and core already share a sampling path.
     * Do not remove a stroke, change the hot colour, or touch a spark. */
    float load=light.overlap;
    switch(file){
    case SA_OVERDRIVE:
        return 1.f/(1.195f+.35f*light.close+.18f*neighbours+.18f*load);
    case SA_SECONDARY:case SA_COUNTER_HIT:
        return 1.f/(1.12f+.18f*light.close+.14f*neighbours+.16f*load);
    default:return 1.f;
    }
}
static float sax_shell_gain(unsigned file,SaxLight light){
    float close=light.close,load=light.overlap;
    switch(file){
    case SA_OVERDRIVE:return 1.f/(1.07f+.21f*close+.16f*load);
    case SA_HIT:return 1.f/(1.f+.08f*close+.27f*load);
    case SA_EXPLOSION:case SA_DIVE_BLAST:case SA_COUNTER_HIT:
        return 1.f/(1.055f+.28f*close+.15f*load);
    case SA_SECONDARY:return 1.f/(1.04f+.12f*close+.17f*load);
    default:return 1.f;
    }
}
/* Use a soft knee on the projected short side. It has unit slope at
 * the knee, keeps the aspect and centre, and does not widen a flash. */
static float sax_limit_card(float depth,float w,float h,float knee,float room){
    float side=.5f*canvas.scratch.view.sy*fminf(w,h)/fmaxf(depth,1.f);
    if(!(side>knee))return 1.f;
    float excess=side-knee;
    return (knee+room*excess/(excess+room))/side;
}
static float sax_flash(unsigned file,unsigned layer,ReVec pos,float age,
                       SaxLight light,float *w,float *h){
    float depth=sax_depth_at(pos),shrink=1,gain=1;
    float close=sax_close(depth);
    if(file==SA_COUNTER_FLASH&&(layer==1||layer==2)){
        /* 10_0081 contains two blue Cog sheets (16 / 12 frames) and
         * distinct spokes. Only the larger sheet survives frames 12–15. */
        float pair=re_unit(1.f-age/12.f);
        shrink=layer==1?sax_limit_card(depth,*w,*h,.255f,.13f)
                       :sax_limit_card(depth,*w,*h,.19f,.105f);
        gain=1.f/(1.14f+.20f*close+.21f*light.overlap+(layer==1?.36f:.56f)*pair);
    }else if(file==SA_WAITING&&layer==7){
        /* cm_05_0030 late halo. It also appears on an unconfirmed release. */
        shrink=sax_limit_card(depth,*w,*h,.57f,.245f);
        gain=1.f/(1.05f+.14f*close+.22f*light.overlap);
    }else if(file==SA_HIT&&layer==2){
        /* 40_0010:2 specifically excludes the phial tint. Keep it white. */
        gain=1.f/(1.f+.10f*close+.42f*light.overlap);
    }else if((file==SA_EXPLOSION&&layer==1)||(file==SA_DIVE_BLAST&&layer==1)||
             (file==SA_COUNTER_HIT&&layer==2)){
        shrink=sax_limit_card(depth,*w,*h,.73f,.33f);
        gain=1.f/(1.075f+.235f*close+.17f*light.overlap);
    }
    *w*=shrink;*h*=shrink;
    return gain;
}
