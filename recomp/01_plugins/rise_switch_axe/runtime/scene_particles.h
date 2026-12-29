#pragma once
#include "scene_mesh.h"

static void sax_arc(const SaxTrail *t){
    if(!t->provider||t->n<2)return;
    const ReLayer *l=sx.fx[t->provider->file].layer+1;
    const uint8_t *poly=re_field(l,66),*r=poly?poly:re_field(l,29),*life=re_field(l,RE_LIFE);
    const ReTile *tile=sax_texture(l,0);
    if(!tile||!r||!life)return;
    float rise=(float)re_u(life),keep=(float)re_u(life+8),fade=(float)re_u(life+16);
    float duration=rise+keep+fade;
    uint32_t raw=re_u(r+4);
    if(!poly&&t->provider->file==SA_EDGE&&!sax_vector(l,&t->provider->colors,53,&raw))return;
    /* The ordinary sword uses the white, half-alpha base ribbon.
     * 150:0 is Color1, not the current phial. The blue MOT sweeps use
     * their own colour and alpha, separate from their distortion pass. */
    ReVec rgb=poly?sax_light(re_rgb(raw),re_f(r+12)):
                   sax_display(re_mul(re_rgb(raw),re_f(r+12)));
    float opacity=sax_opacity(raw);
    RmSceneVertexV1 last[2];
    ReDraw *d=&canvas.scratch;
    unsigned drawn=0;
    for(unsigned k=0;k<t->n;k++){
        if(canvas.compact&&(k&1)&&k+1<t->n)continue;
        const SaxTrailPoint *s=t->samples+k;
        float u=re_unit(s->age/duration);
        float gate=re_fade(s->age,rise,keep,fade)*opacity;
        /* Until a full strip exists its oldest vertex is still in the
         * opaque middle of the UV. The same happens at the other end
         * after emission stops. Taper both cuts by age, not sample count. */
        float edge=fminf(duration*.25f,3.f);
        gate*=re_smoothstep((t->samples[0].age-s->age)/edge);
        if(t->end>0&&sa_clock.f.frame>=t->end)
            gate*=re_smoothstep((s->age-t->samples[t->n-1].age)/edge);
        ReVec delta=re_mad(s->tip,s->root,-1);
        float len=sqrtf(re_dot(delta,delta));
        if(len<1||len>460)continue;
        /* Keep the original root offset for the two wide sweeps. For
         * the fine PRG ribbon use its authored width at the moving tip. */
        ReVec base,tip;
        if(poly){
            float extent=re_f(poly+36)*100.f;
            base=s->root;tip=re_mad(base,delta,extent/len);
        }else{
            float width=100.f*(t->provider->file==SA_EDGE?re_f(r+32):t->provider->width);
            tip=s->tip;base=re_mad(tip,delta,-fminf(width/len,.85f));
            gate*=.58f;
        }
        RmSceneVertexV1 a=re_vertex(&d->view,base,tile,0,u,re_color(rgb,gate*.38f));
        RmSceneVertexV1 b=re_vertex(&d->view,tip,tile,1,u,re_color(rgb,gate));
        if(drawn++){
            RmSceneVertexV1 strip[]={last[0],last[1],b,a};
            re_quad(d,strip);
        }
        last[0]=a;last[1]=b;
    }
    sax_flush_layer(l,true);
}
/* 188 is AngularVelocity3D (80 bytes) in the local 2818730 files. All
 * samples of a streak use one birth seed. Frame skips and compact retries
 * therefore leave the same orbit instead of drawing a new random ray. */
