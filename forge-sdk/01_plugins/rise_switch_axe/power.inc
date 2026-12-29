/* The game owns the actual sword meter. The awakening state is local to the
 * active hunter. Attack records contain one GU hit ID per RCOL update. */
enum { SA_EXTRA=0xb8, SA_WAIT=300, SA_AMP_TIME=2700, SA_AXE_TIME=3600 };
struct SaHud sa_hud;
struct SaTarget { Word ptr,uid,pose,map; };
struct SaContact { unsigned id,row,node; bool live; };
struct SaPending { struct SaTarget target; unsigned joint,row; float local[3],delay; bool boosted,surface; };
static struct {
    unsigned bottle,limit,charge;
    float high,fade,refill;
    struct SaContact hit[2];
    Word owner;
    struct SaPending queue[8],emitted,attached;
    float x,z;
    float offset[3];
    float right[3],forward[3];
    int twist;
    float last_root[3],blade_slide,travel[3],floor_lift;
    bool catching_up,flinch_step,flinch_wait;
    Word last_action;
    uint16_t hunter_yaw,monster_yaw;
    bool grab;
} power_state;
static bool monster(Word a,Word m){
    Word manager=U(base,0x1851fe0);
    if(!m||!manager)return false;
    for(unsigned i=0;i<10;i++)if(U(manager,0x1c+4*i)==m)
        return BYTE(m,0x1054)==BYTE(a,0x1054)&&(int)U(m,0x17b0)>0;
    return false;
}
static bool same_monster(Word a,struct SaTarget t){
    return monster(a,t.ptr)&&t.uid&&U(t.ptr,0x1428)==t.uid&&
           U(t.ptr,0x494)==t.pose&&U(t.ptr,0x498)==t.map;
}
static void clear_contacts(void){
    for(unsigned i=0;i<8;i++)power_state.queue[i].target.ptr=0;
    power_state.hit[0].live=power_state.hit[1].live=false;
    power_state.attached.target.ptr=power_state.emitted.target.ptr=0;
    power_state.grab=false;
}
static void power_event(unsigned event,Word a){
    power_state.owner=a;
    clear_contacts();
    sa_hud.live=0;
    if(event==RISE_AREA)return;
    power_state.high=combat.assist=0;
    power_state.charge=0;
    power_state.fade=power_state.refill=SA_WAIT;
    if(event==RISE_ENTER){
        static const uint8_t limits[]={150,70,100,50,70,50};
        Word equip=U(a,0x13c4);
        unsigned bottle=equip?H(equip,0x356):0;
        power_state.bottle=bottle<6?bottle:0;
        power_state.limit=limits[power_state.bottle]*100u;
        forge_log(1,"[rise-sa] phial=%u threshold=%u",bottle,power_state.limit);
    }
}
static Word joint_matrix(Word m,unsigned joint){
    /* The native lookup uses the remap before checking the palette.
     * Refuse a stripped or reloaded skeleton before calling it. */
    if(joint!=255){
        unsigned n=U(m,0x490);
        Word map=U(m,0x498);
        if(!n||n>256||!map||!U(m,0x494)||joint>254)return 0;
        unsigned index=BYTE(map,joint);
        if(index==255||index>=n)return 0;
    }
    Call fn=(Call)(uintptr_t)U(U(m,0),joint==255?0x54:0xd0);
    return fn(m,joint==255?(Word)-1:joint,0,0);
}
static bool contact_point(Word a,struct SaTarget target,struct SaPending *p){
    unsigned joint=H(U(a,0x30cc),0);
    if(joint>255)return false;
    Word mat=joint_matrix(target.ptr,joint);
    if(!mat)return false;
    p->joint=joint;
    for(unsigned k=0;k<3;k++){
        float d=0,scale=0;
        for(unsigned j=0;j<3;j++){
            float v=F(mat,16*k+4*j);
            d+=v*(F(a,0x3040+4*j)-F(mat,48+4*j));
            scale+=v*v;
        }
        if(!(scale>.0001f))return false;
        p->local[k]=d/scale;
    }
    p->target=target;
    return true;
}
static void queue_phial(const struct SaPending *point,unsigned row){
    for(unsigned i=0;i<8;i++){
        struct SaPending *p=power_state.queue+i;
        if(p->target.ptr)continue;
        *p=*point;
        p->row=row;
        p->delay=row==5?150.f:bursts[row].start;
        forge_log(1,"[rise-sa] follow queued delay=%u row=%u",(unsigned)p->delay,row);
        return;
    }
}
static void remember_hit(Word a,unsigned lane,unsigned row,unsigned node){
    Word record=a+lane*SA_EXTRA;
    power_state.hit[lane]=(struct SaContact){H(record,0x3054),row,node,true};
}
static void resolve_hits(Word a){
    for(unsigned i=0;i<2;i++){
        struct SaContact *c=power_state.hit+i;
        if(!c->live)continue;
        Word record=a+i*SA_EXTRA;
        if(H(record,0x3054)!=c->id){c->live=false;continue;}
        if(BYTE(record,0x30d4)!=1||!U(record,0x30cc))continue;
        Word m=U(record,0x30d0);
        if(!monster(a,m))continue;
        c->live=false;
        if(!i)wind_hit();
        if(!i)sa_signal(AV_PAD_HIT,a,c->node,(float)c->row,0);
        else if(c->row==6)sa_signal(AV_PAD_SHELL,a,c->row,0,0);
        struct SaTarget t={m,U(m,0x1428),U(m,0x494),U(m,0x498)};
        const struct Impact *h=i?bursts+c->row:impacts+c->row;
        if(i)BYTE(record,0x3025)=0;
        struct SaPending point={0};
        bool located=!i&&(c->row==25||power_state.high>0.f)&&contact_point(a,t,&point);
        if(!i&&(c->row==14||c->row==16||c->row==17||c->row==18))
            sa_signal(AV_THRUST_CONTACT,a,c->row,0,0);
        if(located&&c->row==25)queue_phial(&point,5);
        if(power_state.high>0.f){
            if(located){
                point.boosted=talent(SA_PHIAL_BOOST)&&rapid_node(c->node)&&state_by_id(c->node)->form;
                queue_phial(&point,6);
                /* A full delayed-blast queue must never lose or retarget the
                 * constraint. Keep the first thrust through an air landing. */
                if(!power_state.grab&&(c->node==4065||c->node==4072||c->node==4207||c->node==4210)&&
                   owns_ground(a)&&combat.node->id==c->node&&!(variant()&2)){
                    power_state.attached=point;
                    power_state.grab=true;
                    power_state.x=F(a,0x40)-F(m,0x40);
                    power_state.z=F(a,0x48)-F(m,0x48);
                }
            }
        }else if(h->special){
            power_state.charge+=h->special*(combat.assist>0.f?SA_ASSIST:100u);
            power_state.fade=SA_WAIT;
            if(power_state.charge>=power_state.limit){
                power_state.charge=0;
                power_state.high=duration_ticks(SA_AMP_TIME);
                sa_signal(AV_HIGH,a,0,0,0);
                forge_log(1,"[rise-sa] high start ticks=%u",(unsigned)power_state.high);
            }
        }
        forge_log(1,"[rise-sa] contact lane=%u row=%u id=%u hp=%u amp100=%u high=%u axe=%u",
            i,c->row,c->id,U(m,0x17b0),power_state.charge,(unsigned)power_state.high,(unsigned)combat.assist);
    }
}
static void scale_hit(Word r,const struct Impact *h,bool axe){
    /* GU uses one factor for the equipped element or status, and a
     * separate factor for flinch and break thresholds. Never scale HP
     * damage to simulate part damage. Both factors belong to this ID. */
    unsigned rate=(U(r,0x3068)&0x2f0u)?h->element:h->status;
    F(r,0x30b4)*=(float)rate*.01f;
    F(r,0x30b8)*=(float)h->part*.01f;
    if(axe&&combat.assist>0.f)F(r,0x30b8)*=(float)SA_PART*.01f;
}
static void weapon_hit(Word a,unsigned slot,unsigned row,unsigned mv,const struct Impact *h,bool sword,bool follow_boost){
    /* GU's default Power (1.20) is part of the motion value that we replace.
     * For Element use the unscaled native weapon amount, not GU's truncated
     * x1.25. The other bottles retain GU's application roll / status setup. */
    unsigned type=power_state.bottle;
    bool morph=!slot&&combat.node&&rapid_node(combat.node->id)&&talent(SA_PHIAL_BOOST);
    bool apply=sword||morph;
    bool boost=follow_boost||(morph&&sword);
    invoke(0x2b7240,a,slot,row,apply&&type!=1?9:0);
    Word r=a+slot*SA_EXTRA;
    if(apply&&type==0)mv=mv*(SA_POWER+(boost?10:0))/100;
    if(apply&&type==1)F(r,0x30b4)*=(SA_ELEMENT+(boost?10:0))*.01f;
    else if(boost&&type>1&&(U(r,0x3068)&0x2f0u))F(r,0x30b4)*=1.1f;
    if(combat.page&&(U(r,0x3068)&0x2f0u)){
        static const float element[]={1.f,1.05f,1.10f,1.20f};
        F(r,0x30b4)*=element[talent(SA_MAIL)];
    }
    H(r,0x3058)=mv;
    scale_hit(r,h,!sword);
}
static float sa_sin(uint16_t heading);
static bool sa_point(Word a,const struct SaPending *p,float *pos){
    if(!same_monster(a,p->target))return false;
    if(p->surface){
        for(unsigned i=0;i<3;i++)pos[i]=p->local[i];
        return true;
    }
    Word mat=joint_matrix(p->target.ptr,p->joint);
    if(!mat)return false;
    for(unsigned i=0;i<3;i++){
        pos[i]=F(mat,48+4*i);
        for(unsigned j=0;j<3;j++)pos[i]+=F(mat,16*j+4*i)*p->local[j];
    }
    return true;
}
/* Read the same bone-local point used by the latched damage shape.
 * Called once per tick, never from the effect submission hook. */
