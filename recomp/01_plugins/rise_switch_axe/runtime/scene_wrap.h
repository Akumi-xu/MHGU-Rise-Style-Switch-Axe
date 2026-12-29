#pragma once
/* SlashAxe.callEffectAxeSwing and updateElementCounterHyperArmorEffect
 * both issue player program 100:4010 (Spine_01, cm_00_9110).
 * The mesh contains two crossed surfaces. Its two emitters differ by
 * ParticleUseLocal; a world birth must never chase a running hunter. */
static void sax_wrap_step(const SaxFrame *f){
    __typeof__(sa_clock.wrap) *w=&sa_clock.wrap;
    if(!f->strand){
        w->kind=0;
        sa_clock.bag.n=0;
        return;
    }
    bool success=w->kind==COUNTER_WRAP&&f->motion==185&&f->wrap_age>=w->age;
    if(w->kind!=f->strand||f->wrap_age<w->age||(w->serial!=f->serial&&!success)){
        memset(w,0,sizeof *w);
        w->seed=re_noise(++sa_clock.seed);
        w->kind=f->strand;
        sa_clock.bag.n=0;
    }
    w->serial=f->serial;
    const ReEfx *fx=sx.fx+SA_WRAP;
    ReVec mount=sax_vec(f->spine);
    float dt=f->wrap_age-w->age;
    w->age=f->wrap_age;
    for(unsigned j=0;j<2;j++){
        const ReLayer *l=fx->layer+2+j;
        const uint8_t *sp=re_field(l,RE_SPAWN);
        unsigned start=re_u(sp+44),interval=re_u(sp+16);
        while(w->age>=start+interval*w->next[j]){
            w->born[j][w->next[j]%5]=mount;
            w->next[j]++;
        }
    }
    SaxReturn *bag=&sa_clock.bag;
    sax_trim(bag,dt,SA_BAG_RISE+SA_BAG_HOLD);
    {
        const uint8_t *shape=re_field(fx->layer+1,RE_SHAPE);
        uint32_t seed=w->seed;
        /* Shape 2 is a horizontal circle. Here RangeZ is zero. */
        mount.x+=100.f*re_f(shape)*cosf(re_rand(&seed)*6.2831853f);
        /* PtLife runs the embedded emitter during the bag particle.
         * Interpolate births across fractional simulation steps. */
        while(w->ticks<SA_BAG_RISE+SA_BAG_HOLD+SA_BAG_FADE&&w->ticks<=w->age){
            float u=w->ticks&&dt>0?re_unit(1-(w->age-w->ticks)/dt):1;
            w->source[w->ticks++]=re_mix(w->previous,mount,u);
        }
        w->previous=mount;
        if(w->age<SA_BAG_RISE+SA_BAG_HOLD+SA_BAG_FADE)sax_sample(bag,mount,false);
    }
}
static void sax_wrap_mesh(unsigned j,const ReLayer *l,ReParticle ev,ReVec center){
    const ReMesh *mesh=re_geometry(&sx.sheet,l);
    const ReTile *tile=re_lookup(&sx.sheet,l,0);
    const uint8_t *b=re_field(l,RE_MESH),*shape=re_field(l,RE_SHAPE);
    if(!mesh||mesh->n!=263||!tile||!b||!shape||ev.fade<=0)return;
    ReSurface surf;
    if(!re_surface(&surf,l,re_vertex_map(&sx.sheet,tile),ev.seed,ev.age))return;
    uint32_t seed=ev.seed;
    /* The source is a spherical shell with [0, .5] m per axis. */
    float az=6.2831853f*re_rand(&seed);
    ReVec dir=re_direction(az,2*re_rand(&seed)-1);
    float r=re_rand(&seed);
    center.x+=dir.x*100.f*re_lerp(re_f(shape),re_f(shape+4),r);
    center.y+=dir.y*100.f*re_lerp(re_f(shape+8),re_f(shape+12),r);
    center.z+=dir.z*100.f*re_lerp(re_f(shape+16),re_f(shape+20),r);
    SaxRotation spin=sax_rotation(sax_spin(b,re_field(l,RE_ROTATE),&seed,ev.age));
    ReVec scale=sax_dimensions(b,re_field(l,RE_SCALE),&seed,ev.age,100.f);
    uint32_t color=re_u(b+4);
    ReVec rgb=re_rgb(color);
    float gain=(color>>24)/255.f*ev.fade*re_emission(&surf);
    RmSceneVertexV1 out[263];
    for(unsigned i=0;i<mesh->n;i++){
        const uint8_t *a=mesh->vertices+24*i;
        float u=re_f(a+12),v=re_f(a+16);
        /* Resolve subpixel geometry only along a connected UV edge,
         * with no second pass, no change to its centreline or lifetime. */
        ReVec raw=re_v3(a),mate=re_v3(mesh->vertices+24*mesh->opposite[i]);
        ReVec across=re_mad(raw,mate,-1.f);
        float width=sqrtf(re_dot(across,across))*scale.x;
        const ReView *view=&canvas.scratch.view;
        float depth=re_dot(view->z,re_mad(center,view->eye,-1.f));
        float pixel=depth/(270.f*fmaxf(view->sy,.001f));
        if(width>.0001f)raw=re_mad(raw,across,.5f*re_clip(1.5f*pixel/width-1,0,2));
        ReVec pos=re_mul(raw,re_vertex_displacement(&sx.sheet,&surf,u,v));
        pos=re_rotate(sax_mul3(pos,scale),spin.s,spin.c);
        float weight=surf.vertex_alpha?
            re_lerp(surf.minimum,surf.maximum,powf(a[23]/255.f,surf.alpha)):1.f;
        out[i]=re_vertex(&canvas.scratch.view,re_mad(center,pos,1),tile,
            re_unit(surf.u+surf.scale_u*u),re_unit(surf.v+surf.scale_v*v),re_color(rgb,gain*weight));
    }
    unsigned start=canvas.ni;
    if(sax_layer_opacity(l,out,mesh->n))sax_triangles(true,out,mesh);
    if(canvas.ni>start)canvas.wrapped[j]++;
}
static void sax_wrap_dust(void){
    const __typeof__(sa_clock.wrap) *w=&sa_clock.wrap;
    const ReLayer *l=sx.powder.layer;
    const uint8_t *gpu=re_field(l,221),*life=re_field(l,RE_LIFE),*shape=re_field(l,RE_SHAPE);
    const uint8_t *v=re_field(l,RE_VELOCITY),*sp=re_field(l,RE_SPAWN);
    const ReTile *tile=re_lookup(&sx.sheet,l,0);
    unsigned budget=re_u(gpu);
    for(unsigned wave=w->ticks;wave&&budget;wave--){
        unsigned tick=wave-1;
        float age=w->age-tick;
        if(age>=re_u(life+12)+re_u(life+20))break;
        uint32_t seed=re_noise(w->seed+tick*4931u);
        unsigned n=re_frames(&seed,sp+8);
        for(unsigned k=0;k<n&&budget;k++,budget--){
            ReParticle ev=re_event(life,seed,k,age);
            if(ev.fade<=0)continue;
            uint32_t s=ev.seed;
            float phi=6.2831853f*re_rand(&s);
            ReVec dir=re_direction(phi,2*re_rand(&s)-1);
            float radius=re_lerp(re_f(shape),re_f(shape+4),re_rand(&s));
            float speed=re_range(&s,v+28),drag=re_range(&s,v+36);
            ReVec pos=re_mad(w->source[tick],dir,100*(radius+re_series(speed,drag,age)/60));
            pos.y-=.5f*980.f*re_range(&s,v+72)*age*age/3600;
            ReVec color=re_mix(re_rgb(re_u(gpu+12)),re_rgb(re_u(gpu+16)),re_rand(&s));
            float size=re_f(gpu+48)*re_f(gpu+52);
            /* Small GPU particles are screen-facing in RibbonTf. Preserve
             * their local spawn/velocity and the original ALBA footprint. */
            float px=2*re_dot(canvas.scratch.view.z,re_mad(pos,canvas.scratch.view.eye,-1.f))/
                         (270.f*fmaxf(.001f,canvas.scratch.view.sy));
            float span=size*re_clip(px,1,6);
            re_sprite(&canvas.scratch,pos,span,span,phi,tile,re_color(color,ev.fade*re_f(gpu+20)/100));
        }
    }
    sax_flush_layer(l,false);
}
static void sax_wrap_draw(void){
    const __typeof__(sa_clock.wrap) *w=&sa_clock.wrap;
    if(!w->kind)return;
    sax_wrap_dust();
    const ReEfx *fx=sx.fx+SA_WRAP;
    for(unsigned j=0;j<2;j++){
        const ReLayer *l=fx->layer+2+j;
        const uint8_t *sp=re_field(l,RE_SPAWN);
        const uint8_t *life=re_field(l,RE_LIFE);
        bool follow=!!re_field(l,RE_PARENT)[36];
        unsigned a=w->next[j];
        for(unsigned k=a>5?a-5:0;k<a;k++){
            float t=w->age-(re_u(sp+44)+k*re_u(sp+16));
            ReParticle ev=re_event(life,re_noise(w->seed+l->id*4147u),k,t);
            if(ev.fade>0)sax_wrap_mesh(j,l,ev,follow?sax_vec(sa_clock.f.spine):w->born[j][k%5]);
        }
    }
}
