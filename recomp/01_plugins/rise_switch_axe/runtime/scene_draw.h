#pragma once
#define RE_ATLAS_TILE_LIMIT 384
#define RE_EFX_SAX_2818730
#include "../../../06_tools/re_efx/player.h"

/* Also compile with the original v17 SDK. The host rejects unknown flags
 * atomically. No API table slot, renderer callback or private export. */
#ifndef RM_SCENE_INDEXED_V1
#define RM_SCENE_INDEXED_V1 32u
#define RM_SCENE_MAX_INDICES_V1 (3u * RM_SCENE_MAX_VERTICES_V1)
typedef struct {
    RmSceneBatchV1 batch;
    float depth_span;
    uint32_t index_count;
    const uint16_t *indices;
} RmSceneIndexedV1;
#endif
_Static_assert(sizeof(RmSceneIndexedV1)==40,"indexed scene ABI");

typedef struct {
    unsigned nv,ni;
    RmSceneVertexV1 v[RM_SCENE_MAX_VERTICES_V1];
    uint16_t idx[RM_SCENE_MAX_INDICES_V1];
} SaxBatch;
typedef struct {
    /* Regular meshes have an alternate set of triangles through the same
     * source vertices. Never truncate a mesh or decimate the cartridge. */
    uint16_t index[576],src[144];
    unsigned n,nv;
} SaxLod;
typedef struct {
    ReDraw scratch;
    SaxBatch batch[2]; /* source over, additive */
    RmSceneVertexV1 plain[RM_SCENE_MAX_VERTICES_V1];
    ReSceneSupport support;
    SaxLod flare[2],jet[2],wrap[2];
    unsigned wrapped[2];
    unsigned nv,ni;
    int indexed;
    bool compact,dense,overflow,wire;
    float span;
} SaxCanvas;
static SaxCanvas canvas;

static unsigned sax_index(const uint8_t *p){return p[0]+256u*p[1];}
static bool sax_lod(const ReMesh *m,SaxLod out[2],bool jet){
    /* The flare is a 32 x 8 lathe. The four 3 x 16 jet sheets have
     * overlapping UV ranges and coincident vertices along the centre.
     * Preserve each connected component before sorting its UV grid. */
    unsigned nx=jet?16:33,ny=jet?17:9;
    if(m->n!=nx*ny||m->count!=(jet?1152u:1536u))return false;
    unsigned order[297],group[297];
    for(unsigned i=0;i<m->n;i++)group[i]=jet?i:0;
    if(jet)for(unsigned i=0;i<m->count;i+=3){
        unsigned a=group[sax_index(m->indices+i*2)];
        for(unsigned k=1;k<3;k++){
            unsigned b=group[sax_index(m->indices+(i+k)*2)];
            if(a!=b)for(unsigned j=0;j<m->n;j++)if(group[j]==b)group[j]=a;
        }
    }
    for(unsigned i=0;i<m->n;i++){
        float u=re_f(m->vertices+24*i+12),v=re_f(m->vertices+24*i+16);
        unsigned k=i;
        while(k){
            unsigned prev=order[k-1];
            if(group[prev]<group[i])break;
            const uint8_t *p=m->vertices+24*prev;
            float x=re_f(p+12);
            if(group[prev]==group[i]&&(x<u-.0001f||(fabsf(x-u)<.0001f&&re_f(p+16)<v)))break;
            order[k]=prev;k--;
        }
        order[k]=i;
    }
    for(unsigned i=1;i<m->n;i++){
        bool split=jet&&i%(4*ny)==0;
        if((group[order[i-1]]!=group[order[i]])!=split)return false;
        if(i%ny && fabsf(re_f(m->vertices+order[i-1]*24+12)-
                         re_f(m->vertices+order[i]*24+12))>.0001f)return false;
    }
    unsigned dx=jet?1:2;
    /* All levels include the vertex-alpha peak and both ends. The
     * coarser one shares the legacy budget with overlapping phial hits. */
    for(unsigned level=0;level<2;level++){
        SaxLod *lod=out+level;
        unsigned dy=2u<<level,rows=(ny-1)/dy+1;
        lod->n=lod->nv=0;
        for(unsigned x=0;x<nx;x+=dx){
            for(unsigned y=0;y<ny;y+=dy){
                if(lod->nv>=sizeof lod->src/sizeof *lod->src)return false;
                unsigned a=lod->nv++;
                lod->src[a]=(uint16_t)order[x*ny+y];
                if(x+dx>=nx||y+dy>=ny||(jet&&(x&3)==3))continue;
                unsigned b=a+rows;
                unsigned q[]={a,b,b+1,a,b+1,a+1};
                if(lod->n+6>sizeof lod->index/sizeof *lod->index)return false;
                for(unsigned k=0;k<6;k++)lod->index[lod->n++]=(uint16_t)q[k];
            }
        }
        if(lod->n!=((jet?576u:384u)>>level))return false;
    }
    return true;
}
/* 10_1303 has two independent crossed surfaces with split vertices
 * at seams. Reuse their authored positions, UVs and vertex alpha on
 * smaller batches. Never approximate them as screen-space spirals. */
