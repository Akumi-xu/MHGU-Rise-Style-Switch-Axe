#pragma once
#include "scene_protocol.h"
#include "scene_draw.h"

enum { SA_EDGE,SA_EDGE_ALT,SA_SKILL,SA_EXPLOSION,SA_DIVE_CHARGE,SA_DIVE_BLAST,
       SA_COUNTER_READY,SA_COUNTER_FLASH,SA_COUNTER_HIT,SA_COUNTER_JET,SA_COUNTER_TRAIL,
       SA_SECONDARY,SA_SPARK,SA_RELOAD,SA_OVERDRIVE,SA_VENT,SA_COMPRESS,SA_SWEEP,
       SA_DIVE_JET,SA_HIT,SA_SLAM,SA_WAITING,SA_FROST,SA_RETURN,SA_WRAP,SA_FILES,SA_PROVIDERS=145 };
enum { SA_AT_BODY=1,SA_AT_HINGE,SA_AT_BLADE,SA_AT_LOCK,SA_AT_NOZZLE,SA_AT_VENT,
       SA_AT_ELECTRIC,SA_AT_AXE,SA_AT_SURGE,SA_AT_TIP };
enum { SA_MOT,SA_PRG,SA_SHELL };
static const char *const sax_names[SA_FILES]={
    "00_0000","00_0001","05_0000","10_0000","10_0050","10_0060","10_0080",
    "10_0081","10_0082","10_0083","10_0084","20_0000","30_0000","30_0001",
    "40_0000","40_0001","40_0002","40_0003","40_0004","40_0010","50_0000",
    "cm_05_0030","cm_00_0520","cm_00_9150","cm_00_9110"
};
typedef struct {
    unsigned table,id,file;
    float scale;
    ReParams colors;
    uint32_t group_color;
    uint64_t layers;
    ReVec rotation;
    float detach,width;
} SaxProvider;
static struct {
    RmSceneAtlasFnV1 atlas;
    RmSceneSubmitFnV1 submit;
    void *data[SA_FILES+2];
    ReEfx fx[SA_FILES],powder;
    ReAtlas sheet;
    const ReTile *pull[7];
    SaxProvider providers[SA_PROVIDERS];
    bool ok,uploaded;
} sx;
static const SaxProvider *sax_find(unsigned table,unsigned id){
    for(unsigned i=0;i<SA_PROVIDERS;i++){
        const SaxProvider *p=sx.providers+i;
        if(p->id==id&&p->table==table)return p;
    }
    return NULL;
}
static void sax_free(const RmHostApi *api){
    for(unsigned i=0;i<SA_FILES+2;i++){
        if(sx.data[i])api->asset_free(sx.data[i]);
        sx.data[i]=NULL;
    }
    memset(sx.pull,0,sizeof sx.pull);
    sx.ok=sx.uploaded=false;
}
/* 9110 alone carries Transform3DExpression (14). Keep the original
 * immutable bytes; interpret just this layout without teaching the
 * shared reader to skip unknown records in unrelated weapons. */
