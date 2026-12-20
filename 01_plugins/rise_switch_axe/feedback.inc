/* Imported on the common side so the actor, area, PEL and budget are shared.
 * All delayed world positions come from actual GU collision records. */
struct FeedbackKey {uint16_t mid,frame,type,id,end;};
#include "sa_feedback.h"
static Word sa_bank,sa_request_bank;
static Word audio_bank(void){
    if(sa_request_bank)return sa_request_bank;
    if(!sa_bank){
        Word m=FIELD(Word,base,0x2126a64);
        if(!m)return 0;
        typedef Word (*LoadSa)(Word,Word,const char*,Word);
        sa_bank=((LoadSa)(uintptr_t)FIELD(Word,FIELD(Word,m,0),0x30))(m,base+0x2124df0,"arc/forge/rise_sa_audio",1);
    }
    if(!sa_bank||(FIELD(uint8_t,sa_bank,0x50)&0x51)!=1)return 0;
    Word objects=FIELD(Word,sa_bank,0x64);
    for(unsigned i=0;objects&&i<FIELD(Word,sa_bank,0x68);i++){
        Word p=FIELD(Word,objects,i*4);
        if(p&&FIELD(Word,p,0)==base+0x1794210&&(FIELD(uint8_t,p,0x50)&0x51)==1&&
           wire_path_matches(p,"sound/se/forge/rise_sa/snd_sa")&&FIELD(Word,p,0x68)==SA_STOP+2){
            sa_request_bank=p;
            forge_log(1,"[rise-sa] audio bank ready count=%u",SA_STOP+2);
            break;
        }
    }
    return sa_request_bank;
}
#include "sa_mounts.h"
/* Independent owners: cancelling a thrust must not dim the next swap. */
enum { AMP_ARC=1, EDGE_LIGHT, FINISH_ARC, FINISH_LIGHT, STANCE_LIGHT, TARGET_LIGHT,
       BOOK_LIGHT=8, RETURN_LIGHT, LATCH_CORE, LATCH_SPARK, LATCH_ARC };
struct Light {
    struct SilkObject obj;
    unsigned mount,token,kind;
    float pos[4],life;
};
static struct {
    Word actor,area,manager;
    unsigned mid,index,last_strike;
    float riposte_phase;
    float glow_wait;
    unsigned glow_phase;
    bool gu_start;
    float blade_tail[2],book_age,cast_frame;
    unsigned cast_slot,cast_notes,variant;
    bool swapping,confirm;
    unsigned aiki_left,aiki_pose;
    bool veil_pending,veil_blue;
    unsigned veil_next;
    float veil_age;
    float f,marked;
    bool motor,stance,success_alt;
    struct Light lamps[18];
} av;
#include "sa_pad.h"
/* GU owns the finite one-shot and the user's motor switch. No sustained
 * command and no global stop that could cut off another game's cue. */
static struct {float left;unsigned rank,sent;} pad_sa;
static void sa_rumble(unsigned type,unsigned rank,float strength){
    Word a=av.actor;
    if(!type||!a||a!=ctx.actor||FIELD(uint8_t,a,ROLL_AREA)!=av.area||
       FIELD(int16_t,a,0x13d6)<=0||rank<=pad_sa.sent||
       (pad_sa.left>0.f&&rank<pad_sa.rank))return;
    Word sound=FIELD(Word,base,0x1896f5c),addr=FIELD(Word,base,0x183cbfc);
    if(!sound||!FIELD(uint8_t,sound,0x1c20)||!addr)return;
    Word pad=FIELD(Word,addr,0);
    if(!pad)return;
    const uint32_t *wave=sa_waves[type];
    const float gain[2]={strength,strength};
    call(0xbac628,pad,0,(Word)(uintptr_t)wave,(Word)(uintptr_t)gain);
    call(0xbac764,pad,0,0,0);
    pad_sa.sent=pad_sa.rank=rank;
    pad_sa.left=wave[2]*.075f; /* 200 Hz, four bytes per sample, 60 Hz simulation */
    forge_log(1,"[rise-sa] rumble=%u rank=%u mot=%u",type,rank,av.mid);
}
static Draw sa_native_sprite;
static const unsigned short light_uid[]={
#define RISE_WIRE(id,path,uid,count) uid,
#include "rise_shared_wire.h"
#undef RISE_WIRE
};
#include "mounts.inc"
static void play_sa(unsigned number,const float *world){
    Word a=av.actor,m=FIELD(Word,base,0x1896f5c);
    if(!m||!a||!audio_bank()||number>=SA_STOP+2)return;
    float pos[4]={0};
    if(world){for(unsigned k=0;k<3;k++)pos[k]=world[k];}
    else joint_at(a,number>=SA_STOP?BODY:HINGE,pos);
    typedef void (*PlaySa)(Word,unsigned,Word,unsigned,Word,const float*,Word);
    unsigned channel=FIELD(uint8_t,a,0x111a)?13:12;
    ((PlaySa)(uintptr_t)(base+0x4ee980))(m,channel,sa_request_bank,number,a,pos,a);
    if(number==SND_AXE_SWEEP||number==SND_SWORD_SWEEP)
        av.blade_tail[number==SND_SWORD_SWEEP]=22.f;
    forge_log(1,"[rise-sa] sound=%u mot=%u f=%u",number,av.mid,(unsigned)av.f);
}
static void motor(bool on){
    if(av.motor==on)return;
    av.motor=on;
    unsigned req=on?SND_MOTOR:SA_STOP;
    play_sa(req,0);
}
static void dim(struct Light *l){
    if(l->kind&&av.actor&&av.area==FIELD(uint8_t,av.actor,ROLL_AREA)&&av.manager==FIELD(Word,base,0x18509e8)&&av.manager==FIELD(Word,base,0x188a0d4))
        finish_silk(&l->obj);
    l->kind=0;
}
static void illuminate(unsigned kind,unsigned mount,float life,unsigned token,const float *pos){
    bool arc=mounted_model(kind);
    if(!av.actor||!(arc?native_model:sa_native_sprite)||!load_shared_wire()||shared_manager!=av.manager)return;
    struct Light *free=0;
    for(unsigned j=0;j<18;j++){
        struct Light *l=av.lamps+j;
        if(!l->kind){if(!free)free=l;continue;}
        if(token&&l->token==token){
            if(l->kind==kind&&l->life>4.f&&silk_child(&l->obj))return;
            dim(l);free=l;break;
        }
    }
    if(!free)return;
    free->mount=mount;free->life=life;free->token=token;
    if(pos)for(unsigned k=0;k<3;k++)free->pos[k]=pos[k];
    else joint_at(av.actor,mount,free->pos);
    free->obj=create_silk(av.actor,free->pos,light_uid[kind],kind);
    if(!free->obj.proof)return;
    free->kind=kind;
    forge_log(1,"[rise-sa] light=%u mot=%u f=%u mount=%u life=%u",kind,av.mid,(unsigned)av.f,mount,(unsigned)life);
}
/* Finite native GU accents. Use the hunter heading for sweeps and real
 * contact positions for bursts. Never allocate from inside a draw hook. */
