/* Only the synchronous equipment query sees a different slot/time. Do not
 * restart the hunter clip, simulate elapsed time, or touch its hit clock. */
#include "sa_mechanics.h"
static Call equip_next;
static bool sa_equipped(Word object,const struct SaRigClip *track){
    if(!track->slot)return false;
    /* Most axes use an empty wg08_00 base and put the real bank on
     * layer 1. Both layers are looked up by the native controller. */
    bool found=false;
    for(unsigned layer=0;layer<=0x100;layer+=0x100){
        Word p=invoke(0x953b10,object,layer+track->slot,0,0);
        if(!p)continue;
        if(U(p,8)!=track->frames||U(p,4)<SA_RIG_MIN||U(p,4)>SA_RIG_MAX)return false;
        Word marker=invoke(0x953b10,object,layer+sa_rig[151].slot,0,0);
        if(!marker||U(marker,8)!=sa_rig[151].frames||U(marker,4)!=U(p,4))return false;
        found=true;
    }
    return found;
}
#ifdef SA_PROBE
static int rig_local(Word root,Word joint,unsigned axis,unsigned point){
    float v=0.f;
    for(unsigned k=0;k<3;k++){
        float x=F(joint,point*16+4*k);
        if(point==3)x-=F(root,48+4*k);
        v+=x*F(root,axis*16+4*k);
    }
    return (int)(v*1000.f);
}
static int rig_component(Word parent,Word child,unsigned axis,unsigned col){
    float dot=0.f,len=0.f;
    for(unsigned k=0;k<3;k++){
        float v=F(parent,axis*16+4*k);
        dot+=v*F(child,col*16+4*k);
        len+=v*v;
    }
    return len>.01f?(int)(dot*10000.f/len):0;
}
static void trace_rig(Word object,Word a,unsigned mid,float f){
    Word count=U(object,0x490),pal=U(object,0x494),map=U(object,0x498);
    static unsigned known;
    if(!known++){
        for(unsigned j=0;j<4;j++){
            Word resource=U(object,0xf04+4*j);
            if(!resource)continue;
            Word op=invoke(0x953b10,object,(j<<8)+43,0,0);
            char n[65];for(unsigned i=0;i<64;i++)n[i]=BYTE(resource,8+i);
            n[64]=0;
            forge_log(1,"[rig-bank] layer=%u name=%s header=%x curves=%u frames=%u",j,n,op,op?U(op,4):0,op?U(op,8):0);
        }
    }
    if(!pal||!map||count<4||count>128){
        static unsigned shown;
        if(!shown++)forge_log(1,"[rig] no palette count=%u pal=%x map=%x",count,pal,map);
        return;
    }
    if(BYTE(map,0)>=count||BYTE(map,2)>=count||BYTE(map,3)>=count)return;
    Word root=pal+BYTE(map,0)*160+16,rail=pal+BYTE(map,2)*160+16,blade=pal+BYTE(map,3)*160+16;
    /* Additional GU-only mechanisms, measured in the actual parent space.
     * These five identifiers are the isolated test models, never used in play. */
    unsigned id=U(object,0x1380),child=count;
    if(count==5&&(id==142||id==27||id==31))child=BYTE(map,4);
    if(count==4&&(id==19||id==23))
        for(unsigned i=0;i<4;i++)if(i!=BYTE(map,0)&&i!=BYTE(map,2)&&i!=BYTE(map,3))child=i;
    if(child<count){
        Word parent=(id==23||id==31)?rail:blade,extra=pal+160*child+16;
        forge_log(1,"[rig-aux] %u %u %u %d %d %d %d %d",id,mid,(unsigned)(100*f),
            rig_component(parent,extra,0,0),rig_component(parent,extra,2,0),rig_component(parent,extra,1,1),
            rig_component(parent,extra,0,2),rig_component(parent,extra,2,2));
    }
    unsigned layer=H(object,0x4b4)==0xffff?0x140:0;
    forge_log(1,"[rig] %u %u %u %u %u %u %u %d %d %d %d %d %d %d %d",combat.node->id,mid,
        (unsigned)(100*f),H(object,0x4b4+layer),(unsigned)(100*F(object,0x4fc+layer)),count,U(a,0x3328),
        rig_local(root,rail,0,3),rig_local(root,rail,2,3),rig_local(root,rail,0,2),rig_local(root,rail,2,2),
        rig_local(root,blade,0,3),rig_local(root,blade,2,3),rig_local(root,blade,0,2),rig_local(root,blade,2,2));
}
#endif
static const struct SaRigClip *current_rig(Word a){
    unsigned mid=combat.node->mid;
    if(combat.node->id==3986)return sa_rig+1;
    if(mid<sizeof sa_rig/sizeof *sa_rig&&sa_rig[mid].slot)return sa_rig+mid;
    return sa_rig+(U(a,0x3328)?17:1);
}
float sa_rail_fraction(Word a){
    if(!owns_ground(a))return U(a,0x3328)?1.f:0.f;
    const struct SaRigClip *track=current_rig(a);
    Word model=U(a,0x23a0);
    float f=F(a,0x500);
    if(model&&U(model,0x30)==a){
        if(H(model,0x5f4)==0x100+track->slot)f=F(model,0x63c);
        else if(H(model,0x4b4)==track->slot)f=F(model,0x4fc);
    }
    f=!(f>0.f)?0.f:f>track->frames-1.f?track->frames-1.f:f;
    unsigned i=(unsigned)f;
    const uint8_t *rail=sa_rail+track->offset+i;
    float weight=rail[0];
    if(i+1<track->frames)weight+=(rail[1]-weight)*(f-i);
    return weight*(1.f/255.f);
}
static Word equipment(Word object,Word a,Word c,Word d){
    if(a&&a==grip_owner&&object&&object==U(a,0x23a0)&&U(object,0x30)==a&&(sa_back_motion(a)||hit_folded(a)))
        return folded_query(equip_next,object,a,c,d);
    if(a&&a==grip_owner&&object&&object==U(a,0x23a0)&&U(object,0x30)==a&&(idle_grip(a)||hit_grip(a))){
        uint16_t slot=H(a,0x4b4);
        H(a,0x4b4)=U(a,0x3328)?0x514:0x501;
        Word result=equip_next(object,a,c,d);
        H(a,0x4b4)=slot;
        return result;
    }
    if(!grip_motion(a)||object!=U(a,0x23a0))return equip_next(object,a,c,d);
    uint16_t clip=H(a,0x4b4);
    float f=F(a,0x500);
    /* reload_end reuses hunter 121 with an explicit Common 1 override.
     * Ordinary axe attack 178 has no unique track even though PLW aliases 124. */
    const struct SaRigClip *track=current_rig(a);
    if(sa_equipped(object,track)){
        H(a,0x4b4)=0x500+track->slot;
        F(a,0x500)=!(f>0.f)?0.f:f>track->frames-1.f?track->frames-1.f:f;
    }else{
        H(a,0x4b4)=U(a,0x3328)?0x514:0x501;
        F(a,0x500)=0.f;
    }
    Word result=equip_next(object,a,c,d);
    H(a,0x4b4)=clip;
    F(a,0x500)=f;
#ifdef SA_PROBE
    trace_rig(object,a,combat.node->mid,f);
#endif
    return result;
}
