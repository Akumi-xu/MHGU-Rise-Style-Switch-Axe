#pragma once
/* Prepare immutable choices at asset binding. A frame with no activity
 * still advances its clocks, without a four-pass scan of 52 empty slots. */
typedef struct {float l,t,r,b;} SaxInk;
typedef struct {const ReTile *raw,*sprite;bool clasp,fine;} SaxSample;
typedef struct {unsigned first,n;} SaxSequence;
static struct {
    uint64_t pass[SA_FILES][4];
    SaxSequence seq[SA_FILES][23]; /* maximum checked in sax_bind */
    SaxSample samples[1024];
    SaxInk ink[RE_ATLAS_TILE_LIMIT];
} sax_plan;

static bool sax_visible(unsigned file,unsigned index,const ReLayer *l){
    if(re_field(l,RE_HIDDEN)||!re_field(l,RE_SPAWN)||!re_field(l,RE_LIFE))return false;
    if(re_field(l,RE_LENS)&&!(file==SA_SECONDARY&&(index==7||index==8)))return false;
    return true;
}
static const ReTile *sax_texture(const ReLayer *l,unsigned pattern){
    const ReTile *t=re_lookup(&sx.sheet,l,pattern);
    if(!t&&re_field(l,92))for(unsigned i=0;i<sx.sheet.n;i++){
        const ReTile *slot=sx.sheet.tiles+i;
        if(!strcmp((const char *)slot->row,"vfx/mtu/tex_0004_cm_04_0000.uvs"))return slot;
    }
    return t;
}
/* Bounds are relative to tile texel centres. Leave one fully transparent
 * texel beyond each opaque edge for bilinear filtering. Asymmetric margins
 * must move UV and position together, including for rotated billboards. */
static SaxInk sax_ink(const ReTile *tile){
    const uint8_t *row=tile->row;
    unsigned x=re_u(row+104),y=re_u(row+108),w=re_u(row+112),h=re_u(row+116);
    if(w<=2||h<=2)return (SaxInk){0,0,1,1};
    unsigned lo=w,hi=0,first=h,last=0;
    for(unsigned j=0;j<h;j++){
        const uint8_t *p=sx.sheet.pixels+4*((y+j)*sx.sheet.w+x);
        for(unsigned i=0;i<w;i++)if(p[4*i+3]){
            if(i<lo)lo=i;
            if(i>hi)hi=i;
            if(j<first)first=j;
            last=j;
        }
    }
    if(lo==w)return (SaxInk){0};
    return (SaxInk){(lo-(lo>0))/(w-1.f),(first-(first>0))/(h-1.f),
                    (hi+(hi+1<w))/(w-1.f),(last+(last+1<h))/(h-1.f)};
}
static SaxSample sax_pattern(unsigned file,const ReLayer *l,unsigned pattern){
    const uint8_t *vel=re_field(l,RE_VELOCITY);
    const ReTile *tile=sax_texture(l,pattern),*raw=tile;
    const ReTile *clasp=file==SA_SPARK||file==SA_RELOAD?
        re_companion(&sx.sheet,tile,0x10000000u):NULL;
    if(clasp)tile=clasp;
    const ReTile *fine=vel&&re_u(vel+68)==2?re_companion(&sx.sheet,tile,0x20000000u):NULL;
    return (SaxSample){raw,fine?fine:tile,clasp!=NULL,fine!=NULL};
}
static void sax_prepare_layers(void){
    memset(&sax_plan,0,sizeof sax_plan);
    bool seen[RE_ATLAS_TILE_LIMIT]={0};
    unsigned used=0;
    for(unsigned file=0;file<SA_FILES;file++)for(unsigned i=0;i<sx.fx[file].n;i++){
        const ReLayer *l=sx.fx[file].layer+i;
        if(!sax_visible(file,i,l))continue;
        const ReMesh *m=re_geometry(&sx.sheet,l);
        unsigned pass=m?(m->n==178?0:1):re_field(l,RE_NODES)?3:2;
        sax_plan.pass[file][pass]|=UINT64_C(1)<<i;
        if(pass!=2||(!re_field(l,RE_SPRITE)&&!re_field(l,221)))continue;
        const uint8_t *uv=re_field(l,RE_UV);
        unsigned n=uv?re_u(uv+12):1;
        if(!n||n>64||n>1024-used)continue;
        sax_plan.seq[file][i]=(SaxSequence){used,n};
        for(unsigned k=0;k<n;k++){
            SaxSample a=sax_pattern(file,l,k);
            sax_plan.samples[used++]=a;
            if(!a.sprite)continue;
            unsigned id=(unsigned)(a.sprite-sx.sheet.tiles);
            if(!seen[id]){sax_plan.ink[id]=sax_ink(a.sprite);seen[id]=true;}
        }
    }
    for(unsigned j=0;j<sx.sheet.n;j++)if(!seen[j])sax_plan.ink[j]=(SaxInk){0,0,1,1};
}
static SaxSample sax_pattern_at(unsigned file,const ReLayer *l,unsigned pattern){
    unsigned i=(unsigned)(l-sx.fx[file].layer);
    SaxSequence seq=sax_plan.seq[file][i];
    if(!seq.n)return sax_pattern(file,l,pattern);
    return sax_plan.samples[seq.first+(seq.n==1?0:pattern%seq.n)];
}
static void sax_card(ReVec pos,float width,float height,float angle,const ReTile *tile,uint32_t rgba){
    if(!tile||!(rgba&255u)||!(width>0&&height>0))return;
    const SaxInk box=sax_plan.ink[tile-sx.sheet.tiles];
    if(!(box.r>box.l&&box.b>box.t))return;
    ReDraw *d=&canvas.scratch;
    const ReView *v=&d->view;
    /* All four corners lie in the camera plane; project the centre once. */
    RmSceneVertexV1 center=re_vertex(v,pos,tile,0,0,rgba),q[4];
    if(!(center.clip[3]>v->near_z&&center.clip[3]<v->far_z))return;
    float sn=sinf(angle),cs=cosf(angle);
    for(unsigned k=0;k<4;k++){
        float u=k==1||k==2?box.r:box.l,y=k>=2?box.b:box.t;
        float dx=(u-.5f)*width,dy=(.5f-y)*height;
        q[k]=center;
        q[k].clip[0]+=v->sx*(dx*cs-dy*sn);
        q[k].clip[1]+=v->sy*(dx*sn+dy*cs);
        q[k].uv[0]+=tile->w*u;
        q[k].uv[1]+=tile->h*y;
    }
    re_quad(d,q);
}
