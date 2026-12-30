#include "scene_particles.h"
#include "scene_return.h"
#include "scene_rim.h"

static ReInstance sax_instance(const SaxEmitter *e,const ReLayer *l){
    const SaxProvider *p=e->provider;
    float scale=100.f*p->scale;
    ReVec pos=e->at;
    if(p->file==SA_VENT||p->file==SA_COMPRESS||p->file==SA_DIVE_JET||p->file==SA_COUNTER_JET){
        /* _j100 is 46.1 cm down the root. The four exhaust planes use
         * _j201_efc (-14,0,53), but the cone and flare use _j100. */
        const ReMesh *m=re_geometry(&sx.sheet,l);
        if(!m||m->n!=272)pos=re_mad(pos,sax_axis(e->axis,re_vec(14,0,-6.9f)),1);
    }
    const uint8_t *tr=re_field(l,RE_TRANSFORM);
    /* Both 40_0000 groups, 40_0010 and 10_0080 use _j004. Start at
     * that bone once, then apply the active layer's own local offset. */
    if(tr&&!re_field(l,RE_NODES))pos=re_mad(pos,sax_axis(e->axis,re_v3(tr)),scale);
    return (ReInstance){pos,pos,e->age,scale,e->seed,p->colors,p->table==SA_SHELL&&p->file!=SA_DIVE_CHARGE};
}
static ReVec sax_local(SaxAxes basis,ReVec world){
    return re_vec(re_dot(basis.a[0],world),re_dot(basis.a[1],world),re_dot(basis.a[2],world));
}
static void sax_bolt(const SaxEmitter *e,const ReLayer *l,ReInstance in,ReParticle ev,float gain){
    ReDraw *d=&canvas.scratch;
    const uint8_t *p=re_field(l,RE_PARENT),*b=re_field(l,RE_BOLT);
    if(!b)return;
    /* 40_0000 uses a group multiplier. The other arcs either carry
     * their own RGB or reference an independent Shell Color / Color1. */
    uint32_t raw=re_tint(l,&in.params,111,re_u(b+4));
    uint32_t group=e->provider->group_color;
    float rate=re_f(b+12),alpha=sax_opacity(raw)*sax_opacity(group)*gain;
    if(!(rate>0&&rate<=10000&&alpha>0))return;
    ReVec linear=sax_mul3(re_rgb(raw),re_rgb(group));
    ReVec color=sax_light(linear,rate),hot=sax_core(linear,rate);
    /* Only ParentOptions.RelationRot == (1,1,1) inherits the socket.
     * Render in local coordinates so both arc endpoints and their
     * camera-facing ribbons use the same live _j004 basis. */
    if(!p||re_u(p+12)!=1||re_u(p+16)!=1||re_u(p+20)!=1){
        re_bolt_palette(d,&sx.sheet,l,&in,ev,false,color,hot,alpha);
        return;
    }
    ReView saved=d->view;
    d->view.eye=sax_local(e->axis,re_mad(saved.eye,in.origin,-1));
    d->view.x=sax_local(e->axis,saved.x);
    d->view.y=sax_local(e->axis,saved.y);
    d->view.z=sax_local(e->axis,saved.z);
    in.attached=sax_local(e->axis,re_mad(in.attached,in.origin,-1));
    in.origin=re_vec(0,0,0);
    re_bolt_palette(d,&sx.sheet,l,&in,ev,false,color,hot,alpha);
    d->view=saved;
}
static void sax_lit_layer(const SaxEmitter *e,unsigned index,const ReLayer *l,SaxLight illumination){
    unsigned file=e->provider->file;
    const uint8_t *sp=re_field(l,RE_SPAWN),*life=re_field(l,RE_LIFE);
    ReDraw *d=&canvas.scratch;
    ReInstance in=sax_instance(e,l);
    if(re_field(l,RE_NODES)){
        if(file==SA_SLAM)in.scale*=.72f;
        re_nodes(d,&sx.sheet,l,&in);
        sax_plume(d,l,&in.params);
        float gain=file==SA_SLAM?.35f:in.impulse?.55f:.73f;
        for(unsigned i=0;i<d->n;i++){
            uint32_t c=d->vertices[i].rgba;
            d->vertices[i].rgba=(c&0xffffff00u)|(unsigned)((c&255u)*gain+.5f);
        }
        sax_flush_layer(l,true);
        return;
    }
    uint32_t base=re_noise(e->seed+(unsigned)l->id*4147u);
    const uint8_t *fixed=re_field(l,1);
    if(fixed&&re_u(fixed)>0&&re_u(fixed)<=8)base=re_noise(re_u(fixed+4+4*(e->seed%re_u(fixed))));
    uint32_t s=base;
    float age=e->age-re_frames(&s,sp+44);
    unsigned count=re_frames(&s,sp+8),cap=re_u(sp),loops=re_u(sp+36);
    if(age<0||!cap||!count||count>64)return;
    bool gpu=!!re_field(l,221),mesh=!!re_field(l,RE_MESH);
    if(re_field(l,RE_RIBBON)){re_streaks(d,&sx.sheet,l,&in,base,age,count);sax_flush_layer(l,true);return;}
    /* A zero interval on an infinite emitter restarts on particle expiry.
     * A finite single burst never restarts on that same field. */
    if(!loops&&!re_u(sp+16)&&!re_u(sp+20)){
        ReParticle first=re_event(life,base,0,0);
        if(first.life>0)age=fmodf(age,first.life);
    }
    if(gpu)cap=8;
    if(cap>32)cap=32;
    ReParticle recent[32];
    unsigned n=0;
    unsigned interval=re_u(sp+16);
    /* Seek through a long-held sword without resetting the one-shot
     * F50 glow or running out of ring-buffer slots on the 513th spark. */
    if(!loops&&interval&&interval==re_u(sp+20)){
        unsigned at=(unsigned)(age/interval);
        n=at>=cap?at+1-cap:0;
        age-=n*interval;
    }
    if(!loops&&interval&&interval<re_u(sp+20)&&
       (e==&sa_clock.sword||e==&sa_clock.ready)){
        /* Only two persistent random-interval layers exist. Cache the
         * prefix, behind the maximum lifetime. A retry sees the same
         * prefix and the same live births, even when frames are skipped. */
        __typeof__(sa_clock.seek[0]) *c=sa_clock.seek+(e==&sa_clock.ready);
        if(c->seed!=base||age<c->time)
            *c=(__typeof__(*c)){.seed=base,.state=s};
        while(age-c->time>128.f){
            c->time+=re_frames(&c->state,sp+16);
            ++c->next;
        }
        age-=c->time;n=c->next;s=c->state;
    }
    unsigned start=n;
    while(age>=0&&(!loops||n<loops)&&n-start<512){
        recent[n%cap]=re_event(life,base,n,age);
        n++;
        unsigned step=re_frames(&s,sp+16);
        if(!step)break;
        age-=step;
    }
    const uint8_t *sprite=re_field(l,RE_SPRITE);
    bool smoke=sprite&&re_f(sprite+12)<=1.f&&file!=SA_SECONDARY;
    bool bolt=!mesh&&!gpu&&!sprite&&re_field(l,RE_BOLT);
    unsigned begin=n-start>cap?n-cap:start;
    float living=0;
    if(bolt)for(unsigned j=begin;j<n;j++)living+=recent[j%cap].fade;
    for(unsigned j=begin;j<n;j++){
        ReParticle ev=recent[j%cap];
        /* GPU sparks have eight independent lifetimes per burst. */
        if((!gpu||file!=SA_COUNTER_FLASH)&&ev.fade<=0)continue;
        if(mesh)sax_mesh(e,index,l,in,ev,illumination);
        else if(gpu)sax_sparks(e,l,in,ev,count);
        else if(sprite)sax_sprite(e,l,in,ev,count,index,illumination);
        else if(bolt)sax_bolt(e,l,in,ev,sax_bolt_gain(file,illumination,fmaxf(0.f,living-ev.fade)));
        else if(re_field(l,29)||re_field(l,30))sax_filament(e,l,&in,ev,count);
    }
    if(!mesh)sax_flush_layer(l,!smoke);
}
/* Single-layer offline references have no neighbouring emitters. */
static inline __attribute__((unused)) void sax_layer(const SaxEmitter *e,unsigned index,const ReLayer *l){
    sax_lit_layer(e,index,l,sax_light_source(e));
}
static void sax_render_one(const SaxEmitter *e,unsigned pass,SaxLight light){
    const SaxProvider *p=e->provider;
    if(canvas.compact&&p->file==SA_RETURN&&pass<2)return;
    uint64_t layers=sax_plan.pass[p->file][pass]&p->layers;
    while(layers){
        unsigned i=(unsigned)__builtin_ctzll(layers);
        sax_lit_layer(e,i,sx.fx[p->file].layer+i,light);
        layers&=layers-1;
    }
}
static void sax_render(bool compact){
    sax_clear_canvas(compact);
    canvas.dense=compact&&sa_clock.f.high;
    const SaxEmitter *live[40+8+4];
    unsigned n=0;
    for(unsigned i=0;i<40;i++)if(sa_clock.one[i].provider)live[n++]=sa_clock.one+i;
    for(unsigned i=0;i<8;i++)if(sa_clock.mark[i].provider)live[n++]=sa_clock.mark+i;
    if(sa_clock.ready.provider)live[n++]=&sa_clock.ready;
    if(sa_clock.high.provider)live[n++]=&sa_clock.high;
    if(sa_clock.sword.provider)live[n++]=&sa_clock.sword;
    if(sa_clock.arrival.provider)live[n++]=&sa_clock.arrival;
    SaxLight light[sizeof live/sizeof live[0]];
    for(unsigned i=0;i<n;i++){
        light[i]=sax_light_source(live[i]);
        if(light[i].weight)for(unsigned j=0;j<i;j++)sax_share_light(light+i,light+j);
    }
    /* Preserve original pass order and original source order inside it. */
    for(unsigned pass=0;pass<4;pass++){
        if(pass==1){
            sax_arc(&sa_clock.trail[0]);
            sax_arc(&sa_clock.trail[1]);
        }
        for(unsigned i=0;i<n;i++)sax_render_one(live[i],pass,light[i]);
    }
    sax_return_draw();
}
static bool sax_valid_point(const float *v){
    return fabsf(v[0])<1.e6f&&fabsf(v[1])<1.e6f&&fabsf(v[2])<1.e6f;
}
static bool sax_valid_sample(const SaxFrame *f){
    if(f->count>24||!(f->step>=0&&f->step<=6)||!(f->frame>=0&&f->frame<100000))return false;
    if(f->ready>7||!sax_valid_point(f->hand)||!(fabsf(f->yaw)<7.f)||
       !(f->rail>=0&&f->rail<=1.001f))return false;
    if(f->strand>COUNTER_WRAP||f->cast>5||!(fabsf(f->wire_frame)<100000))return false;
    if(f->cast&&(!(f->age>=0&&f->age<=600)||!sax_valid_point(f->wrist)||!sax_valid_point(f->anchor)))return false;
    if(f->strand&&(!sax_valid_point(f->spine)||!(f->wrap_age>=0&&f->wrap_age<=180.f)))return false;
    for(unsigned i=0;i<3;i++)if(!(f->inbound[i]>=0&&f->inbound[i]<=60.001f))return false;
    for(unsigned i=0;i<12;i++)if(!sax_valid_point(f->joint[i]))return false;
    for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)if(!sax_valid_point(f->basis[j][k]))return false;
    for(unsigned i=0;i<f->count;i++){
        const SaxCue *q=f->cue+i;
        if(!(fabsf(q->offset)<10000&&fabsf(q->end)<10000)||!sax_valid_point(q->point))return false;
    }
    return true;
}
static unsigned sax_scene_service(const RmHostApi *api,unsigned op,uint32_t address,uint32_t camera){
    if(!sx.ok)return 0;
    if(op==SAX_RESET){memset(&sa_clock,0,sizeof sa_clock);return 1;}
    if(op!=SAX_DRAW||!address||!camera||camera>UINT32_MAX-0x30-sizeof(ReCamera))return 0;
    ReCamera view;
    if(api->guest_read_bytes(api,address,&sa_clock.f,sizeof sa_clock.f)||!sax_valid_sample(&sa_clock.f))return 0;
    sax_advance();sax_return_step();
    if(api->guest_read_bytes(api,camera+0x30,&view,sizeof view)||!re_begin(&canvas.scratch,&view))return 1;
    if(!sx.uploaded){
        ReAtlas *a=&sx.sheet;
        RmSceneAtlasV1 atlas={sizeof atlas,RM_SCENE_VERSION_V1,a->w,a->h,4*a->w*a->h,a->pixels};
        if(sx.atlas(api,&atlas)){
            api->log(api,2,"[rise-sa] EFX atlas unavailable, weapon layers skipped");
            sx.ok=false;return 0;
        }
        sx.uploaded=true;
    }
    canvas.span=re_depth_span(&canvas.scratch.view,sax_at(SA_AT_BODY),26.f);
    sax_render(false);
    if(!canvas.ni){sax_rim_draw(api,camera);return 1;}
    bool first=!canvas.indexed;
    if(canvas.overflow)sax_render(true);
    int rc=sax_submit(api,sx.submit);
    if(rc==1){
        canvas.indexed=-1;
        sax_render(false);
        if(canvas.overflow)sax_render(true);
        rc=sax_submit(api,sx.submit);
        if(rc)canvas.indexed=0;
    }
    if(!rc)sax_rim_draw(api,camera);
    if(first&&!rc)api->log(api,1,canvas.indexed>0?"[rise-sa] EFX indexed scene":"[rise-sa] EFX triangle scene");
#ifdef SA_EFX_TRACE
    static unsigned trace_peak;
    const SaxFrame *f=&sa_clock.f;
    for(unsigned k=0;k<f->count;k++){
        const SaxCue *q=f->cue+k;
        char note[192];
        snprintf(note,sizeof note,"[sax-key] motion=%u f=%.2f kind=%u id=%u ofs=%.2f end=%.1f rail=%.2f phial=%u",
            f->motion,f->frame,q->kind,q->id,q->offset,q->end,f->rail,f->phial);
        api->log(api,1,note);
    }
    if(f->count||rc||canvas.overflow||canvas.ni>trace_peak||((unsigned)f->frame%6u)==0){
        char line[288];
        snprintf(line,sizeof line,"[sax] motion=%u f=%.2f step=%.3f high=%u drawn=%u cues=%u v=%u i=%u compact=%u overflow=%u rc=%d strand=%u cast=%u wire=%u detach=%u arm=%.2f local=%u world=%u sword=%u",
            f->motion,f->frame,f->step,f->high,f->drawn,f->count,canvas.nv,canvas.ni,canvas.compact,canvas.overflow,rc,f->strand,f->cast,
            canvas.wire?1+sax_wire_stage(f->age):0,sa_clock.pull.kind&&sa_clock.pull.detach>=0,f->wire_frame,
            canvas.wrapped[0],canvas.wrapped[1],!!sa_clock.sword.provider);
        api->log(api,1,line);
        if(canvas.ni>trace_peak)trace_peak=canvas.ni;
    }
#endif
    return SAX_ACCEPTED|(!rc&&canvas.wire?SAX_DRAWN_WIRE:0);
}