static void accent(unsigned kind,const float *pos,float roll){
    if(!av.actor||!native_model||!load_shared_wire()||shared_manager!=av.manager)return;
    float at[3];
    if(!pos){joint_at(av.actor,BODY,at);pos=at;}
    emit_silk(av.actor,pos,light_uid[kind],kind,true,roll);
}
#include "w08_fx.inc"
static void stroke(unsigned row){
    /* Attached cuts flash on confirmed contact, not out at the tip
     * on each activation of the long weapon collider. */
    if(row==17||row==18)return;
    /* The first native sword action has already opened GU's channel.
     * The compression handoff uses axe form but still has a sword hit.
     * 13 is one insertion split into three overlapping colliders. */
    bool first=av.last_strike!=row;
    av.last_strike=row;
    if(row==14||row==16){
        w08_sword(true);
    }else if(first&&(FIELD(Word,av.actor,0x3328)||row==37)){
        /* The long discharge wind-up outlives the native opening arc.
         * Refresh once on insertion, not on its two collider resets. */
        if(!av.gu_start||row==13)w08_sword(false);
        av.gu_start=false;
    }
    if(row==37||row==58)accent(SW_SA_CRESCENT,0,0.f);
}
/* GU type-1 strips. Each segment is positioned on the current frame,
 * including on hit stop. There is no history of ordinary blade movement. */
enum { FIELD_COUNT=3 };
static struct {
    struct SilkObject obj;
    float age;
    bool live;
} filaments[FIELD_COUNT];
static bool field_valid(void){
    return av.actor&&av.actor==ctx.actor&&av.area==FIELD(uint8_t,av.actor,ROLL_AREA)&&
        av.manager==FIELD(Word,base,0x18509e8)&&av.manager==FIELD(Word,base,0x188a0d4);
}
/* MOT 151 has its own vibration track. Shell #2 and #5 can detonate
 * after a handoff. Key those impulses to the shell, never the next clip. */
static void (*sa_camera_next)(Word);
static struct { float age,life,hz,x,y; unsigned row; float z; unsigned curve; } impulse;
static void detonation_view(unsigned row){
    if(row==2)impulse=(__typeof__(impulse)){0,24,8,.24f,1.15f,2,0,0};
    else if(!impulse.life||impulse.row!=2||impulse.age>=6.f)
        impulse=(__typeof__(impulse)){0,18,10,.16f,.86f,5,0,0};
}
static void motion_view(unsigned mid,float before,float f){
    static const struct {
        unsigned short mid,frame; float life,hz,x,y,z; unsigned curve;
    } keys[]={
#include "sa_vibration.h"
    };
    if(f<=before)return;
    for(unsigned i=0;i<ARRAY_SIZE(keys);i++){
        const __typeof__(*keys) *q=keys+i;
        if(q->mid>mid)break;
        if(q->mid!=mid||before>=q->frame||f<q->frame)continue;
        /* Do not replace the much stronger delayed detonation on a handoff. */
        if(impulse.life&&impulse.row<10&&impulse.age<impulse.life*.65f)continue;
        impulse=(__typeof__(impulse)){0,q->life,q->hz,q->x,q->y,mid,q->z,q->curve};
        forge_log(1,"[rise-sa] vibration mot=%u f=%u",mid,q->frame);
    }
}
static bool sa_view_blocked(Word a,const float *from,const float *to){
    typedef unsigned (*Ray)(Word,const float*,const float*,unsigned,float*,float*,unsigned,unsigned);
    _Alignas(16) float hit[4]={0},normal[4]={0};
    if(((Ray)(uintptr_t)(base+0x49d00))(a,from,to,av.area,hit,normal,0,16)!=1)return false;
    float x=hit[0]-to[0],y=hit[1]-to[1],z=hit[2]-to[2];
    return x*x+y*y+z*z>36.f;
}
static void sa_camera(Word cam){
    sa_camera_next(cam);
    if(!impulse.life||!field_valid()||FIELD(Word,cam,0x85c)!=av.actor)return;
    float t=impulse.age,w=1.f-t/impulse.life;
    if(impulse.curve==1)w*=w;
    if(impulse.curve==2)w=1.f-hopper_sine((unsigned)((1.f-w)*16384.f));
    if(impulse.curve==3)w=w*w*w*w;
    w*=hopper_sine(16384u+(unsigned)(t*impulse.hz*(65536.f/60.f)));
    unsigned yaw=FIELD(uint16_t,cam,0x9e4);
    float x=14.f*impulse.x*w,z=14.f*impulse.z*w;
    float co=hopper_sine(yaw+16384u),si=hopper_sine(yaw);
    float d[3]={x*co+z*si,14.f*impulse.y*w,z*co-x*si};
    _Alignas(16) float eye[4]={0},next[4]={0},aim[4]={0};
    for(unsigned k=0;k<3;k++){
        eye[k]=FIELD(float,cam,0x40+k*4);
        next[k]=eye[k]+d[k];aim[k]=FIELD(float,cam,0x60+k*4)+d[k];
    }
    if(sa_view_blocked(av.actor,eye,next)||sa_view_blocked(av.actor,aim,next))return;
    for(unsigned k=0;k<3;k++){
        FIELD(float,cam,0x40+k*4)=next[k];FIELD(float,cam,0x60+k*4)=aim[k];
    }
    if(t<2.f)forge_log(1,"[rise-sa] camera shell=%u age=%u",impulse.row,(unsigned)t);
}
static void release_field(bool valid){
    for(unsigned i=0;i<FIELD_COUNT;i++){
        if(valid&&filaments[i].live)finish_silk(&filaments[i].obj);
        filaments[i].live=false;
    }
}
/* Only one action can own the three short-lived strands. Neither
 * ordinary weapon motion nor the carry of a previous action is sampled. */
