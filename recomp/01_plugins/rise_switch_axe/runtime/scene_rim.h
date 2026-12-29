#pragma once
#include "../../../06_tools/re_efx/weapon_rim.h"
#include "sa_rim.h"

/* Material-only event; no coloured replacement sprite or GU preset. */
static ReWeaponRim sa_rim;
static bool sax_rim_sample(float age,float out[3]){
    if(!(age>0&&age<sa_rim_keys[3][0]))return false;
    unsigned i=age<sa_rim_keys[1][0]?0:age<sa_rim_keys[2][0]?1:2;
    const float *a=sa_rim_keys[i],*b=sa_rim_keys[i+1];
    float u=(age-a[0])/(b[0]-a[0]);
    for(unsigned k=0;k<3;k++)out[k]=re_lerp(a[k+1],b[k+1],u);
    return true;
}
static void sax_rim_draw(const RmHostApi *api,unsigned camera){
    const SaxFrame *f=&sa_clock.f;
    if(!f->drawn||(f->motion!=164&&f->motion!=165)||!api->guest_read_u32||
        camera>UINT32_MAX-0x85c)return;
    const SaxEmitter *carrier=NULL;
    for(unsigned i=0;i<40;i++){
        const SaxEmitter *e=sa_clock.one+i;
        if(e->provider&&e->provider->file==SA_RELOAD&&e->provider->id==3&&
           e->serial==f->serial&&(e->provider->layers&2)){
            carrier=e;break;
        }
    }
    float key[3];
    if(!carrier||!sax_rim_sample(carrier->age,key))return;
    uint32_t actor=re_rim_word(api,camera,0x85c);
    if(!actor||actor>UINT32_MAX-0x23a4)return;
    uint32_t model=re_rim_word(api,actor,0x23a0);
    if(!model)return;
    unsigned used=canvas.indexed>0?canvas.nv:canvas.ni;
    unsigned budget=used<RM_SCENE_MAX_VERTICES_V1?RM_SCENE_MAX_VERTICES_V1-used:0;
    int n=re_weapon_rim(&sa_rim,api,sx.submit,&canvas.scratch.view,actor,model,
                         sa_rim_color,key[0],key[1],key[2],budget);
#ifdef SA_EFX_TRACE
    if(carrier->age<=4.f||((unsigned)carrier->age%9)==0){
        char line[240];
        snprintf(line,sizeof line,"[sax-rim] motion=%u f=%.2f age=%.2f blur=%.2f intensity=%.2f blend=%.5f path=%u submitted=%d nv=%u ni=%u budget=%u",
                 f->motion,f->frame,carrier->age,key[0],key[1],key[2],(unsigned)sa_rim.path,n,sa_rim.n,sa_rim.i,budget);
        api->log(api,n<0?2:1,line);
    }
    if(carrier->age<=1.5f&&!n){
        uint32_t res=re_rim_word(api,model,0xf0),parts=re_rim_word(api,res,0x74);
        unsigned nb=re_rim_word(api,res,0x68),nm=re_rim_word(api,res,0x78);
        ReRimTransform pose[RE_RIM_NB];
        char line[200];
        bool valid=re_rim_pose(api,model,res,pose,nb);
        snprintf(line,sizeof line,"[sax-rim] model nb=%u nm=%u stride=%u fmt=%08x ib=%u vb=%u pose=%u",
            nb,nm,re_rim_word(api,parts,8)>>16&255u,re_rim_word(api,parts,20),
            re_rim_word(api,res,0x90),re_rim_word(api,res,0x9c),valid);
        api->log(api,1,line);
    }
#else
    (void)n;
#endif
}