bool sa_latch_light(Word a,float *at){
    if(!owns_ground(a)||!attached_node(combat.node->id)||!sa_point(a,&power_state.attached,at))return false;
    /* The local point may roll under the floor. Keep the light on
     * the reachable blade, leaving the damage capsule on the bone. */
    at[1]+=power_state.floor_lift;
    return true;
}
static void emit_burst(Word a,unsigned row){
    const struct Impact *h=bursts+row;
    Word r=a+SA_EXTRA;
    weapon_hit(a,1,9,h->power,h,true,row==6&&power_state.emitted.boosted);
    BYTE(r,0x308c)=0;
    U(r,0x3050)&=~8u;
    F(r,0x307c)=0.f;
    F(r,0x3080)=h->length;
    BYTE(r,0x3025)=1;
    if(row==2||row==3)power_state.emitted=power_state.attached;
    U(r,0x30a8)=row==6?5:4;
    remember_hit(a,1,row,combat.node->id);
    float pos[3];
    if(row==0||row==1||row==4||row==7){
        pos[0]=F(a,0x40)+150.f*sa_sin(H(a,0xfec));
        pos[1]=F(a,0x44)+90.f;
        pos[2]=F(a,0x48)+150.f*sa_sin(H(a,0xfec)+16384u);
    }else if(!sa_point(a,&power_state.emitted,pos))return;
    if(row==2||row==3)pos[1]+=power_state.floor_lift;
    sa_signal(AV_BURST,a,row,0,pos);
    forge_log(1,"[rise-sa] burst=%u power=%u id=%u",row,h->power,H(r,0x3054));
}
#include "phial.inc"
static void tick_power(Word a,float step){
    Word equip=U(a,0x13c4);
    if(equip&&H(equip,0x356)<6&&H(equip,0x356)!=power_state.bottle)
        power_event(RISE_ENTER,a);
    if(combat.assist>0.f&&(combat.assist-=step)<=0.f){
        combat.assist=0.f;
        forge_log(1,"[rise-sa] axe end");
    }
    if(power_state.high>0.f){
        if((power_state.high-=step)<=0.f){
            power_state.high=0.f;
            forge_log(1,"[rise-sa] high end");
        }
    }else if(power_state.charge&&(power_state.fade-=step)<=0.f){
        power_state.fade+=SA_WAIT;
        power_state.charge=power_state.charge>500?power_state.charge-500:0;
        forge_log(1,"[rise-sa] decay amp100=%u",power_state.charge);
    }
    if(!U(a,0x3340)){
        /* Hold the stock regen countdown away from zero. Leaving the style
         * leaves a finite delay, never a permanently locked native meter. */
        F(a,0x3330)=SA_WAIT;
        if(((BYTE(a,0x2749)&1)&&U(a,0x3328))||U(a,0x332c)>=100)power_state.refill=SA_WAIT;
        else if((power_state.refill-=step)<=0.f){
            power_state.refill+=SA_WAIT;
            adjust_gauge(a,(int)sword_credit(a,5));
            forge_log(1,"[rise-sa] regenerate gauge=%u",U(a,0x332c));
        }
    }
    sa_hud=(struct SaHud){1,U(a,0x332c),power_state.charge,power_state.limit,power_state.high,combat.assist,combat.free_sword};
}
static void tick_contacts(Word a,float step){
    resolve_hits(a);
    for(unsigned i=0;i<8;i++){
        struct SaPending *p=power_state.queue+i;
        if(!p->target.ptr)continue;
        if((p->delay-=step)>0.f){
            float pos[3];
            if(p->row==5&&sa_point(a,p,pos))sa_signal(AV_MARK,a,i,p->delay,pos);
#ifdef SA_SCENE
            if(p->row==6&&sa_point(a,p,pos))sa_signal(AV_MARK,a,i+8,p->delay,pos);
#endif
            continue;
        }
        if(power_state.hit[1].live&&power_state.hit[1].row!=6&&BYTE(a,0x3025+SA_EXTRA))continue;
        if(same_monster(a,p->target))fire_followup(a,p);
        p->target.ptr=0;
    }
    sa_hud=(struct SaHud){1,U(a,0x332c),power_state.charge,power_state.limit,power_state.high,combat.assist,combat.free_sword};
}