static bool sax_wrap_lod(const ReMesh *m){
    if(m->n!=263||m->count!=768)return false;
    for(unsigned level=0;level<2;level++){
        SaxLod *out=canvas.wrap+level;
        out->nv=out->n=0;
        unsigned skip=2u<<level;
        for(unsigned face=0;face<2;face++)for(unsigned row=0;row<=64;row+=skip){
            unsigned pair[]={m->n,m->n};
            unsigned cell=face*384+(row<64?row:63)*6;
            for(unsigned k=0;k<6;k++){
                unsigned i=sax_index(m->indices+(cell+k)*2);
                if(i>=m->n)return false;
                const uint8_t *p=m->vertices+i*24;
                if(fabsf(re_f(p+16)-(.5f-row/64.f))<.0001f)
                    pair[re_f(p+12)>0]=i;
            }
            if(pair[0]>=m->n||pair[1]>=m->n)return false;
            unsigned a=out->nv;
            for(unsigned k=0;k<2;k++)out->src[out->nv++]=(uint16_t)pair[k];
            if(!row)continue;
            unsigned ids[]={a-1,a,a-2,a,a-1,a+1};
            for(unsigned k=0;k<6;k++)out->index[out->n++]=(uint16_t)ids[k];
        }
    }
    return true;
}
static void sax_clear_canvas(bool compact){
    canvas.wrapped[0]=canvas.wrapped[1]=0;
    canvas.compact=compact;canvas.overflow=canvas.wire=false;
    canvas.nv=canvas.ni=0;
    for(unsigned i=0;i<2;i++)canvas.batch[i].nv=canvas.batch[i].ni=0;
    canvas.scratch.n=0;
    canvas.scratch.overflow=false;
    canvas.scratch.compact=compact;
}
static bool sax_room(unsigned nv,unsigned ni){
    return nv<=RM_SCENE_MAX_VERTICES_V1-canvas.nv &&
           ni<=(canvas.indexed<0?RM_SCENE_MAX_VERTICES_V1:RM_SCENE_MAX_INDICES_V1)-canvas.ni;
}
/* Whole-triangle visibility. Reject only a shared clip half-space or
 * three zero alphas. Crossing edges, partly faded triangles, UV seams
 * and vertices on the clip boundary retain their original interpolation. */
static inline unsigned sax_out(const RmSceneVertexV1 *v){
    float x=v->clip[0],y=v->clip[1],w=v->clip[3];
    return (x < -w) | ((x > w)<<1) | ((y < -w)<<2) | ((y > w)<<3) |
           ((w<=0)<<4) | ((!(v->rgba&255u))<<5);
}
static void sax_triangles(bool add,const RmSceneVertexV1 *v,const ReMesh *mesh){
    SaxBatch *b=canvas.batch+add;
    const SaxLod *lod=NULL;
    if(canvas.compact||!sax_room(mesh->n,mesh->count)){
        if(mesh->n==297)lod=&canvas.flare[canvas.dense];
        if(mesh->n==272)lod=&canvas.jet[canvas.dense];
    }
    if(mesh->n==263&&(canvas.compact||canvas.indexed<0))
        lod=canvas.wrap+(canvas.compact||canvas.dense);
    unsigned n=lod?lod->n:mesh->count;
    unsigned nv=lod?lod->nv:mesh->n;
    if(!n||!nv)return;
    uint8_t outside[512];
    unsigned any=0,all=~0u;
    for(unsigned i=0;i<nv;i++){
        unsigned c=sax_out(v+(lod?lod->src[i]:i));
        outside[i]=(uint8_t)c;
        any|=c;all&=c;
    }
    if(all)return;
    if(!any&&sax_room(nv,n)){
        if(lod)for(unsigned j=0;j<nv;j++)b->v[b->nv+j]=v[lod->src[j]];
        else memcpy(b->v+b->nv,v,nv*sizeof(*v));
        for(unsigned j=0;j<n;j++){
            unsigned ix=lod?lod->index[j]:sax_index(mesh->indices+2*j);
            b->idx[b->ni++]=(uint16_t)(b->nv+ix);
        }
        b->nv+=nv;canvas.nv+=nv;canvas.ni+=n;
        return;
    }
    /* Index using the original vertex identities, not positions. Allocate
     * only vertices referenced by kept triangles. Roll back a partial
     * mesh on a full queue so that a retry cannot leave cut surfaces. */
    uint16_t remap[512];
    memset(remap,0,nv*sizeof(*remap));
    unsigned used=0,kept=0;
    for(unsigned j=0;j<n;j+=3){
        unsigned at[3];
        for(unsigned k=0;k<3;k++)at[k]=lod?lod->index[j+k]:sax_index(mesh->indices+2*(j+k));
        if(outside[at[0]]&outside[at[1]]&outside[at[2]])continue;
        if(!sax_room(used,kept+3)){canvas.overflow=true;return;}
        for(unsigned k=0;k<3;k++){
            unsigned i=at[k];
            if(!remap[i]){
                if(used>=RM_SCENE_MAX_VERTICES_V1-canvas.nv){canvas.overflow=true;return;}
                b->v[b->nv+used]=v[lod?lod->src[i]:i];
                remap[i]=(uint16_t)(++used);
            }
            b->idx[b->ni+kept++]=(uint16_t)(b->nv+remap[i]-1);
        }
    }
    b->nv+=used;canvas.nv+=used;b->ni+=kept;canvas.ni+=kept;
}
/* Sprite strips are consecutive triangles. Reuse shared corners locally.
 * Keep the same UV/color at a seam, even if its positions coincide. */