enum { STRAND_NONE, GAMBIT_WRAP, COUNTER_WRAP, CHARGE_RETURN, CHARGE_RAIL, DIVE_RELEASE };
static unsigned strand_phase(void){
    switch(av.mid){
    case 157:case 166:return av.f>=11.f&&av.f<204.f?GAMBIT_WRAP:STRAND_NONE;
    case 184:return av.f>=12.f&&av.f<84.f?COUNTER_WRAP:STRAND_NONE;
    case 185:return av.f<27.f?COUNTER_WRAP:STRAND_NONE;
    case 164:case 165:
        if(av.f>=52.f&&av.f<86.f)return CHARGE_RETURN;
        return av.f>=89.f&&av.f<117.f?CHARGE_RAIL:STRAND_NONE;
    case 168:return av.f>=43.f&&av.f<64.f?DIVE_RELEASE:STRAND_NONE;
    default:return STRAND_NONE;
    }
}
static void field_frame(float step){
    unsigned phase=strand_phase();
    if(!field_valid())return;
    for(unsigned i=0;i<FIELD_COUNT;i++){
        bool on=phase!=STRAND_NONE&&
            (i!=FIELD_COUNT-1||phase==COUNTER_WRAP||phase==GAMBIT_WRAP);
        if(filaments[i].live&&(!on||(filaments[i].age+=step)>=235.f)){
            finish_silk(&filaments[i].obj);
            filaments[i].live=false;
        }
        if(!on||filaments[i].live||!load_shared_wire()||shared_manager!=av.manager)continue;
        float pos[3];joint_at(av.actor,BODY,pos);
        unsigned kind=SW_SA_ORBIT;
        filaments[i].obj=create_silk(av.actor,pos,light_uid[kind],kind);
        filaments[i].live=!!filaments[i].obj.proof;
        filaments[i].age=0;
    }
}
static float unit(float v){return v<0.f?0.f:v>1.f?1.f:v;}
/* One moving light at the front of the returning Wirebug. The tip
 * and tapered line share one curve, sampled from the posed right wrist. */
static void return_origin(bool body,float *at){
    Word hand=body?0:pin_joint_matrix(av.actor,12);
    if(hand)for(unsigned k=0;k<3;k++)at[k]=FIELD(float,hand,48+4*k);
    else joint_at(av.actor,BODY,at);
}
static void return_path(bool dive,const float *origin,float t,unsigned lane,float *at){
    float u=unit(dive?(av.f-43.f)/21.f:(av.f-52.f)/34.f);
    float span=unit(u*5.f)*unit((1.f-u)*4.f);
    float lead=u+(1.f-u)*t*span*.48f;
    float x=dive?lead*lead*86.f:(lead-.22f)*221.f;
    float y=dive?lead*217.f:lead*66.f+49.f*hopper_sine((uint16_t)(lead*32768.f));
    float z=dive?-42.f-lead*120.f:15.f-lead*lead*310.f;
    float taper=span*(1.f-t)*t*4.f;
    y+=(lane?4.f:-4.f)*taper;
    uint16_t yaw=FIELD(uint16_t,av.actor,HEADING);
    float dx=hopper_sine(yaw),dz=hopper_sine(yaw+16384u);
    at[0]=origin[0]+x*dz+z*dx;at[1]=origin[1]+y;at[2]=origin[2]+z*dz-x*dx;
}
static bool draw_sa_strip(Word g,Word effect,Word resource){
    if(!field_valid()||resource!=shared_effect[SW_SA_ORBIT])return false;
    unsigned phase=strand_phase();
    if(!phase)return false;
    unsigned i=0,limit=FIELD_COUNT;
    for(;i<limit;i++)if(filaments[i].live&&silk_child(&filaments[i].obj)==effect)break;
    if(i==limit)return false;
    Word particle=FIELD(Word,g,0xb0),offset=FIELD(uint16_t,g,0xd4);
    unsigned n=SW_N_SA_ORBIT;
    if(!particle||FIELD(uint8_t,particle,125)!=n||offset<0x80||offset>0x300)return false;
    Word root=0;
    float origin[3];
    if(phase==CHARGE_RAIL){
        Word model=FIELD(Word,av.actor,0x23a0);
        if(!model||FIELD(Word,model,0x30)!=av.actor||!(root=sa_joint(model,0)))return false;
        joint_at(av.actor,TIP,origin);
    }else return_origin(phase!=CHARGE_RETURN,origin);
    unsigned lane=i;
    float phase_time=av.mid==185?av.riposte_phase+av.f:av.f;
    float reach=unit((av.f-11.f-lane*3.f)/18.f)*unit((204.f-av.f)/23.f);
    if(phase==COUNTER_WRAP){
        float close=av.mid==185?(27.f-av.f)/11.f:(84.f-av.f)/17.f;
        reach=unit((phase_time-12.f-lane*2.f)/11.f)*unit(close);
    }
    for(unsigned v=0;v<n;v++){
        float t=(float)v/(n-1),at[3];
        if(phase==CHARGE_RAIL){
            /* Short parallel highlights flow down the blade as the
             * switch gauge refills. Use the current rail, never a trail. */
            float fade=unit((av.f-89.f)/6.f)*unit((117.f-av.f)/15.f);
            float along=(t-1.f)*145.f*fade-6.f-(1.f-fade)*92.f;
            float side=(lane?1.f:-1.f)*(9.f+11.f*t);
            for(unsigned k=0;k<3;k++)
                at[k]=origin[k]+side*FIELD(float,root,4*k)+along*FIELD(float,root,32+4*k);
        }else if(phase==CHARGE_RETURN||phase==DIVE_RELEASE){
            return_path(phase==DIVE_RELEASE,origin,t,lane,at);
        }else{
            /* Three separate, tilted strands grow out of the cast, follow
             * the rush, then contract after the last axe strike. */
            uint16_t theta=(uint16_t)((unsigned)(phase_time*(phase==COUNTER_WRAP?1070.f:654.f))+lane*21845u+v*53160u/(n-1));
            bool wrap=phase==COUNTER_WRAP;
            float radius=(wrap?98.f+lane*14.f:119.f+lane*17.f)*reach;
            at[0]=origin[0]+radius*hopper_sine(theta);
            at[2]=origin[2]+radius*hopper_sine(theta+16384u);
            at[1]=origin[1]+reach*((wrap?(lane==1?25.f:73.f):(lane==1?58.f:42.f))*hopper_sine(theta+lane*19983u)+
                                   (t-.5f)*49.f+(float)lane*12.f-14.f);
        }
        for(unsigned side=0;side<2;side++)for(unsigned k=0;k<3;k++)
            FIELD(float,particle,offset+16*(side*n+v)+4*k)=at[k]-FIELD(float,particle,0x20+16*side+4*k);
    }
    static unsigned shown;
    if(!(shown&(1u<<i))){
        shown|=1u<<i;
        forge_log(1,"[rise-sa] filament=%u drawn mot=%u f=%u",i,av.mid,(unsigned)av.f);
    }
    return true;
}
/* GU sets DRAWN at the start of clip 1282, before the equipment
 * moves from the back (parent 1) to the wrist. Test the live socket
 * again at submission because attachment can change in this update. */
