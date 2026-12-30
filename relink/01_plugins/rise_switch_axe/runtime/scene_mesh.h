#pragma once
#include "scene_clock.h"
#include "scene_palette.h"
#include "scene_light.h"

typedef struct {ReVec s,c;} SaxRotation;
typedef struct {float du,dv,su,sv,power,emission;} SaxVent;
static const SaxVent sax_vent[SA_FILES][11]={
#include "sa_vent.h"
};
static SaxRotation sax_rotation(ReVec v){
    return (SaxRotation){re_vec(sinf(v.x),sinf(v.y),sinf(v.z)),re_vec(cosf(v.x),cosf(v.y),cosf(v.z))};
}
static bool sax_sphere_surface(ReSurface *out,const ReLayer *layer,const ReTile *anim,
                               unsigned file,uint32_t seed,float age){
    if(file!=SA_EXPLOSION&&file!=SA_DIVE_BLAST&&file!=SA_COUNTER_HIT)
        return re_surface(out,layer,anim,seed,age);
    if(!anim)return false;
    /* All three two-texture bursts have identical MDF properties.
     * Generate these from the EFX and the missing slot 6 from MDF2.23. */
    *out=(ReSurface){
#include "sa_sphere.h"
        .animation=anim
    };
    uint32_t u=re_noise(seed+20*211u),v=re_noise(seed+21*211u);
    out->u=re_wrap(re_rand(&u));out->v=re_wrap(re_rand(&v));
    return true;
}
static ReVec sax_spin(const uint8_t *b,const uint8_t *anim,uint32_t *s,float age){
    float v[3];
    for(unsigned i=0;i<3;i++){
        v[i]=re_range(s,b+64+8*i);
        if(anim){
            float rate=re_range(s,anim+4+8*i);
            v[i]+=re_series(rate,re_range(s,anim+28+8*i),age);
        }
    }
    return sax_vec(v);
}
static ReVec sax_dimensions(const uint8_t *b,const uint8_t *anim,uint32_t *s,float age,float units){
    float v[4];
    for(unsigned i=0;i<4;i++){
        v[i]=re_range(s,b+(i?80+8*i:112));
        if(anim)v[i]+=re_series(re_range(s,anim+16*i),re_f(anim+16*i+8),age);
    }
    return re_mul(sax_vec(v+1),v[0]*units);
}
static ReVec sax_ejection(const SaxEmitter *e,const ReLayer *l,uint32_t *s,ReVec p,float scale,float age){
    const uint8_t *vel=re_field(l,RE_VELOCITY),*shape=re_field(l,RE_SHAPE);
    if(!vel)return p;
    /* Both acc031 emitters have ShapeType 0 and VelocityType 1. Sample
     * the source box once, in the basis captured at release. Keep world
     * up and gravity independent of the subsequent GU lock rotation. */
    if(shape&&re_u(shape+24)==0){
        ReVec born;
        born.x=re_range(s,shape);
        born.y=re_range(s,shape+8);
        born.z=re_range(s,shape+16);
        p=re_mad(p,sax_axis(e->axis,born),scale);
    }
    ReVec dir;
    dir.x=re_range(s,vel+4);
    dir.y=re_range(s,vel+12);
    dir.z=re_range(s,vel+20);
    if(re_u(vel+68)==1){
        ReVec sample=re_v3(vel+44);
        sample.x+=(re_rand(s)-.5f)*re_f(vel+56);
        sample.y+=(re_rand(s)-.5f)*re_f(vel+60);
        sample.z+=(re_rand(s)-.5f)*re_f(vel+64);
        /* GU adaptation: map the horizontal throw to the lock azimuth,
         * without tilting the authored vertical range into the ground. */
        ReVec x=e->axis.a[0];
        x.y=0;
        if(!re_normalize(&x))x=re_vec(1,0,0);
        dir=re_mad(dir,x,sample.x);
        dir=re_mad(dir,re_vec(-x.z,0,x.x),sample.z);
        dir.y+=sample.y;
        if(!re_normalize(&dir))return p;
    }
    float speed=re_range(s,vel+28),drag=re_range(s,vel+36),gravity=re_range(s,vel+72);
    p=re_mad(p,dir,re_series(speed*(scale/60.f),drag,age));
    p.y-=.5f*9.8f*scale*gravity*age*age/3600.f;
    return p;
}
static void sax_mesh(const SaxEmitter *e,unsigned layer,const ReLayer *l,ReInstance in,ReParticle ev,
                     SaxLight illumination){
    const ReMesh *mesh=re_geometry(&sx.sheet,l);
    const ReTile *tile=re_lookup(&sx.sheet,l,0);
    const uint8_t *b=re_field(l,RE_MESH),*tr=re_field(l,RE_TRANSFORM);
    if(!tile||!mesh||!b||ev.fade<=0)return;
    bool casing=mesh->n==178,sphere=mesh->n==63,jet=mesh->n==272;
    bool pressure=e->provider->file==SA_VENT&&layer==4;
    bool ring=e->provider->file==SA_RETURN;
    const ReView *view=&canvas.scratch.view;
    uint32_t seed=ev.seed;
    SaxRotation spin=sax_rotation(sax_spin(b,re_field(l,RE_ROTATE),&seed,ev.age));
    SaxRotation local=sax_rotation(tr?re_v3(tr+12):re_vec(0,0,0));
    ReVec scale=sax_dimensions(b,re_field(l,RE_SCALE),&seed,ev.age,in.scale);
    if(tr)scale=sax_mul3(scale,re_v3(tr+24));
    ReVec origin=in.origin;
    if(casing)origin=sax_ejection(e,l,&seed,origin,in.scale,ev.age);
    else if(e->provider->file==SA_VENT&&layer==5){
        ReVec zero=re_vec(0,0,0);
        ReVec shift=re_billboard_motion(re_field(l,RE_VELOCITY),zero,zero,in.scale,ev.age,seed);
        origin=re_mad(origin,sax_axis(e->axis,shift),1);
    }
#ifdef SA_EFX_TRACE
    if(casing&&!canvas.compact&&(ev.age<1.f||fmodf(ev.age,10.f)<1.f)){
        RmSceneVertexV1 center=re_vertex(view,origin,tile,0,0,0);
        char trace[150];
        snprintf(trace,sizeof trace,"[sax] acc031 age=%.1f clip=%.3f,%.3f depth=%.1f",
                 ev.age,center.clip[0]/center.clip[3],center.clip[1]/center.clip[3],center.clip[3]);
        host->log(host,1,trace);
    }
#endif
    ReSurface surf={0};
    if((sphere||pressure)&&!sax_sphere_surface(&surf,l,re_vertex_map(&sx.sheet,tile),
                                             e->provider->file,ev.seed,ev.age))return;
    uint32_t color=re_tint(l,&in.params,28,re_u(b+4));
    ReVec rgb=re_rgb(color);
    float gain=(color>>24)/255.f*ev.fade;
    if(sphere){
        /* PRG 100/200/300 use an EPV group multiplier on grey mesh
         * colours. Shell 200 uses separate Color1 and Color expressions. */
        uint32_t group=e->provider->group_color;
        rgb=sax_mul3(rgb,re_rgb(group));
        float rate=re_f(b+12)*surf.emission*powf(.35f,surf.power);
        rgb=sax_light(rgb,rate);
        gain*=sax_opacity(group)*re_emission(&surf)*sax_shell_gain(e->provider->file,illumination);
    }else if(ring){
        rgb=re_sdr(rgb,.46f);
        gain*=.68f;
    }else if(!casing){
        if(!pressure){
            if(layer>=11)return;
            const SaxVent *m=&sax_vent[e->provider->file][layer];
            if(!(m->su>0&&m->sv>0))return;
            uint32_t u0=re_noise(ev.seed+20*211u),v0=re_noise(ev.seed+21*211u);
            surf.scale_u=m->su;surf.scale_v=m->sv;
            surf.u=re_wrap(re_rand(&u0)+m->du*ev.age/60.f);
            surf.v=re_wrap(re_rand(&v0)+m->dv*ev.age/60.f);
            surf.power=m->power;surf.emission=m->emission;
        }
        /* BaseAlphaMap and VertexAnimMap have separate functions. Preserve
         * the layer's own colour; only compress HDR energy for the GU pass. */
        gain*=re_emission(&surf);
    }
    RmSceneVertexV1 v[512];
    ReVec light=re_vec(-.32f,.83f,.46f);
    for(unsigned j=0;j<mesh->n;j++){
        const uint8_t *a=mesh->vertices+24*j;
        ReVec p=re_v3(a),tint=rgb;
        float u=re_f(a+12),y=re_f(a+16),weight=a[23]/255.f;
        if(sphere){
            p=re_mul(p,re_vertex_displacement(&sx.sheet,&surf,u,y));
            u=(u*surf.scale_u+surf.u)/7.f;
            y=(y*surf.scale_v+surf.v)/3.f;
            weight=surf.vertex_alpha?re_lerp(surf.minimum,surf.maximum,powf(weight,surf.alpha)):1;
        }else if(ring){
            u+=.5f;y+=.5f;
        }else if(!casing){
            if(pressure)p=re_mul(p,re_vertex_displacement(&sx.sheet,&surf,u,y));
            /* Wrap once per particle, not per vertex. One UV seam inside
             * a triangle would otherwise turn into a long bright stripe. */
            u=(u*surf.scale_u+surf.u+(jet?1.f:0.f))/(jet?4.f:5.f);
            y=(y*surf.scale_v+surf.v)/(jet?5.f:2.f);
        }
        p=re_rotate(sax_mul3(p,scale),spin.s,spin.c);
        p=re_rotate(p,local.s,local.c);
        p=sax_axis(e->axis,p);
        if(casing){
            ReVec n=re_vec(a[20]/127.5f-1,a[21]/127.5f-1,a[22]/127.5f-1);
            n=sax_axis(e->axis,re_rotate(re_rotate(n,spin.s,spin.c),local.s,local.c));
            float sun=.55f+.45f*re_unit(re_dot(n,light));
            tint=re_vec(sun,sun,sun);
        }
        v[j]=re_vertex(view,re_mad(origin,p,1),tile,re_unit(u),re_unit(y),re_color(tint,weight*gain));
    }
    if(sax_layer_opacity(l,v,mesh->n))sax_triangles(!casing,v,mesh);
}