static void sax_flush(bool add){
    ReDraw *d=&canvas.scratch;
    SaxBatch *b=canvas.batch+add;
    canvas.overflow|=d->overflow;
    for(unsigned i=0;i+2<d->n;i+=3){
        const RmSceneVertexV1 *face=d->vertices+i;
        if(sax_out(face)&sax_out(face+1)&sax_out(face+2))continue;
        if(!sax_room(3,3)){canvas.overflow=true;break;}
        for(unsigned k=0;k<3;k++){
            const RmSceneVertexV1 *v=d->vertices+i+k;
            unsigned j=b->nv;
            for(unsigned n=1;n<=6&&n<=b->nv;n++)
                if(!memcmp(b->v+b->nv-n,v,sizeof *v)){j=b->nv-n;break;}
            if(j==b->nv){b->v[b->nv++]=*v;canvas.nv++;}
            b->idx[b->ni++]=(uint16_t)j;
        }
        canvas.ni+=3;
    }
    d->n=0;d->overflow=false;
}
/* A first rejected indexed batch has committed nothing. Rebuild once with
 * the old budget. Never replay a batch already accepted by this frame. */
static int sax_submit(const RmHostApi *api,RmSceneSubmitFnV1 submit){
    for(unsigned i=0;i<2;i++){
        SaxBatch *b=canvas.batch+i;
        if(!b->ni)continue;
        unsigned flags=RM_SCENE_TEXTURED_V1|(i?RM_SCENE_ADDITIVE_V1:0);
        float span=i?canvas.span:0;
        if(canvas.indexed>=0){
            unsigned extra=span>0?RM_SCENE_DEPTH_FADE_V1|RM_SCENE_SOFT_EDGE_V1:0;
            RmSceneIndexedV1 m={{sizeof m,RM_SCENE_VERSION_V1,flags|RM_SCENE_INDEXED_V1|extra,b->nv,b->v},
                                span,b->ni,b->idx};
            int rc=submit(api,&m.batch);
            if(rc)return canvas.indexed?-1:1;
            canvas.indexed=1;
        }else{
            for(unsigned k=0;k<b->ni;k++)canvas.plain[k]=b->v[b->idx[k]];
            RmSceneBatchV1 batch={sizeof batch,RM_SCENE_VERSION_V1,flags,b->ni,canvas.plain};
            if(re_submit_scene(&canvas.support,api,submit,&batch,span))return -1;
        }
    }
    return 0;
}

/* FadeByDepth is authored against the forward view distance in metres.
 * Evaluate just once as each source layer leaves the scratch buffer.
 * Mesh clipping, sampled scene depth and surface rims remain independent. */
static bool sax_camera_opacity(RmSceneVertexV1 *v,unsigned n,const float range[4]){
    unsigned any=0;
    for(unsigned i=0;i<n;i++){
        unsigned c=v[i].rgba;
        if(!(c&255u))continue;
        float fade=re_camera_fade(v[i].clip[3],range[0],range[1],range[2],range[3]);
        unsigned alpha=(unsigned)((c&255u)*fade+.5f);
        any|=alpha;
        v[i].rgba=(c&0xffffff00u)|alpha;
    }
    return any!=0;
}
static bool sax_layer_opacity(const ReLayer *l,RmSceneVertexV1 *v,unsigned n){
    if(!n)return false;
    const ReAttr *a=re_record(l,RE_CAMERA_FADE);
    if(!a||a->length!=16)return true;
    const uint8_t *p=a->data;
    float range[]={re_f(p),re_f(p+4),re_f(p+8),re_f(p+12)};
    return sax_camera_opacity(v,n,range);
}
static void sax_flush_layer(const ReLayer *l,bool add){
    ReDraw *d=&canvas.scratch;
    if(!sax_layer_opacity(l,d->vertices,d->n))d->n=0;
    sax_flush(add);
}
