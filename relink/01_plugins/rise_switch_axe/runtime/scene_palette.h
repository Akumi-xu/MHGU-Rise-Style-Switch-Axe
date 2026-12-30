#pragma once
/* Packed RE colour fields have R in the low byte. Keep colour multipliers
 * in the source domain until the last step; re_color writes host RRGGBBAA.
 * These SDR operators fit the original linear light to a UNORM atlas pass.
 * They are not the RE camera's HDR bloom or exposure calculation. */
static float sax_channel(float x){
    x=re_unit(x);
    return x<=.0031308f?12.92f*x:1.055f*powf(x,1.f/2.4f)-.055f;
}
static ReVec sax_display(ReVec c){
    return re_vec(sax_channel(c.x),sax_channel(c.y),sax_channel(c.z));
}
static ReVec sax_mul3(ReVec a,ReVec b){return re_vec(a.x*b.x,a.y*b.y,a.z*b.z);}
static float sax_peak(ReVec a){return fmaxf(a.x,fmaxf(a.y,a.z));}
static float sax_opacity(uint32_t packed){return (packed>>24)/255.f;}
static ReVec sax_light(ReVec linear,float rate){
    if(!(rate>0&&rate<=10000))return re_vec(0,0,0);
    return sax_display(re_mul(linear,rate/(1.f+rate*sax_peak(linear))));
}
static ReVec sax_core(ReVec linear,float rate){
    /* Compress the arc core logarithmically, using the same light and
     * energy as its edge. A dark or zero channel never turns white. */
    float peak=rate*sax_peak(linear);
    if(!(peak>0&&rate<=10000))return re_vec(0,0,0);
    float scale=peak/((1.f+peak)*log1pf(peak));
    return sax_display(re_mul(re_vec(log1pf(rate*linear.x),log1pf(rate*linear.y),
                                     log1pf(rate*linear.z)),scale));
}
/* RE 2818730 direct vector parameter. Only accept the single reference
 * expression in 53 (RibbonFollow) and 222 (GPU Billboard). Unsupported
 * expressions do not fall back to the yellow preview colour. */
static bool sax_vector(const ReLayer *l,const ReParams *p,unsigned type,uint32_t *out){
    const ReAttr *a=re_record(l,type);
    unsigned start=type==53?40:56;
    if(!a||a->length!=start+32||re_u(a->data)!=1||re_u(a->data+4)!=4)return false;
    const uint8_t *v=a->data+start;
    if(re_u(v)!=28||re_u(v+4)!=1||re_u(v+8)!=1||re_u(v+20)||
       re_u(v+24)!=4||re_u(v+12)!=re_u(v+28))return false;
    for(unsigned i=0;i<2;i++)if(re_u(v+12)==p->key[i]){*out=p->color[i];return true;}
    return false;
}
/* Only the seven shell plume layers with four direct, identical RGB
 * references are eligible. Keep each vertex's intensity, opacity and
 * position from re_nodes. Translate its relative whitening to an SDR
 * headroom between the authored colour and its own compressed core.
 * Fixed-colour elements and the counter's blue spokes are separate. */
static void sax_plume(ReDraw *d,const ReLayer *l,const ReParams *params){
    const uint8_t *node=re_field(l,RE_NODES);
    if(!d->n||!node||!re_field(l,135))return;
    uint32_t key=0;
    float rate=re_f(node+48);
    for(unsigned k=0;k<4;k++){
        uint32_t a=re_node_color(l,params,k,0)&0xffffff;
        uint32_t b=re_node_color(l,params,k,0xffffff)&0xffffff;
        if(a!=b||(k&&a!=key)||re_f(node+48+44*k)!=rate)return;
        key=a;
    }
    ReVec src=re_rgb(key);
    float hi=sax_peak(src),lo=fminf(src.x,fminf(src.y,src.z));
    if(!(hi>lo&&rate>0&&rate<=10000))return;
    float floor=sqrtf(lo/hi);
    ReVec edge=sax_light(src,rate),core=sax_core(src,rate);
    for(unsigned i=0;i<d->n;i++){
        uint32_t c=d->vertices[i].rgba;
        float r=c>>24,g=(c>>16)&255,b=(c>>8)&255;
        float top=fmaxf(r,fmaxf(g,b)),low=fminf(r,fminf(g,b));
        if(!top)continue;
        float mix=re_unit((low/top-floor)/(1.f-floor));
        ReVec rgb=re_mul(re_mix(edge,core,mix),top/255.f);
        d->vertices[i].rgba=re_color(rgb,(c&255)/255.f);
    }
}