static bool sa_weapon_in_hand(Word a){
    Word model=FIELD(Word,a,0x23a0);
    return (FIELD(uint8_t,a,0x2749)&1)&&model&&FIELD(Word,model,0x30)==a&&
           FIELD(Word,model,0x13cc)!=1;
}
/* The idle GU axe has no active attack. Carry the buff timer, not the
 * sword's hot core or its recurring electrical arc, through that handoff. */
static bool edge_visible(Word a){
    return av.mid || FIELD(Word,a,0x3328)==1;
}
/* Only the private GU arc slices and lamp sprites use this placement.
 * Match their live child, never the stock sword's identically shaped EFL. */
static bool sa_place_light(Word g,Word e,Word resource){
    if(!field_valid())return false;
    for(unsigned i=0;i<ARRAY_SIZE(av.lamps);i++){
        struct Light *l=av.lamps+i;
        if(!l->kind||l->obj.resource!=resource||silk_child(&l->obj)!=e)continue;
        if(((l->token>=AMP_ARC&&l->token<=STANCE_LIGHT)||l->token>=LATCH_CORE)&&
           !sa_weapon_in_hand(av.actor))return false;
        if((l->token==EDGE_LIGHT||l->token==AMP_ARC)&&!edge_visible(av.actor))return false;
        /* The equipment query sees the previous palette. Re-sample
         * at native submission, after GU updated the local joints. */
        if(l->token==RETURN_LIGHT){
            unsigned phase=strand_phase();
            if(phase!=CHARGE_RETURN&&phase!=DIVE_RELEASE)return false;
            float origin[3];
            return_origin(phase==DIVE_RELEASE,origin);
            return_path(phase==DIVE_RELEASE,origin,1.f,0,l->pos);
        }else if(l->mount)joint_at(av.actor,l->mount,l->pos);
        Word particle=FIELD(Word,g,0xb0);
        if(!particle)return false;
        bool arc=mounted_model(l->kind);
        if(l->mount||l->token==TARGET_LIGHT||l->token>=LATCH_CORE){
            /* GU type 5 iterates the full particle list (next at +4).
             * A fading second model otherwise stays at its spawn point.
             * Keep the native rotations, scale, UV animation and alpha. */
            for(Word p=particle;p;p=arc?FIELD(Word,p,4):0){
                for(unsigned j=0;j<2;j++)for(unsigned k=0;k<3;k++){
                    FIELD(float,p,0x20+16*j+4*k)=l->pos[k];
                    if(arc)FIELD(float,p,0x80+16*j+4*k)=0.f;
                }
            }
        }
        static unsigned drawn;
        if(!(drawn&(1u<<l->kind))){
            drawn|=1u<<l->kind;
            forge_log(1,"[rise-sa] drawn=%u",l->kind);
        }
        return true;
    }
    return false;
}
static void sa_draw_glow(Word g,Word r,Word p,Word out){
    Word e=FIELD(Word,g,8),resource=e?FIELD(Word,e,0xf4):0;
    if(resource)for(unsigned k=SW_SA_SILK;k<=SW_SA_MARK;k++){
        if(resource!=shared_effect[k])continue;
        if(!sa_place_light(g,e,resource))return;
        break;
    }
    sa_native_sprite(g,r,p,out);
}
static void close_token(unsigned token){
    for(unsigned i=0;i<18;i++)if(av.lamps[i].kind&&av.lamps[i].token==token)dim(av.lamps+i);
}
static void latch_off(void){
    close_token(LATCH_CORE);close_token(LATCH_SPARK);close_token(LATCH_ARC);
}
static bool on_part(void){
    return (av.mid==144&&av.f>=72.f)||av.mid==145||(av.mid==149&&av.f<18.f);
}
/* 144 has three insertions. 145 adds pressure after the fifth tick.
 * The secondary phial hit may arrive six frames later. Do not light
 * the same puncture a second time or leave a flash in world space. */