static ReVec sax_orbit(const uint8_t *a,uint32_t seed,float t,float units){
    float radius=re_range(&seed,a+8);
    float dr=re_range(&seed,a+16);
    float angle[3];
    for(unsigned k=0;k<3;k++)angle[k]=re_range(&seed,a+28+8*k);
    for(unsigned k=0;k<3;k++)
        angle[k]+=re_series(re_range(&seed,a+52+8*k),re_f(a+76),t);
    SaxRotation rot=sax_rotation(sax_vec(angle));
    /* Relative angular speed is per second. The counter contracts around
     * Cog. Hinge and cartridge sparks expand away from the moving joint. */
    float travel=re_series(dr,re_f(a+24),t)/60.f;
    float length=(re_u(a)&4)?(radius/60.f+travel):fmaxf(0,radius-travel);
    return re_rotate(re_vec(0,0,length*units),rot.s,rot.c);
}
static void sax_filament(const SaxEmitter *e,const ReLayer *l,const ReInstance *in,ReParticle ev,unsigned count){
    const uint8_t *r=re_field(l,29),*line=re_field(l,30);
    const ReTile *tile=sax_texture(l,0);
    if(!tile||(!r&&!line))return;
    ReVec rgb;
    if(line){
        uint32_t group=e->provider->group_color;
        rgb=sax_light(sax_mul3(re_rgb(re_u(line+4)),re_rgb(group)),re_f(line+12));
        /* The glow is a real 1.3 m RibbonLength. Its pivot and direction
         * are local to the animated _j004 joint, including the -90° X turn. */
        const uint8_t *tr=re_field(l,RE_TRANSFORM);
        if(!tr)return;
        SaxRotation turn=sax_rotation(re_v3(tr+12));
        ReVec axis=re_vec(re_f(line+84),re_f(line+92),re_f(line+100));
        axis=sax_axis(e->axis,re_rotate(axis,turn.s,turn.c));
        if(!re_normalize(&axis))return;
        float len=in->scale*re_f(line+56),pivot=re_unit(re_f(line+72));
        ReVec path[3];float alpha[3],taper[3];
        float opacity=ev.fade*re_unit(sax_opacity(re_u(line+4))*sax_opacity(group)*re_f(line+24));
        for(unsigned k=0;k<3;k++){
            path[k]=re_mad(in->origin,axis,(k*.5f-pivot)*len);
            alpha[k]=opacity;
            taper[k]=re_f(line+128+4*k);
        }
        re_strip(&canvas.scratch,path,alpha,3,in->scale*re_f(line+32)*re_f(line+40),taper,rgb,tile,0,1);
        return;
    }
    rgb=sax_light(re_rgb(re_u(r+4)),re_f(r+12));
    const uint8_t *spin=re_field(l,188),*v=re_field(l,RE_VELOCITY),*shape=re_field(l,RE_SHAPE);
    if(!spin&&!v)return;
    bool waiting=e->provider->file==SA_WAITING;
    for(unsigned j=0;j<count&&j<32;j++){
        uint32_t s=re_noise(ev.seed+2399u*(j+1));
        float a=6.283185f*re_rand(&s),slope=2*re_rand(&s)-1;
        ReVec dir=sax_axis(e->axis,re_direction(a,slope));
        float radius=shape?re_lerp(re_f(shape),re_f(shape+4),re_rand(&s)):0;
        float speed=v?re_range(&s,v+28):0,drag=v?re_range(&s,v+36):0;
        float gravity=v?re_range(&s,v+72):0;
        float span=fminf(ev.age,(float)re_u(r+64));
        ReVec path[4];float alpha[4];
        for(unsigned k=0;k<4;k++){
            float t=ev.age-span*(3-k)/3.f;
            ReVec point=in->origin;
            if(spin)point=re_mad(point,sax_axis(e->axis,sax_orbit(spin,s,t,in->scale)),1);
            if(v){
                float reach=radius+re_series(speed,drag,t)/60.f;
                point=re_mad(point,waiting?re_vec(0,1,0):dir,reach*in->scale);
                point.y-=.5f*in->scale*9.8f*gravity*t*t/3600.f;
            }
            path[k]=point;
            float u=1.f-k/3.f;
            float head=(re_u(r+76)>>24)/255.f,tail=(re_u(r+80)>>24)/255.f;
            alpha[k]=ev.fade*re_lerp(head,tail,re_unit(u/fmaxf(re_f(r+88),.001f)));
        }
        /* Conserve the integrated coverage of the authored .02/.03
         * translucent streak when rasterising on the small GU viewport. */
        float taper[]={re_f(r+104),re_f(r+100),re_f(r+100),re_f(r+96)};
        float width=in->scale*re_f(r+32)*re_f(r+40)*re_f(r+24);
        re_strip(&canvas.scratch,path,alpha,4,width,taper,rgb,tile,0,1);
    }
}
static void sax_sparks(const SaxEmitter *e,const ReLayer *l,ReInstance in,ReParticle ev,unsigned count){
    const uint8_t *gpu=re_field(l,221),*b=re_field(l,RE_SPRITE),*v=re_field(l,RE_VELOCITY);
    const uint8_t *shape=re_field(l,RE_SHAPE);
    if(!v||(!gpu&&!b))return;
    uint32_t packed;
    bool counter=gpu&&e->provider->file==SA_COUNTER_FLASH;
    if(gpu){
        packed=re_u(gpu+12);
        if(counter&&!sax_vector(l,&in.params,222,&packed))return;
    }else packed=re_tint(l,&in.params,22,re_u(b+4));
    ReVec rgb=sax_light(re_rgb(packed),gpu?re_f(gpu+20):re_f(b+12));
    for(unsigned i=0;i<count&&i<64;i++){
        float fade=counter?re_event(re_field(l,RE_LIFE),ev.seed,i,ev.age).fade:ev.fade;
        if(fade<=0)continue;
        uint32_t s=re_noise(ev.seed+2399u*(i+1));
        const ReTile *tile=sax_pattern_at(e->provider->file,l,s).raw;
        float a=6.283185f*re_rand(&s),y=2*re_rand(&s)-1;
        ReVec dir=re_direction(a,y);
        float radius=shape?re_lerp(re_f(shape),re_f(shape+4),re_rand(&s)):0;
        if(gpu&&shape&&re_u(shape+24)==2){
            /* The counter's 64 sparks occupy a thin cylinder, not a
             * flattened random sphere. Use the authored radial interval. */
            float y0=re_lerp(re_f(shape+8),re_f(shape+12),re_rand(&s));
            dir=re_direction(a,0);
            dir.y=y0/fmaxf(radius,.001f);
        }
        dir=sax_axis(e->axis,dir);
        float speed=re_range(&s,v+28),drag=re_range(&s,v+36),g=re_range(&s,v+72);
        float reach=radius+re_series(speed,drag,ev.age)/60.f;
        ReVec point=re_mad(in.origin,dir,in.scale*reach);
        point.y-=.5f*in.scale*9.8f*g*ev.age*ev.age/3600.f;
        float size=gpu?re_f(gpu+44)*re_f(gpu+48):re_f(b+28)*re_f(b+32);
        float width=in.scale*re_clip(size,.014f,.065f);
        re_spark(&canvas.scratch,tile,point,dir,width,width*2.1f,rgb,fade*.77f*sax_opacity(packed),false);
    }
}
static void sax_sprite(const SaxEmitter *e,const ReLayer *l,ReInstance in,ReParticle ev,unsigned count,
                       unsigned layer,SaxLight illumination){
    const uint8_t *b=re_field(l,RE_SPRITE),*uv=re_field(l,RE_UV),*vel=re_field(l,RE_VELOCITY);
    if(!b||!uv)return;
    unsigned file=e->provider->file;
    if(vel&&count>=12&&(file==SA_SPARK||file==SA_RELOAD)){
        sax_sparks(e,l,in,ev,count);
        return;
    }
    bool explosion=file==SA_EXPLOSION||file==SA_DIVE_BLAST||file==SA_COUNTER_HIT;
    bool flash=(file==SA_COUNTER_FLASH&&(layer==1||layer==2))||(file==SA_WAITING&&layer==7)||
               (file==SA_HIT&&layer==2)||(explosion&&layer==(file==SA_COUNTER_HIT?2u:1u));
    uint32_t color=re_tint(l,&in.params,22,re_u(b+4));
    ReVec rgb=re_rgb(color);
    float rate=re_f(b+12);
    if(rate>1&&(re_field(l,22)||file==SA_SPARK||file==SA_RELOAD||
                 file==SA_SECONDARY))rgb=sax_light(rgb,rate);
    else if(rate>1)rgb=re_sdr(rgb,rate>20?.19f:.07f);
    for(unsigned j=0;j<count&&j<64;j++){
        uint32_t s=re_noise(ev.seed+(j+1)*2317u);
        unsigned pattern=s;
        if(re_u(uv+12)>1&&(re_u(uv+24)&8))
            pattern=(unsigned)fminf(ev.age*re_clip(re_f(uv+16),0,64),re_u(uv+12)-1.f);
        SaxSample sample=sax_pattern_at(file,l,pattern);
        const ReTile *tile=sample.sprite;
        bool clasp=sample.clasp,fine=sample.fine;
        ReSpritePose pose=re_sprite_pose(b,re_field(l,RE_SCALE),ev.age,s);
        if(pose.size<=0||pose.x<=0||pose.y<=0)continue;
        ReVec local=re_vec(0,0,0);
        const uint8_t *shape=re_field(l,RE_SHAPE);
        if(shape){
            float a=6.283185f*re_rand(&s),y=2*re_rand(&s)-1;
            local=re_mul(re_direction(a,y),in.scale*re_lerp(re_f(shape),re_f(shape+4),re_rand(&s)));
        }
        local=re_billboard_motion(vel,local,re_vec(0,0,0),in.scale,ev.age,s);
        ReVec pos=re_mad(in.origin,sax_axis(e->axis,local),1);
        float opacity=(color>>24)/255.f*ev.fade;
        float width=pose.size*in.scale*pose.x,height=pose.size*in.scale*pose.y;
        /* Do not normalize smoke into luminous white. The full-size masks
         * were authored for RE's HDR composition and span up to 20 metres. */
        if(clasp){
            opacity*=.74f;
        }else if(file==SA_RETURN){
            /* The F60 streak is six metres wide before the authored camera
             * and HDR passes. Keep its centre at the wrist on GU's additive
             * pass, with a small core and the original timing of the aura. */
            /* Draw the three camera-facing cores on the near surface of
             * the glow. Keep the same projected centre and depth test.
             * Particles, ring and returning thread still use the wrist. */
            if(rate==20.f||rate>=100.f){
                const ReView *v=&canvas.scratch.view;
                ReVec ray=re_mad(pos,v->eye,-1.f);
                float depth=re_dot(v->z,ray);
                if(depth>v->near_z+48.f)
                    pos=re_mad(pos,ray,-fminf(43.f/depth,.13f));
            }
            if(rate>=350.f){
                width=fminf(width,118.f);height=fminf(height,12.f);
                opacity*=.76f;
            }else opacity*=rate>=100.f?.74f:rate<=1.f?.35f:.68f;
        }else if(explosion&&rate<=4){
            float extent=rate<=1?.48f:.35f;
            width*=extent;height*=extent;
            opacity*=rate<=1?.38f:.26f;
            if(rate<=1)rgb=re_mul(re_rgb(color),.45f);
        }else if(fine||explosion){
            /* Each spread sprite is itself a sheet of embers. A dozen
             * overlapping copies must not become a second, solid blast.
             * Preserve their individual scale curves and positions. */
            float extent=fine?(explosion?.31f:.21f):.33f;
            width*=extent;height*=extent;
            float tail=1.f-re_smoothstep((ev.age-7.f)/32.f);
            opacity*=(fine?.18f:.21f)*(.39f+.61f*tail);
        }else if(rate<=1){
            opacity*=.36f;
            rgb=re_mul(re_rgb(color),.49f);
        }
        if(flash)opacity*=sax_flash(file,layer,pos,ev.age,illumination,&width,&height);
        sax_card(pos,width,height,pose.angle,tile,re_color(rgb,opacity));
    }
}