static bool sax_read_wrap(ReEfx *fx,const void *bytes,unsigned len){
    ReCursor r={bytes,len};
    const uint8_t *h=re_get(&r,48);
    if(!h||memcmp(h,"efxr",4)||re_u(h+4)!=1||re_u(h+8)!=4||re_u(h+12)!=39||
       re_u(h+16)!=1||re_u(h+20)||re_u(h+24)||re_u(h+28)||re_u(h+32)||
       re_u(h+36)||re_u(h+40)!=3||re_u(h+44)||!re_get(&r,45))return false;
    memset(fx,0,sizeof *fx);
    if(!re_entry(&r,fx->action,true)||!re_entry(&r,fx->layer,false))return false;
    const ReAttr *child=re_record(fx->action,RE_CHILD);
    if(!child||child->length<=4||!re_read(&sx.powder,child->data+4,child->length-4,RE_EFX_VERSION)||
       sx.powder.n!=1)return false;
    const uint8_t *hdr=re_get(&r,16);
    if(!hdr||re_u(hdr+12)!=13)return false;
    ReLayer *bag=fx->layer+1;
    bag->id=(int32_t)re_u(hdr);bag->n=13;
    for(unsigned i=0;i<bag->n;i++){
        const uint8_t *row=re_get(&r,8);
        if(!row)return false;
        ReAttr *a=bag->attr+i;
        a->type=re_u(row);a->data=r.p;
        if(a->type==14){
            const uint8_t *p=re_get(&r,112);
            if(!p||i!=4||re_u(p)!=2||re_u(p+8)||re_u(p+40)!=68||
               re_u(p+44)!=1||re_u(p+48)!=6||re_u(p+52)!=2589222962u)return false;
        }else if(!re_payload(&r,a->type))return false;
        a->length=(unsigned)(r.p-a->data);
    }
    if(!re_field(bag,14)||!re_field(bag,120)||!re_entry(&r,fx->layer+2,false)||
       !re_entry(&r,fx->layer+3,false)||r.left!=8||re_u(r.p)||re_u(r.p+4))return false;
    fx->n=4;fx->actions=1;
    return true;
}
static bool sax_bind(unsigned file){
    const ReEfx *fx=sx.fx+file;
    static const uint8_t counts[SA_FILES]={2,2,11,10,5,10,3,7,10,8,2,23,4,13,6,11,8,2,8,3,6,8,22,9,4};
    if(fx->n!=counts[file])return false;
    if((file==SA_WRAP||file==SA_RETURN)&&!re_field(fx->layer+1,RE_SHAPE))return false;
    if(file==SA_WRAP){
        const ReLayer *dust=sx.powder.layer;
        const uint8_t *sp=re_field(dust,RE_SPAWN),*gpu=re_field(dust,221);
        const uint8_t *pt=re_field(fx->layer+1,120);
        if(!pt||re_u(pt)!=3||re_u(pt+4)||re_u(pt+8)||!gpu||re_u(gpu)!=64||
           !sp||re_u(sp+8)!=4||re_u(sp+12)!=8||re_u(sp+16)!=1||
           !re_field(dust,RE_VELOCITY)||!re_field(dust,RE_LIFE)||!re_field(dust,RE_SHAPE)||
           !re_lookup(&sx.sheet,dust,0))return false;
    }
    if(file==SA_WRAP)for(unsigned k=2;k<4;k++){
        const ReLayer *l=fx->layer+k;
        const uint8_t *sp=re_field(l,RE_SPAWN),*parent=re_field(l,RE_PARENT);
        const ReTile *tile=re_lookup(&sx.sheet,l,0);
        ReSurface mat;
        if(!sp||re_u(sp)!=5||re_u(sp+16)!=8||re_u(sp+44)!=8||
           !parent||parent[36]!=3-k||!re_field(l,RE_LIFE)||!re_field(l,RE_SHAPE)||
           !tile||!re_surface(&mat,l,re_vertex_map(&sx.sheet,tile),0,0))return false;
    }
    for(unsigned i=0;i<fx->n;i++){
        const ReLayer *l=fx->layer+i;
        const uint8_t *spawn=re_field(l,RE_SPAWN),*life=re_field(l,RE_LIFE);
        if(!spawn||re_field(l,RE_HIDDEN))continue;
        if(re_field(l,RE_LENS)&&!re_field(l,66)&&!(file==SA_SECONDARY&&(i==7||i==8)))continue;
        if(!life||re_u(spawn)>1024||re_u(spawn+8)>512||re_u(spawn+12)>512||re_u(spawn+36)>256)return false;
        for(unsigned k=0;k<6;k++)if(re_u(life+4*k)>60000)return false;
        for(unsigned k=0;k<2;k++)if(re_u(spawn+16+4*k)>60000||re_u(spawn+44+4*k)>60000)return false;
        const uint8_t *uv=re_field(l,RE_UV);
        if(uv){
            unsigned frames=re_u(uv+12);
            if(!frames||frames>64||re_u(uv+8)>65535)return false;
            for(unsigned k=0;k<frames;k++)if(!re_lookup(&sx.sheet,l,k))return false;
        }else if(re_field(l,RE_NODES)||re_field(l,RE_BOLT)||re_field(l,RE_SPRITE)||
                 (re_field(l,29)&&!re_field(l,92))||re_field(l,30)||re_field(l,66))return false;
        if(re_field(l,RE_MESH)){
            const ReMesh *mesh=re_geometry(&sx.sheet,l);
            const ReTile *tile=re_lookup(&sx.sheet,l,0);
            if(!tile||!mesh)return false;
            /* A partial overwrite with an old 5 x 3 atlas must not send
             * the new 7 x 3 UVs through a different set of seams. */
            if(mesh->n==63&&(!re_vertex_map(&sx.sheet,tile)||
                 re_u(tile->row+112)!=672||re_u(tile->row+116)!=288))return false;
        }
    }
    return true;
}
static bool sax_providers(const uint8_t *p,unsigned length){
    if(length!=20+44*SA_PROVIDERS||memcmp(p,"SAP4",4)||re_u(p+4)!=SA_PROVIDERS||
       re_u(p+8)!=1124845316||re_u(p+12)!=353890559||re_u(p+16)!=3)return false;
    for(unsigned i=0;i<SA_PROVIDERS;i++){
        const uint8_t *row=p+20+44*i;
        SaxProvider *a=sx.providers+i;
        a->id=row[0]+256u*row[1];a->table=row[2];a->file=row[3];a->scale=re_f(row+8);
        int group=(int32_t)re_u(row+4);
        if(a->file>=SA_FILES||a->table>SA_SHELL||!(a->scale>0&&a->scale<=4))return false;
        const ReEfx *fx=sx.fx+a->file;
        if(group< -1||group>=(int)fx->groups)return false;
        a->colors=(ReParams){{re_u(p+8),re_u(p+12)},{re_u(row+12),re_u(row+16)}};
        a->group_color=re_u(row+20);
        a->rotation=re_v3(row+24);a->detach=re_f(row+36);a->width=re_f(row+40);
        if(!(a->detach>=-1&&a->detach<=600&&a->width>0&&a->width<=4))return false;
        for(unsigned k=0;k<3;k++)if(!(fabsf(re_f(row+24+4*k))<=6.284f))return false;
        uint64_t used=0;
        for(unsigned k=0;k<fx->groups;k++)used|=fx->group[k];
        a->layers=(~used|(group<0?0:fx->group[group]));
        /* Avoid playing the water-surface copy of a fire splash on land. */
        if(a->file==SA_SECONDARY)a->layers&=~(UINT64_C(1)<<re_u(p+16));
    }
    return true;
}
#include "scene_plan.h"
static void sax_load(const RmHostApi *api){
    sx.atlas=(RmSceneAtlasFnV1)sa_optional(api,"rm_native_scene_atlas_v1");
    sx.submit=(RmSceneSubmitFnV1)sa_optional(api,"rm_native_scene_submit_v1");
    if(!sx.atlas||!sx.submit||!api->asset_read||!api->asset_free){
        api->log(api,1,"[rise-sa] EFX unavailable; skipping weapon visuals");return;
    }
    char path[64];
    for(unsigned i=0;i<SA_FILES+2;i++){
        int len=0;
        if(i<SA_FILES)snprintf(path,sizeof path,"efx/%s.efx.2818730",sax_names[i]);
        else snprintf(path,sizeof path,"efx/%s",i==SA_FILES?"textures.rxa":"providers.bin");
        if(api->asset_read(api,path,sx.data+i,&len)||len<=0)goto fail;
        if(i<SA_FILES){
            if(i==SA_WRAP){
                if(!sax_read_wrap(sx.fx+i,sx.data[i],(unsigned)len))goto fail;
            }else if(!re_read(sx.fx+i,sx.data[i],(size_t)len,RE_EFX_VERSION))goto fail;
        }else if(i==SA_FILES){
            if(!re_atlas(&sx.sheet,sx.data[i],(size_t)len)||sx.sheet.m!=6||!sax_wrap_lod(sx.sheet.mesh+5)||
               !sax_lod(sx.sheet.mesh+1,canvas.flare,false)||!sax_lod(sx.sheet.mesh+2,canvas.jet,true))
                goto fail;
        }else if(!sax_providers(sx.data[i],(unsigned)len))goto fail;
    }
    for(unsigned i=0;i<sx.sheet.n;i++){
        const ReTile *t=sx.sheet.tiles+i;
        const uint8_t *row=t->row;
        if(re_u(row+96)==160&&re_u(row+100)<7&&
           !strncmp((const char*)row,"vfx/provider/epv_pl/epv_pl-cm/epvs-prg_0004_pl-cm_64_0000.pfb.17",96))
            sx.pull[re_u(row+100)]=t;
    }
    for(unsigned k=0;k<7;k++)if(!sx.pull[k]){snprintf(path,sizeof path,"hunter wire %u",k);goto fail;}
    for(unsigned i=0;i<SA_FILES;i++)if(!sax_bind(i)){
        snprintf(path,sizeof path,"bind %s",sax_names[i]);goto fail;
    }
    sax_prepare_layers();
    sx.ok=true;
    api->log(api,1,"[rise-sa] EFX 2818730 loaded, 25 scenes / 145 providers / 6 meshes");
    return;
fail:
    sax_free(api);
    char why[128];snprintf(why,sizeof why,"[rise-sa] weapon effects skipped, invalid or missing %s",path);
    api->log(api,2,why);
}