static void latch_contact(Word a){
    float at[3];
    if(!on_part()||!sa_latch_light(a,at))return;
    close_token(LATCH_SPARK);
    illuminate(SW_SA_BITE,WORLD,8,LATCH_SPARK,at);
    if(av.mid==145&&av.f>=90.f){
        close_token(LATCH_ARC);
        illuminate(SW_SA_PRESSURE,WORLD,9,LATCH_ARC,at);
    }
}
static void motion_lights_off(void){
    latch_off();
    close_token(STANCE_LIGHT);close_token(RETURN_LIGHT);
    close_token(FINISH_ARC);close_token(FINISH_LIGHT);
    release_field(field_valid());
    av.last_strike=0;
    av.gu_start=false;
}
static void key_light(const struct FeedbackKey *q){
    unsigned id=q->id;
    if(q->end&&q->end<=av.f)return;
    if(id<=3||id==100){
        if(id==3&&(av.mid==164||av.mid==165)){sa_rumble(14,2,.7f);play_sa(SND_RECHARGE,0);}
        if(id==100){
            /* Heavy Slam is grounded. GU's Tempest Axe already supplies
             * the vertical lift. Sample the blade footprint only, so the
             * previous palette's height never lifts the entire impact. */
            float hit[3];joint_at(av.actor,BLADE,hit);
            hit[1]=FIELD(float,av.actor,0x44)+4.f;
            accent(SW_SA_CLASP,hit,0.f);
            accent(SW_SA_IMPACT,hit,0.f);
            return;
        }
        if(id==3){
            float pos[3];joint_at(av.actor,LOCK,pos);
            accent(SW_SA_FLUX,pos,0.f);
        }else{
            /* GU 16:0 pairs exhaust with the returning latch. GU 16:20
             * vents on the grip as the blade changes into discharge mode. */
            if(av.mid==121||av.mid==119||av.mid==148)w08_emit(510,0);
            if(av.mid==116&&q->frame==23)w08_emit(556,0);
            w08_emit(id==1||av.mid==121?505:id==2?550:500,0);
        }
        return;
    }
    /* The continuous pressure keys select one finite GU exhaust per
     * vent opening. Only the attack clock steps the electrical channel. */
    if((av.mid==118&&id==50)||av.mid==145||av.mid==146||av.mid==151||av.mid==168||av.mid==185)
        w08_emit(id==51||id==5001?557:556,0);
}
#include "hunter_voice.inc"
static void body_note(unsigned id);
static void success_note(void){
    body_note(av.success_alt?SND_SUCCESS_ALT:SND_SUCCESS);
    av.success_alt=!av.success_alt;
}
/* A single charge before the heavy hit. Spark, hit and detonation
 * already have their own native cues and never retrigger this window. */
static void charge_key(unsigned mid,float f){
    unsigned frame;
    switch(mid){
    case 175:frame=65;break;              /* Heavy Slam, ground hit at 82 */
    case 157:case 166:frame=143;break;    /* final Gambit swing */
    case 180:frame=51;break;              /* second morph, axe return */
    case 151:frame=53;break;              /* compression, release at 70 */
    case 168:frame=36;break;              /* dive, native sword at 50 */
    case 185:frame=31;break;              /* confirmed counter, second hit */
    case 145:frame=164;break;             /* final build-up on a full latch */
    default:return;
    }
    if(av.f>=frame||f<frame||f>=frame+16.f)return;
    close_token(AMP_ARC);
    av.glow_wait=32.f;
    if(mid==145){
        float at[3];
        if(sa_latch_light(av.actor,at)){
            illuminate(SW_SA_FLARE,WORLD,17,LATCH_CORE,at);
            illuminate(SW_SA_SURGE,WORLD,16,LATCH_ARC,at);
        }
        return;
    }
    if(mid!=185)illuminate(SW_SA_SURGE,ELECTRIC,16,FINISH_ARC,0);
    illuminate(SW_SA_FLARE,ELECTRIC,17,FINISH_LIGHT,0);
}
static void clock_keys(unsigned mid,float f){
    effort_motion(av.actor,mid,av.f,f);
    charge_key(mid,f);
    /* The burst stays at the part. Only the departing sword carries
     * this last arc through the full finisher's 28-frame vent. */
    if(mid==146&&av.f<8.f&&f>=8.f&&f<24.f)
        illuminate(SW_SA_CHARGE,ELECTRIC,16,FINISH_ARC,0);
    /* Crossings, including accelerated frames and hit stop. */
    if((mid==164||mid==165)&&av.f<52.f&&f>=52.f)
        illuminate(SW_SA_BEACON,BODY,34,RETURN_LIGHT,0);
    if((mid==186||mid==187||mid==189||mid==190)&&av.f<17.f&&f>=17.f&&
       silk.kind==16+3&&silk_owner(av.actor)){
        illuminate(SW_SA_SILK,WORLD,13,0,silk.tip);
        forge_log(1,"[rise-sa] step silk mot=%u wrist=%u",mid,silk.wrist);
    }
    motion_view(mid,av.f,f);
    /* One confirmation after the simultaneous shell and amp attack. */
    if(mid==185&&av.f<2.f&&f>=2.f)success_note();
    if(mid==184&&av.f<23.f&&f>=23.f)body_note(SND_COUNTER);
    if(((mid==157||mid==166)&&av.f<158.f&&f>=158.f)||
       (mid==180&&av.f<62.f&&f>=62.f)){
        float pos[3];joint_at(av.actor,BLADE,pos);
        accent(SW_SA_CLASP,pos,0.f);
    }
    if(mid==184&&av.f<13.f&&f>=13.f)illuminate(SW_SA_SILK,LOCK,13,0,0);
    if(mid==168&&av.f<43.f&&f>=43.f)illuminate(SW_SA_BEACON,BODY,21,RETURN_LIGHT,0);
    av.f=f;
    while(av.index<sizeof feedback_keys/sizeof *feedback_keys){
        const struct FeedbackKey *q=feedback_keys+av.index;
        if(q->mid!=mid||q->frame>f)break;
        if(q->type)key_light(q);else play_sa(q->id,0);
        ++av.index;
    }
    bool run=(mid==117&&f>=4&&f<90)||(mid==118&&f<42)||(mid==119&&f<23)||
        (mid==144&&f>=79&&f<92)||(mid==145&&f<222)||(mid==146&&f<5)||(mid==149&&f<14);
    motor(run);
}
static void body_note(unsigned id){
    float pos[4]={0};
    joint_at(av.actor,BODY,pos);
    play_sa(id,pos);
}
static void travel_notes(Word a){
    /* Bank 4 weapon events. A pull loop must not replay the cast. */
    unsigned slot=dash_bound(a)?extended_source[wiredash.slot]:0;
    float f=FIELD(float,a,MAIN_FRAME);
    if(slot!=av.cast_slot||f<av.cast_frame){av.cast_slot=slot;av.cast_notes=0;}
    av.cast_frame=f;
    static const unsigned beats[][2]={{7,26},{10,32},{10,30},{5,22},{10,32},{10,30},
                                       {6,28},{13,30},{10,30}};
    unsigned row=slot>=295&&slot<=300?slot-295:slot==311?6:slot==430?7:slot==431?8:9;
    if(row==9||!(wiredash.phase==DASH_CAST||wiredash.phase==DASH_WIREFALL_CAST))return;
    for(unsigned i=0;i<2;i++){
        if((av.cast_notes&(1u<<i))||f<beats[row][i])continue;
        av.cast_notes|=1u<<i;
        if(!i)sa_rumble(14,1,.38f);
        body_note(i?SND_PULL:SND_THREAD);
        if(i&&silk.kind&&silk_owner(a))illuminate(SW_SA_RETURN,WORLD,14,0,silk.tip);
        else illuminate(SW_SA_SILK,BODY,13,0,0);
        forge_log(1,"[rise-sa] travel slot=%u note=%u frame=%u",slot,i,(unsigned)f);
    }
}
/* Model 44 is a sequence of single-frame emitters. The successful contact
 * hands off to GU roll immediately, so do not gate it on scroll_bound. */
