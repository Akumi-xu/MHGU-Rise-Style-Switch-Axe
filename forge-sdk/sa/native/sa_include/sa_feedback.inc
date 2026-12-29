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
           wire_path_matches(p,"sound/se/forge/rise_sa/snd_sa")&&FIELD(Word,p,0x68)==SA_VOICES){
            sa_request_bank=p;
            forge_log(1,"[rise-sa] audio bank ready count=%u",SA_VOICES);
            break;
        }
    }
    return sa_request_bank;
}
#include "sa_mounts.h"
static struct {
    Word actor,area,manager;
    unsigned mid,index,last_strike;
    float blade_tail[2],book_age,cast_frame;
    unsigned cast_slot,cast_notes,variant;
    bool swapping,confirm;
    unsigned aiki_left,aiki_pose;
    bool veil_pending,veil_blue;
    unsigned veil_next;
    float veil_age;
    float f;
    bool motor,stance,success_alt,current,sword,alt_jet,hanging,hum;
    float surge_gap,vent_gap,pin[8],inbound[3];
    unsigned ready;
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
static const unsigned short light_uid[]={
#define RISE_WIRE(id,path,uid,count) uid,
#include "rise_shared_wire.h"
#undef RISE_WIRE
};
#include "mounts.inc"
#include "forge_fx.inc"
static void play_sa(unsigned number,const float *world){
    Word a=av.actor,m=FIELD(Word,base,0x1896f5c);
    if(!m||!a||!audio_bank()||number>=SA_VOICES)return;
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
#include "runtime/native_gate.inc"
static void stroke(unsigned row,float remaining){
    /* Attached cuts flash on confirmed contact, not out at the tip
     * on each activation of the long weapon collider. */
    if(row==17||row==18)return;
    bool first=av.last_strike!=row;
    av.last_strike=row;
    if(first&&(FIELD(Word,av.actor,0x3328)||row==37))
        (void)sax_push(SAX_SLASH,row,av.f,av.f+remaining,0);
}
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
/* GU sets DRAWN at the start of clip 1282, before the equipment
 * moves from the back (parent 1) to the wrist. Test the live socket
 * again at submission because attachment can change in this update. */
static bool sa_weapon_in_hand(Word a){
    Word model=FIELD(Word,a,0x23a0);
    return (FIELD(uint8_t,a,0x2749)&1)&&model&&FIELD(Word,model,0x30)==a&&
           FIELD(Word,model,0x13cc)!=1;
}
#include "program_audio.inc"
static void key_light(const struct FeedbackKey *q){
    unsigned id=q->id;
    if(q->end&&q->end<=av.f)return;
    jet_sound(q);
    if(id==3&&(av.mid==164||av.mid==165)){sa_rumble(14,2,.7f);play_sa(SND_RECHARGE,0);}
    (void)sax_push(SAX_KEY,id,av.f-q->frame,q->end,0);
}
#include "hunter_voice.inc"
static void body_note(unsigned id);
static void success_note(void){
    body_note(av.success_alt?SND_SUCCESS_ALT:SND_SUCCESS);
    av.success_alt=!av.success_alt;
}
static void clock_keys(unsigned mid,float f){
    effort_motion(av.actor,mid,av.f,f);
    motion_view(mid,av.f,f);
    /* One confirmation after the simultaneous shell and amp attack. */
    if(mid==185&&av.f<2.f&&f>=2.f)success_note();
    if(mid==184&&av.f<23.f&&f>=23.f)body_note(SND_COUNTER);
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
    hang_notes(slot,f);
    /* In addition to the cast, only the Bank 4 pull starts 80 and 83
     * have an authored pull key. The following loops do not. */
    if(wiredash.phase==DASH_PULL&&(slot==305||slot==303)){
        unsigned at=slot==305?1:2;
        if(!av.cast_notes&&f>=at){
            av.cast_notes=1;
            if(f-at<6.f){
                body_note(SND_PULL);
                forge_log(1,"[rise-sa] pull slot=%u key=%u frame=%u",slot,at,(unsigned)f);
            }
        }
        return;
    }
    static const unsigned beats[][2]={{7,26},{10,32},{10,30},{5,22},{10,32},{10,30},
                                       {6,28},{13,30},{10,30}};
    unsigned row=slot>=295&&slot<=300?slot-295:slot==311?6:slot==430?7:slot==431?8:9;
    if(row==9||!(wiredash.phase==DASH_CAST||wiredash.phase==DASH_WIREFALL_CAST))return;
    for(unsigned i=0;i<2;i++){
        if((av.cast_notes&(1u<<i))||f<beats[row][i])continue;
        av.cast_notes|=1u<<i;
        if(!i)sa_rumble(14,1,.38f);
        body_note(i?SND_PULL:SND_THREAD);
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
    }
    if(!av.swapping)return;
    if(!redirection_bound(a)){av.swapping=false;return;}
    av.book_age+=step;
    if(av.book_age>=39.f){
        av.swapping=false;
        body_note(SND_RETURN);
    }
}
static void feedback_frame(Word a,float step){
    if(a!=av.actor||!a)return;
    if(impulse.life&&(impulse.age+=step)>=impulse.life)impulse.life=0;
    if(av.manager!=FIELD(Word,base,0x18509e8)||av.manager!=FIELD(Word,base,0x188a0d4)){
        impulse.life=0;
        av.aiki_left=av.aiki_pose=0;
        av.veil_pending=false;av.veil_next=48;
        av.manager=FIELD(Word,base,0x18509e8);
    }
    if(av.surge_gap>0.f)av.surge_gap-=step;
    if(av.vent_gap>0.f)av.vent_gap-=step;
    travel_notes(a);
    book_notes(a,step);
    for(unsigned i=0;i<2;i++)if(av.blade_tail[i]>0.f)av.blade_tail[i]-=step;
}
void sa_signal(unsigned what,Word a,unsigned id,float f,const float *world){
    if(what==AV_CLEAR||what==AV_BIND){
        sax_reset(what==AV_BIND);
        pad_sa=(__typeof__(pad_sa)){0};
        impulse.life=0;av.success_alt=false;
        effort.gap=0.f;
        for(unsigned i=0;i<4;i++)effort.repeat[i]=0.f;
        if(a&&a==av.actor){motor(false);current_sound(false);hang_hum(false);}
        av.hum=av.hanging=false;
        av.current=av.sword=av.alt_jet=false;
        av.surge_gap=av.vent_gap=0;
        av.ready=0;
        for(unsigned j=0;j<3;j++)av.inbound[j]=0;
        for(unsigned j=0;j<8;j++)av.pin[j]=0;
        av.blade_tail[0]=av.blade_tail[1]=0.f;
        av.cast_slot=av.cast_notes=0;
        av.swapping=av.confirm=false;
        av.aiki_left=av.aiki_pose=0;
        av.veil_pending=false;av.veil_next=48;
        av.actor=0;av.motor=av.stance=false;av.mid=0;
        av.last_strike=0;
        if(what==AV_BIND){
            av.actor=a;av.area=ctx.area;av.manager=FIELD(Word,base,0x18509e8);
            audio_bank();load_shared_wire();
        }
        return;
    }
    if(!a||a!=av.actor)return;
    switch(what){
    case AV_END:
        SAX_NEXT();
        av.last_strike=0;av.stance=false;motor(false);av.mid=0;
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
        body_note(SND_PAGE_PRESS);
        body_note(SND_SWAP);
        break;
    case AV_AIKI:
        sa_rumble(14,1,.38f);
        av.swapping=false;av.confirm=true;
        av.aiki_left=15;
        av.veil_pending=false;av.veil_next=48;
        body_note(SND_AIKI);
        body_note(SND_AIKI_THREAD+av.variant);
        av.variant=(av.variant+1)%3;
        break;
    case AV_BEGIN:
        SAX_NEXT();
        effort.consumed=false;
        av.last_strike=0;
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
        if((id==157||id==166||id==184)&&f==0){
            body_note(SND_TWO);body_note(SND_TWO+1);
        }
        if(id==185){
            if(f>=2.f)success_note();
            (void)sax_push(SAX_COUNTER,0,f,0,0);
        }
        clock_keys(id,f);
        break;
    case AV_CAST:
        sa_rumble(14,1,.38f);
        break;
    case AV_MOTION:if(id==av.mid)clock_keys(id,f);break;
    case AV_THRUST_CONTACT:
        play_sa(SND_CONTACT,0);break;
    case AV_SWING:sa_rumble(14,1,.38f);stroke(id,f);break;
    case AV_HIGH:surge_sound();break;
    case AV_BURST:
        /* Child 4467 belongs to the release, not to the success branch.
         * When success is already known in this tick, its key wins. */
        if(id==7)sa_rumble(sa_pad_type(4467,255),4,1.f);
        if(id==0||id==2)effort_play(a,av.mid,0,6,2);
        /* Row 5 is queued by an actual dive contact. Its delayed burst
         * may be outside the blade collider or in another motion already.
         * Do not replay the weak contact tap when the shell hits. */
        if(id==5)sa_rumble(15,4,1.f);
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
        (void)sax_push(SAX_BURST,id,0,0,world);
        break;
    case AV_MARK:
        if(id>=8){(void)sax_push(SAX_FOLLOW,id-8,f,0,world);break;}
        mark_sound(id,f,world);
        (void)sax_push(SAX_WYVERN,id,f,0,world);
        break;
    }
}