static void aiki_center(Word a,float *pos){
    Word cog=pin_joint_matrix(a,0);
    float y=FIELD(float,a,0x44);
    if(!cog||!(FIELD(float,cog,52)>y+10.f&&FIELD(float,cog,52)<y+191.f)){
        joint_at(a,BODY,pos);
        return;
    }
    for(unsigned k=0;k<3;k++)pos[k]=FIELD(float,cog,48+4*k);
}
static bool draw_aiki(Word g){
    Word a=av.actor,particle=FIELD(Word,g,0xb0);
    unsigned n=av.aiki_pose;
    if(!n||!particle||!a||a!=ctx.actor||av.area!=FIELD(uint8_t,a,ROLL_AREA)||
       av.manager!=FIELD(Word,base,0x18509e8)||av.manager!=FIELD(Word,base,0x188a0d4))return false;
    float pos[3];
    aiki_center(a,pos);
    float yaw=FIELD(int16_t,a,HEADING)*.0000958738f+n*.27f;
    for(unsigned s=0;s<2;s++){
        unsigned off=16*s;
        for(unsigned k=0;k<3;k++){
            FIELD(float,particle,0x20+off+4*k)=pos[k];
            FIELD(float,particle,0x80+off+4*k)=0.f;
            FIELD(float,particle,0xd0+off+4*k)=.62f+n*.045f;
        }
        FIELD(float,particle,0x40+4*s)=1.f;
        FIELD(float,particle,0x60+off)=0.f;
        FIELD(float,particle,0x64+off)=yaw;
        FIELD(float,particle,0x68+off)=0.f;
    }
    if(n==15||n==1)forge_log(1,"[rise-sa] Redirection model 44 drawn n=%u",n);
    return true;
}
/* EPV 100/4500. The 32-frame running swap has no F40 release.
 * Keep the committed colour through a swap evade, never a new attack. */
static void swap_veil(Word a,float step){
    bool active=redirection_bound(a);
    if(av.veil_pending){
        float f=FIELD(float,a,MAIN_FRAME);
        if(!active||f>=70.f){av.veil_pending=false;return;}
        if(f<40.f)return;
        av.veil_pending=false;
        av.veil_age=f-40.f;
        av.veil_next=0;
    }else{
        if(av.veil_next>=48)return;
        av.veil_age+=step;
    }
    if(av.veil_age>=48.f||(!active&&FIELD(uint16_t,a,ACTION_GROUP)!=1&&!sa_swap_evading(a))){
        av.veil_next=48;
        return;
    }
    unsigned tick=(unsigned)(av.veil_age+.005f);
    if(tick<av.veil_next||tick>=48)return;
    av.veil_next=tick+1;
    if(!load_shared_wire()||av.manager!=shared_manager)return;
    float pos[3];
    aiki_center(a,pos);
    pos[1]+=10.f;
    static const struct {unsigned first,count,index;} layers[]={
        {0,30,SW_MIST6600},{8,3,SW_MIST6640},{10,6,SW_MIST6680},{10,38,SW_MIST66C0}
    };
    unsigned sent=0;
    for(unsigned i=0;i<ARRAY_SIZE(layers);i++){
        unsigned offset=tick-layers[i].first;
        if(offset>=layers[i].count)continue;
        unsigned index=layers[i].index+offset;
        sent+=!!create_silk(a,pos,light_uid[index],index).proof;
    }
    if(tick<22){
        unsigned index=(av.veil_blue?SW_PRISM6B00:SW_PRISM6B20)+tick;
        sent+=!!create_silk(a,pos,light_uid[index],index).proof;
    }
    if(tick==10)forge_log(1,"[rise-sa] veil blue=%u layers=%u",av.veil_blue,sent);
}
static void book_notes(Word a,float step){
    swap_veil(a,step);
    av.aiki_pose=av.aiki_left;
    if(av.aiki_left){
        av.aiki_left--;
        if(native_model&&load_shared_wire()&&shared_manager==av.manager){
            float pos[3];
            aiki_center(a,pos);
            create_silk(a,pos,SW_UID_AIKI,SW_AIKI);
        }
    }
    if(av.confirm){
        av.confirm=false;
        body_note(SND_AIKI_CONFIRM);
        illuminate(SW_SA_RETURN,BODY,14,0,0);
    }
    if(!av.swapping)return;
    if(!redirection_bound(a)){av.swapping=false;return;}
    av.book_age+=step;
    if(av.book_age>=39.f){
        av.swapping=false;
        body_note(SND_RETURN);
        illuminate(SW_SA_RETURN,BODY,14,0,0);
    }
}
static void feedback_frame(Word a,float step){
    if(a!=av.actor||!a)return;
    if(impulse.life&&(impulse.age+=step)>=impulse.life)impulse.life=0;
    if(av.manager!=FIELD(Word,base,0x18509e8)||av.manager!=FIELD(Word,base,0x188a0d4)){
        impulse.life=0;
        av.glow_wait=0.f;
        release_field(false);
        av.aiki_left=av.aiki_pose=0;
        av.veil_pending=false;av.veil_next=48;
        for(unsigned i=0;i<18;i++)av.lamps[i].kind=0;
        av.manager=FIELD(Word,base,0x18509e8);
    }
    for(unsigned i=0;i<18;i++){
        struct Light *l=av.lamps+i;
        if(!l->kind)continue;
        if((l->life-=step)<=0.f){dim(l);continue;}
        /* Attached objects sample the current palette in sa_draw_glow. */
    }
    travel_notes(a);
    book_notes(a,step);
    for(unsigned i=0;i<2;i++)if(av.blade_tail[i]>0.f)av.blade_tail[i]-=step;
    if(av.marked>0&&(av.marked-=step)<=0)close_token(TARGET_LIGHT);
    bool drawn=sa_weapon_in_hand(a);
    bool edge=drawn&&edge_visible(a);
    bool amp=edge&&sa_hud.high>0.f;
    bool axe=edge&&sa_hud.assist>0.f&&sa_rail_fraction(a)<.5f;
    float at[3];
    if(drawn&&on_part()&&sa_latch_light(a,at)){
        close_token(EDGE_LIGHT);
        if(av.mid!=145||av.f<164.f)
            illuminate(SW_SA_MARK,WORLD,62,LATCH_CORE,at);
        /* Read one live joint point per update, including hit stop.
         * The draw hook only sees copied coordinates, never an enemy. */
        for(unsigned i=0;i<ARRAY_SIZE(av.lamps);i++){
            struct Light *l=av.lamps+i;
            if(l->kind&&l->token>=LATCH_CORE)
                for(unsigned k=0;k<3;k++)l->pos[k]=at[k];
        }
    }else{
        if(amp||axe)illuminate(amp?SW_SA_AMP:SW_SA_HOT,ELECTRIC,62,EDGE_LIGHT,0);
        else close_token(EDGE_LIGHT);
        if(av.mid==144||av.mid==145||av.mid==149)latch_off();
    }
    if(drawn&&av.stance&&(av.mid==182||av.f>=46.f))
        illuminate(SW_SA_GUARD,ELECTRIC,62,STANCE_LIGHT,0);
    if(!drawn){
        close_token(STANCE_LIGHT);close_token(FINISH_ARC);close_token(FINISH_LIGHT);
    }
    /* Sword idle and ordinary axe attacks can carry brief GU arcs.
     * Give the sword's own phial channel and all release effects priority. */
    bool quiet=!av.mid||(av.mid>=101&&av.mid<=108)||av.mid==120||av.mid==121;
    if(!amp||!quiet){
        close_token(AMP_ARC);
        av.glow_wait=14.f;
    }else if((av.glow_wait-=step)<=0.f){
        static const uint8_t spacing[]={39,54,32,47};
        av.glow_wait=spacing[av.glow_phase++%ARRAY_SIZE(spacing)];
        illuminate(SW_SA_CHARGE,ELECTRIC,16,AMP_ARC,0);
    }
    field_frame(step);
}
void sa_signal(unsigned what,Word a,unsigned id,float f,const float *world){
    if(what==AV_CLEAR||what==AV_BIND){
        pad_sa=(__typeof__(pad_sa)){0};
        impulse.life=0;av.success_alt=false;
        effort.gap=0.f;
        for(unsigned i=0;i<4;i++)effort.repeat[i]=0.f;
        if(a&&a==av.actor)motor(false);
        bool valid=a&&a==av.actor&&av.area==FIELD(uint8_t,a,ROLL_AREA);
        for(unsigned i=0;i<18;i++){
            if(valid)dim(av.lamps+i);
            else av.lamps[i].kind=0;
        }
        if(valid)motion_lights_off();
        av.blade_tail[0]=av.blade_tail[1]=0.f;
        release_field(valid&&field_valid());av.marked=av.glow_wait=0.f;
        av.glow_phase=0;
        av.cast_slot=av.cast_notes=0;
        av.swapping=av.confirm=false;
        av.aiki_left=av.aiki_pose=0;
        av.veil_pending=false;av.veil_next=48;
        av.actor=0;av.motor=av.stance=false;av.mid=0;
        motion_lights_off();
        if(what==AV_BIND){
            av.actor=a;av.area=ctx.area;av.manager=FIELD(Word,base,0x18509e8);
            audio_bank();load_shared_wire();
        }
        return;
    }
    if(!a||a!=av.actor)return;
    switch(what){
    case AV_END:
        motion_lights_off();av.stance=false;motor(false);av.mid=0;
        if(!edge_visible(a)){
            close_token(EDGE_LIGHT);
            close_token(AMP_ARC);
            av.glow_wait=14.f;
        }
        break;
    case AV_FRAME:
        pad_sa.sent=0;
        if(pad_sa.left>0.f)pad_sa.left-=f;
        effort_tick(f);feedback_frame(a,f);break;
    case AV_PAD_NODE:
        sa_rumble(sa_pad_type(id,255),id==4465?5:4,1.f);break;
    case AV_PAD_HIT:{
        unsigned type=sa_pad_type(id,(unsigned)f);
        /* The axe return ends Two-Staged Morph Slash with row 54.
         * Preserve authored keys, accent only the confirmed second blow. */
        if(!type&&f==54.f)sa_rumble(7,3,.85f);
        else if(type)sa_rumble(type,3,1.f);
        else sa_rumble(14,2,.7f);
        break;
    }
    case AV_PAD_SHELL:sa_rumble(14,2,.42f);break;
    case AV_SWAP:
        sa_rumble(14,1,.38f);
        av.swapping=true;av.confirm=false;av.book_age=0;
        av.veil_pending=true;av.veil_blue=id!=0;av.veil_next=48;
        body_note(SND_SWAP);
        illuminate(id?SW_SA_BOOKBLUE:SW_SA_BOOKRED,BODY,15,BOOK_LIGHT,0);
        break;
    case AV_AIKI:
        sa_rumble(14,1,.38f);
        av.swapping=false;av.confirm=true;
        av.aiki_left=15;
        av.veil_pending=false;av.veil_next=48;
        close_token(BOOK_LIGHT);
        body_note(SND_AIKI);
        body_note(SND_AIKI_THREAD+av.variant);
        av.variant=(av.variant+1)%3;
        illuminate(SW_SA_AIKI,BODY,15,BOOK_LIGHT,0);
        break;
    case AV_BEGIN:
        effort.consumed=false;
        av.riposte_phase=id==185&&av.mid==184?av.f:24.f;
        {
            unsigned action=FIELD(uint16_t,a,0x250a);
            bool initial=!av.mid&&FIELD(uint16_t,a,0x2506)==16&&
                (action==5||action==38||action==19||action==20||action==41);
            motion_lights_off();
            av.gu_start=initial;
        }
        av.mid=id;av.f=f;av.index=0;
        /* A landing can bind directly on the impulse (F6) or enter
         * after it (F20). Never replay old keys on other handoffs. */
        motion_view(id,id==125&&f==20.f?5.f:f-0.01f,f);
        while(av.index<sizeof feedback_keys/sizeof *feedback_keys&&
              (feedback_keys[av.index].mid<id||(feedback_keys[av.index].mid==id&&feedback_keys[av.index].frame<f))){
            const struct FeedbackKey *q=feedback_keys+av.index++;
            if(q->mid==id&&q->type&&q->end>f&&q->id>=50)key_light(q);
            /* Only recover the skipped weapon key on these GU handoffs.
             * A later resume (e.g. 122 at F94) must not restart the sweep. */
            if(q->mid==id&&!q->type&&
               ((id==122&&q->frame==12&&f==14.f)||  /* Wild Swing finisher */
                (id==125&&q->frame==4&&f==6.f)||    /* jumping axe impact */
                (id==319&&q->frame==11&&f==20.f)))  /* draw mechanism */
                play_sa(q->id,0);
        }
        /* Some handoffs enter just after the blade cue. If the preceding
         * motion already supplied this sweep (315 -> 106, 179 -> 111),
         * keep its tail. Do not replay earlier mechanism or voice keys. */
        if(id==102&&f>32.f&&f<=40.f&&av.blade_tail[0]<=0.f)play_sa(SND_AXE_SWEEP,0);
        if(((id==111&&f>34.f&&f<=40.f)||(id==113&&f>13.f&&f<=20.f)||
            (id==152&&f>42.f&&f<=49.f))&&
            av.blade_tail[1]<=0.f)play_sa(SND_SWORD_SWEEP,0);
        av.stance=id==181||id==182;
        if(id==181&&f==0)play_sa(SND_BRACE,0);
        if(id==185){
            if(f>=2.f)success_note();
            illuminate(SW_SA_SILK,BODY,13,0,0);
            accent(SW_SA_PARRY,0,0.f);
        }
        clock_keys(id,f);
        break;
    case AV_CAST:
        sa_rumble(14,1,.38f);
        illuminate(SW_SA_SILK,WORLD,12,0,world);
        accent(SW_SA_SPOOL,world,0.f);
        break;
    case AV_MOTION:if(id==av.mid)clock_keys(id,f);break;
    case AV_THRUST_CONTACT:
        if(id==17||id==18)latch_contact(a);
        play_sa(SND_CONTACT,0);break;
    case AV_SWING:sa_rumble(14,1,.38f);stroke(id);break;
    case AV_HIGH:{
        float at[3];joint_at(a,SURGE,at);
        play_sa(SND_SURGE,0);
        accent(SW_SA_CLASP,at,0.f);
        accent(SW_SA_FLUX,at,0.f);
        break;
    }
    case AV_BURST:
        /* Child 4467 belongs to the release, not to the success branch.
         * When success is already known in this tick, its key wins. */
        if(id==7)sa_rumble(sa_pad_type(4467,255),4,1.f);
        if(id==0||id==2)effort_play(a,av.mid,0,6,2);
        if(id==5)close_token(TARGET_LIGHT);
        /* Row 5 is queued by an actual dive contact. Its delayed burst
         * may be outside the blade collider or in another motion already.
         * Do not replay the weak contact tap when the shell hits. */
        if(id==5)sa_rumble(15,4,1.f);
        if(id==2||id==3)latch_off();
        if(id==2||id==5)detonation_view(id);
        if(id==6)play_sa(SND_FOLLOW,world);
        else {
            unsigned pair=(id==0||id==2)?SND_DETONATE:id==5?SND_WYVERN:id==7?SND_COUNTER_BLAST:SND_FINISH;
            /* The delayed target can leave the camera before detonation.
             * Preserve the bearing, shorten only the audio distance. */
            float near[3];
            if(id==5){
                joint_at(a,BODY,near);
                for(unsigned k=0;k<3;k++)near[k]+=.25f*(world[k]-near[k]);
                play_sa(pair,near);play_sa(pair+1,near);
            }else{play_sa(pair,world);play_sa(pair+1,world);}
        }
        if(id==6||id==7){
            if(id!=6||!on_part())accent(SW_SA_ECHO,world,0.f);
        }else if(id<=5){
            w08_emit(id==1||id==3?511:510,world);
            if(id==2||id==4)accent(SW_SA_IMPACT,world,0.f);
            if(id==5)accent(SW_SA_FLUX,world,0.f);
        }
        break;
    case AV_MARK:
        av.marked=3.f;
        /* The last 14 frames of the actual delayed phial countdown.
         * Reuse its token, so an invalidated target cannot leave a flare. */
        illuminate(f<=14.f?SW_SA_FLARE:SW_SA_MARK,WORLD,f<=14.f?21:60,TARGET_LIGHT,world);
        for(unsigned i=0;i<18;i++)if(av.lamps[i].kind&&av.lamps[i].token==TARGET_LIGHT)
            for(unsigned k=0;k<3;k++)av.lamps[i].pos[k]=world[k];
        break;
    }
}
