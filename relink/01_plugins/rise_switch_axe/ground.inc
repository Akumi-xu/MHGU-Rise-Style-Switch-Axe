/* Called only for a registered, local Guild hunter. Times are MOT clocks. */
#include "forge.h"
#include "branch.inc"

enum { X=0x1000,A=0x2000,B=0x4000,Y=0x8000,L=0x100,R=0x200,ZL=0x400,ZR=0x800 };
#define U(a,o) FIELD(Word,a,o)
#define H(a,o) FIELD(uint16_t,a,o)
#define F(a,o) FIELD(float,a,o)
#define BYTE(a,o) FIELD(uint8_t,a,o)
static Word base;
static struct {
    Word actor,bank;
    unsigned group;
    const struct EscapeTurn *turn;
    uint16_t origin,buffered_heading,aim;
    int16_t exit_adjust;
    float aim_start,aim_span;
    unsigned valid,action,page,options,alias;
    const struct Node *node;
    const struct Gate *pending;
    struct Intent buffered,reserve,tail;
    unsigned next_hit,sub,spent,swings;
    float since_x,free_sword;
    float assist,since_a,previous,stamina,entry_frame;
    unsigned pair_face,bugs;
    float pair_time,pair_frame,pair_limit;
    float stride[3];
    bool carry,pre_morph,extend_escape;
    const struct Escape *reduce;
} combat;
static struct EscapeRequest {
    Word actor;
    const struct Escape *evade;
    uint16_t yaw;
    uint8_t blend;
    bool deferred;
} escape_request;
static struct EscapeRequest *binding_escape;
static struct {
    Word actor;
    uint16_t id,origin;
    uint8_t start,blend;
} walk_request;

static Word invoke(Word offset,Word a,Word b,Word c,Word d){
    return ((Call)(uintptr_t)(base+offset))(a,b,c,d);
}
static bool gu_skill(Word a,unsigned id){
    Word e=a?U(a,0x13c4):0;
    return base&&e&&U(e,0x18c)&&invoke(0x2864c4,a,id,0,0)==1;
}
static bool compatible(Word bank){
    if(!bank||H(bank,6)<432)return false;
    for(unsigned i=0;i<sizeof motions/sizeof *motions;i++){
        const struct Motion *m=motions+i;
        if(!m->slot)continue;
        Word p=U(bank,8+4*m->slot);
        if(!p||U(p,8)!=m->length||U(p,4)!=(turn_for(i)?22u:21u))return false;
    }
    /* Three originally empty aliases serve air and movement clips. Never
     * overwrite a foreign slot, including after an equipment bank reload. */
    for(unsigned s=5;s<=7;s++){
        Word p=U(bank,8+4*s);
        if(!p)continue;
        bool known=false;
        for(unsigned i=0;i<sizeof motions/sizeof *motions;i++){
            unsigned src=motions[i].slot;
            if(src>=256&&U(bank,8+4*src)==p){known=true;break;}
        }
        if(!known)return false;
    }
    return true;
}
static unsigned live_slot(const struct Node *s){
    unsigned slot=motions[s->mid].slot;
    return slot>=256?combat.alias:slot;
}
/* Three rotating aliases keep the preceding clips alive throughout blending.
 * The actual slot is 9 bits, but the bound GU weapon slot must fit a byte. */
static unsigned bind_slot(unsigned slot){
    if(slot<256)return slot;
    combat.alias=combat.alias>=5&&combat.alias<7?combat.alias+1:5;
    U(combat.bank,8+4*combat.alias)=U(combat.bank,8+4*slot);
    return combat.alias;
}
static bool owns_ground(Word a){
    if(!a||a!=combat.actor||H(a,0x250a)!=combat.action||
       H(a,0x4b4)!=0x500+live_slot(combat.node))return false;
    return H(a,0x2506)==combat.group;
}
static struct Gauge gauge(Word a){
    return (struct Gauge){U(a,0x332c),U(a,0x3340)};
}
static void adjust_gauge(Word a,int amount){
    if(!amount||(amount<0&&(U(a,0x3340)||combat.free_sword>0.f)))return;
    int value=(int)U(a,0x332c)+amount;
    U(a,0x332c)=value<0?0:value>100?100:value;
}
/* Match W08 +0x8b8 (0x11a7968), including the compound skills and
 * truncation. Apply the credit once. Refunds and costs stay exact. */
static unsigned sword_credit(Word a,unsigned amount){
    if(gu_skill(a,152)||gu_skill(a,266)||gu_skill(a,284)||gu_skill(a,293))
        return amount*6/5;
    return gu_skill(a,153)?amount*4/5:amount;
}
static void face(Word a,uint16_t yaw){
    H(a,0xfec)=H(a,0x14a0)=yaw;
}
/* Use GU's camera conversion. Type 2 uses the hunter's axes during attacks. */
static struct Intent intent(Word a,unsigned key,bool relative){
    uint16_t yaw=H(a,0xfec),target=yaw;
    if(H(a,0x1410)<50)return (struct Intent){yaw,key,NEUTRAL};
    if(relative&&U(a,0x2540)==1)target=yaw+H(a,0x140c)-0x4000;
    else{
        Word prev=U(a,0x14a0);
        invoke(0x27f678,a,0,0,0);
        target=H(a,0x14a0);
        U(a,0x14a0)=prev;
    }
    return (struct Intent){target,key,direction_of((int16_t)(target-yaw))};
}
static unsigned choice(unsigned row){
    return rise_choice(combat.options,combat.page,row);
}
static unsigned variant(void){
    return choice(1)|(((combat.options>>(8+combat.page))&1u)<<1);
}
#include "talent_combat.inc"
#include "wire_state.inc"
/* One accepted order owns the next transition. Automatic action changes
 * can carry only their explicitly declared ExternalReserve input. */
void sa_cancel_orders(void){
    combat.pending=0;
    combat.pre_morph=false;
    combat.reserve.key=combat.tail.key=0;
    combat.pair_face=0;
    wire.pending=0;
}
/* L gives the item bar priority even over an earlier buffered attack.
 * Keep the motion clock and automatic transitions running. */
static Word sa_order_edges(Word held,Word pressed){
    if(!(held&L))return pressed;
    sa_cancel_orders();
    return 0;
}
#include "power.inc"
#include "talent_damage.inc"
static unsigned hit_grip(Word a);
static bool hit_folded(Word a);
#include "grip.inc"
#include "mechanics.inc"
static void close_flight_hit(Word a){
    struct SaContact *c=power_state.hit;
    if(a&&a==power_state.owner&&spans_motion(c->row)&&H(a,0x3054)==c->id){
        BYTE(a,0x3025)=0;
        c->live=false;
    }
}
/* GU idle suppresses translation during the first two samples. Scope the
 * CB workaround to the local hunter's authored starts. The solver still
 * applies native slopes, walls, collision responses and distance modifiers. */
/* A fresh GU LMT binding sets its previous root to the first sample.
 * During drawn locomotion this drops a stride on start -> loop and
 * loop -> stop. Carry just the outgoing track's next delta through the
 * normal GU solver. Do not add a world-space offset or a synthetic step
 * on the sword's stationary turn. */
struct WalkCursor { Word row;float frame;Word key,reserved; };
struct WalkValue { float axis[4]; };
typedef struct WalkValue (__attribute__((pcs("aapcs-vfp"))) *WalkSample)(struct WalkCursor*,float);
static WalkSample sample_walk;
static bool walk_track(Word row){
    return row&&BYTE(row,0)==3&&BYTE(row,1)==4&&U(row,0xc);
}
static struct WalkValue walk_at(Word row,float frame){
    struct WalkCursor c={row,0.f,U(row,0xc),0};
    return sample_walk(&c,frame);
}
static bool next_stride(Word a,unsigned id){
    if(!sample_walk||combat.group!=2||BYTE(a,0x2505)||!evade_walk(combat.node->id)||
       (!gait_loop(id)&&!gait_stop(id)))return false;
    Word row=U(a,0x590);
    float t=F(a,0x514),step=F(a,0x1c),end=motions[combat.node->mid].length-1.f;
    if(!walk_track(row)||!(t>=0.f&&t<=end&&step>0.f&&step<=end))return false;
    float next=t+step;
    bool wrap=next>end&&gait_loop(combat.node->id);
    if(!wrap&&next>end){next=end;t=end-step;}
    struct WalkValue p=walk_at(row,t),q=walk_at(row,wrap?next-end:next);
    struct WalkValue cycle=wrap?walk_at(row,end):(struct WalkValue){{0}};
    for(unsigned j=0;j<3;j++)combat.stride[j]=q.axis[j]-p.axis[j]+cycle.axis[j];
    if(combat.turn){
        uint16_t yaw=turned_heading(combat.turn,0,t);
        float c=sa_sin(yaw+16384),s=sa_sin(yaw);
        float x=combat.stride[0],z=combat.stride[2];
        combat.stride[0]=x*c-z*s;
        combat.stride[2]=x*s+z*c;
    }
    return true;
}
static void carry_stride(Word a){
    combat.carry=false;
    Word row=U(a,0x590);
    if(!walk_track(row))return;
    struct WalkValue start=walk_at(row,F(a,0x514));
    for(unsigned j=0;j<3;j++)F(a,0x560+4*j)=start.axis[j]-combat.stride[j];
}
static Call native_escape_root;
static bool ground_ready(Word a);
#include "sheath_turn.inc"
static Word escape_root(Word a,Word b,Word c,Word d){
    if(a&&a==grip_owner){
        if(H(a,0x2506)==2&&!(BYTE(a,0x2749)&1))
            return sa_field_root(a,b,c,d);
        pivot.actor=0;
    }
    if(!a||a!=combat.actor||BYTE(a,0x2505)||
       (!combat.carry&&!combat.turn&&F(a,0x500)>=combat.entry_frame+3.f)||!owns_ground(a)||
       (combat.group!=1&&!combat.turn&&!evade_walk(combat.node->id)))return native_escape_root(a,b,c,d);
    bool unlock=(combat.carry||F(a,0x500)<combat.entry_frame+3.f)&&(U(a,0x4bc)&1);
    if(combat.carry)carry_stride(a);
    if(unlock)U(a,0x4bc)&=~1u;
    Word result=native_escape_root(a,b,c,d);
    if(unlock)U(a,0x4bc)|=1u;
    /* Resolve this stride in the previous sample's basis. Expose the
     * newly sampled turn to the displayed skeleton and the next input. */
    if(combat.turn&&owns_ground(a))face(a,turned_heading(combat.turn,combat.origin,F(a,0x514)));
    return result;
}
static void install_escape_root(void){
    if(native_escape_root)return;
    Word site=base+0x954a68;
    if(U(base,0x951a24)==0xeb000c0f&&
       ((U(site,0)==0xe92d4ff0&&U(site,4)==0xe24dd004)||
        (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3))))
        forge_hook_create((void*)site,(void*)escape_root,(void**)&native_escape_root);
    if(native_escape_root&&U(base,0xafe6d4)==0xe92d47f0&&U(base,0xafe6d8)==0xed2d8b02)
        sample_walk=(WalkSample)(uintptr_t)(base+0xafe6d4);
    if(!native_escape_root)forge_log(2,"[rise-sa] using native idle root timing");
}
static void recover_idle(Word a){
    /* Some native draws and get-ups enter idle before our bind callback
     * sees DRAWN. As in CB, recover only an actual native standing slot. */
    if(!a||a!=grip_owner||H(a,0x2506)!=1||H(a,0x250a)||!(BYTE(a,0x2749)&1)||
       BYTE(a,0x2505)||U(a,0x3328)>1||H(a,0x4b4)!=(U(a,0x3328)?0x514:0x501)||
       !ground_ready(a))return;
    PlayMotion fn=(PlayMotion)(uintptr_t)U(U(a,0),0xc4);
    fn(a,0,U(a,0x3328)?5020:5001,0x81,8.f,0.f,1.f);
}
/* Sunbreak PushDisable, restricted to the hunter/monster pair currently
 * latched. Keep earlier contributions, terrain, damage and other contacts. */
static Call next_latch_push;
static Word latch_push(Word manager,Word a,Word m,Word d){
    const struct SaTarget *target=&power_state.attached.target;
    if(!m||m!=target->ptr||a!=power_state.owner||!owns_ground(a)||
       !attached_node(combat.node->id)||!same_monster(a,*target))
        return next_latch_push(manager,a,m,d);
    float x=F(a,0x1040),z=F(a,0x1048);
    Word result=next_latch_push(manager,a,m,d);
    F(a,0x1040)=x;F(a,0x1048)=z;
    return result;
}
static void install_latch_push(void){
    if(next_latch_push)return;
    Word site=base+0x17cf40;
    if((U(site,0)==0xe92d4ff0&&U(site,4)==0xe28db01c)||
       (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3)))
        forge_hook_create((void*)site,(void*)latch_push,(void**)&next_latch_push);
    if(!next_latch_push)forge_log(2,"[rise-sa] latch push hook unavailable");
}
#include "slope.inc"
#include "cleanse.inc"
static void hit_tick(const RiseContext *ctx);
static void hit_clear(void);
static void hit_cancel(void);
static void ground_event(unsigned event,const RiseContext *ctx){
    if(event==RISE_ENTER){
        combat.options=ctx->options;
        install_latch_push();
        install_talents();
        ensure_shapes();
        install_escape_root();
        install_escape_reduction();
        install_sa_slope();
        if(!install_defence())forge_log(2,"[rise-sa] incompatible damage callback");
    }
    if(event==RISE_SWAP){sa_cancel_orders();hit_cancel();combat.reduce=0;}
    if(event==RISE_SWAP||event==RISE_EXIT||event==RISE_AREA||event==RISE_ENTER)pivot.actor=0;
    if(event==RISE_ENTER&&!placement_next){
        Word site=base+0x3078b8;
        if((U(site,0)==0xe92d4bf0&&U(site,4)==0xe28db018)||
           (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3)))
            forge_hook_create((void*)site,(void*)placement,(void**)&placement_next);
        if(!placement_next)forge_log(2,"[rise-sa] placement unavailable, GU retained");
    }
    if(event==RISE_ENTER&&placement_next&&!equip_next){
        Word site=base+0x308b3c;
        if((U(site,0)==0xe92d47f0&&U(site,4)==0xed2d8b02)||
           (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3)))
            forge_hook_create((void*)site,(void*)equipment,(void**)&equip_next);
        if(!equip_next)forge_log(2,"[rise-sa] equipment unavailable, GU retained");
    }
    combat.bugs=ctx->available;
    combat.page=ctx->page;
    combat.options=ctx->options;
    if(event==RISE_EXIT||event==RISE_AREA||event==RISE_ENTER){
        perks.owner=event==RISE_EXIT?0:ctx->actor;
        perks.wind=perks.rolled=false;
        perks.wind_hits=0;
        perks.random^=ctx->actor+ctx->options;
        hit_clear();
        grip.actor=grip.model=0;
        idle_slot=0;
        grip_owner=event==RISE_EXIT?0:ctx->actor;
        combat.actor=combat.bank=walk_request.actor=escape_request.actor=0;
        combat.reduce=0;
        combat.valid=0;
        sa_cancel_orders();
        reset_wire();
        if(event!=RISE_AREA)combat.free_sword=0.f;
        power_event(event,ctx->actor);
        sa_signal(event==RISE_EXIT?AV_CLEAR:AV_BIND,ctx->actor,0,0,0);
    }
    if(event==RISE_TICK){
        recover_idle(ctx->actor);
        if(combat.actor&&!owns_ground(ctx->actor)){
            close_flight_hit(ctx->actor);
            sa_signal(AV_END,ctx->actor,0,0,0);
            combat.actor=0;
            combat.reduce=0;
            sa_cancel_orders();
            reset_wire();
        }
    }
    if(event==RISE_TICK)hit_tick(ctx);
    if(event==RISE_TICK||event==RISE_PASSIVE){
        if(combat.free_sword>0.f&&(combat.free_sword-=ctx->step)<=0.f){
            combat.free_sword=0.f;
            forge_log(1,"[rise-sa] charger end");
        }
        wind_tick(ctx->actor,ctx->step);
        tick_power(ctx->actor,ctx->step);
    }
    if(event==RISE_TICK){
        tick_contacts(ctx->actor,ctx->step);
        sa_signal(AV_FRAME,ctx->actor,0,ctx->step,0);
        if(escape_request.actor&&(H(ctx->actor,0x2506)!=1||H(ctx->actor,0x250a)!=6))
            escape_request.actor=0;
        if(walk_request.actor&&(H(ctx->actor,0x2506)!=2||H(ctx->actor,0x250a)))walk_request.actor=0;
    }
}
static unsigned finish(Word a,unsigned group,unsigned action){
    sa_signal(AV_END,a,0,0,0);
    if(combat.node&&rapid_node(combat.node->id))F(a,0x50c)=F(a,0x14b0)=1.f;
    combat.actor=0;
    combat.reduce=0;
    sa_cancel_orders();
    reset_wire();
    BYTE(a,0x3025)=0;
    invoke(0x2ab670,a,group,action,0);
    return 1;
}
static void strike(Word a,float f){
    const struct Node *s=combat.node;
    while(combat.next_hit<3){
        unsigned index=s->hits[combat.next_hit];
        if(!index)return;
        const struct Impact *h=impacts+index;
        unsigned first=h->start,end=first+h->length;
        for(unsigned i=0;i<combat.sub;i++)first+=h->interval[i];
        if(f<first)return;
        unsigned interval=combat.sub<10?h->interval[combat.sub]:0;
        if(interval&&first+interval<end){
            end=first+interval;
            ++combat.sub;
        }else{
            ++combat.next_hit;
            combat.sub=0;
        }
        float remaining=(float)end-f;
        if(remaining<=0)continue;
        unsigned power=h->power;
        if(s->mid==106){
            power=swing_power[combat.swings<3?combat.swings:3];
            ++combat.swings;
        }
        unsigned row=s->form?9:(index==3?3:index==4?30:1);
        weapon_hit(a,0,row,power,h,s->form||index==37,false);
        jump_type(a,index);
        /* GU's 0x100 flag cancels on any motion change. As on CB, keep
         * this one work item until the authored landing delete event. */
        if(spans_motion(index))U(a,0x3050)&=~0x100u;
        if(index<sizeof sa_shape&&sa_shape[index])U(a,0x30a8)=sa_shape[index];
        remember_hit(a,0,index,s->id);
        sa_signal(AV_SWING,a,index,remaining,0);
        /* Only this hit's GU contact record, never the shared HDP. Preserve
         * GU's hitzone, slow-motion and timer rules for this stop grade. */
        BYTE(a,0x3020+0x6c)=h->stop>1?h->stop:0;
        F(a,0x307c)=0.f;
        F(a,0x3080)=remaining;
        /* A late second/third hit may outlive the timing of the GU row. */
        BYTE(a,0x3025)=1;
        forge_log(1,"[rise-sa] hit node=%u mot=%u f=%u row=%u power=%u id=%u stop=%u",
                  s->id,s->mid,(unsigned)f,index,power,H(a,0x3054),h->stop);
    }
}
static void wire_enter(Word a,unsigned id,unsigned from);
static unsigned play(Word a,unsigned id,float start,unsigned blend,bool paid){
    const struct Node *s=state_by_id(id);
    if(!s->id||!motions[s->mid].slot)return finish(a,1,0);
    unsigned slot=motions[s->mid].slot;
    bool continuing=owns_ground(a);
    unsigned from=continuing?combat.node->id:0;
    wire.sweep_armor_end=sweep_remainder(from,id,F(a,0x500),start);
    unsigned last=continuing?combat.node->mid:0;
    if(continuing&&combat.group!=16&&!escape_by_id(id)&&
       !(combat.group==2&&evade_walk(id))){
        /* After GU has charged the evade, switch only its successor to the
         * weapon carrier. Keep the facing and don't let a second stock attack
         * choose a different cost or a different form. */
        uint16_t yaw=H(a,0xfec);
        combat.actor=0;
        invoke(0x2ab670,a,16,2,0);
        if(H(a,0x2506)!=16||H(a,0x250a)!=2)return 1;
        face(a,yaw);
    }
    /* 122 -> 122 is a same-clock handoff. 175 -> 175 enters the hitting
     * state at F10. Do not restart the motion or reapply root travel. */
    bool same=last==s->mid&&start==F(a,0x500);
    combat.carry=continuing&&!same&&next_stride(a,id);
    if(!same&&!(H(a,0x2506)==1&&escape_by_id(id))){
        slot=bind_slot(slot);
        PlayMotion fn=(PlayMotion)(uintptr_t)U(U(a,0),0xc4);
        /* GU straightens the loaded knee midway through the full stop
         * blend. Shorten only the steep-slope loop -> stop blend. */
        if(blend>4&&sample_walk&&sa_pose_b&&F(a,0x1084)>.72f){
            if(last==4&&s->mid==8&&F(a,0x1084)<.97f)blend=4;
            /* A cross-slope at the extreme incline can place the two
             * thigh poses on opposite sides of the knee. At this edge
             * alone take the authored F10 pose without interpolating. */
            if(last==23&&s->mid==24&&F(a,0x1084)<.80f)blend=2;
        }
        fn(a,0,5000+slot,blend?0x81:0,blend>2?blend-2.f:0.f,start,1.f);
        if(H(a,0x4b4)!=0x500+slot)return finish(a,1,0);
    }
    /* Reactivate only the original unspent jumping hit. A second
     * registration at the phase boundary would hit one monster twice. */
    if(continuing&&carries_cut(id,power_state.hit[0].row)){
        struct SaContact *c=power_state.hit;
        BYTE(a,0x3025)=c->live&&H(a,0x3054)==c->id;
    }else if(id!=4130&&id!=4101&&id!=4102)BYTE(a,0x3025)=0;
    U(a,0x3328)=s->form||id==4135;
    if(rapid_node(id)||rapid_node(from)){
        float rate=rapid_node(id)?1.3f:1.f;
        F(a,0x50c)=F(a,0x14b0)=rate;
    }
    perks.rolled=false;
    if(!paid)adjust_gauge(a,s->delta>0?(int)sword_credit(a,gauge_delta(id,s->delta)):s->delta);
    if(s->delta||s->form)power_state.refill=SA_WAIT;
    combat.actor=a;
    combat.action=H(a,0x250a);
    combat.group=H(a,0x2506);
    combat.entry_frame=combat.group==2&&evade_walk(id)?start:0.f;
    combat.turn=turn_for(s->mid);
    combat.origin=H(a,0xfec);
    combat.exit_adjust=0;
    combat.aim_span=0.f;
    combat.node=s;
    combat.reduce=0;
    combat.extend_escape=false;
    sa_cancel_orders();
    if(!same)sa_signal(AV_BEGIN,a,s->mid,start,0);
    sa_signal(AV_PAD_NODE,a,id,0,0);
    wire_enter(a,id,from);
    combat.next_hit=combat.sub=combat.spent=0;
    if(id!=4067)combat.since_x=0.f;
    if(id==4065||id==4205||id==4206)power_state.attached.target.ptr=0;
    if(!((id==4208||id==4072)&&air_thrust(from)))power_state.grab=false;
    combat.previous=start;
    if(s->mid!=106||last!=106){
        combat.swings=0;
        combat.since_a=1000.f;
        combat.stamina=F(a,0x13e0);
    }
    if(id==4311){
        combat.assist=duration_ticks(SA_AXE_TIME);
        forge_log(1,"[rise-sa] axe start ticks=%u",(unsigned)combat.assist);
    }
    forge_log(1,"[rise-sa] node=%u mot=%u start=%u form=%u gauge=%u page=%u",
              id,s->mid,(unsigned)start,U(a,0x3328),U(a,0x332c),combat.page);
    if(id==4068||id==4069)emit_burst(a,id-4068);
    if(id==4134||id==4135)emit_burst(a,id-4132);
    if(id==4074)emit_burst(a,4);
    strike(a,start);
    return 1;
}


static bool ground_ready(Word a){
    if(!placement_next||!equip_next)return false;
    Word res=U(a,0xf18),bank=res?U(res,0x64):0;
    if(!bank)return false;
    if(bank!=combat.bank){
        combat.bank=bank;
        combat.valid=compatible(bank);
        if(!combat.valid)forge_log(2,"[rise-sa] missing ground clips; using GU");
    }
    return combat.valid;
}

static void buffer(Word a,struct Intent in,float f);
static void land_stop(Word a){
    BYTE(a,0x2505)=BYTE(a,0x2ed3)=0;
    F(a,0x1010)=F(a,0x1014)=F(a,0x1018)=F(a,0x1024)=0.f;
    F(a,0x44)=F(a,0x10f0);
}
static unsigned air_touchdown(Word a,const struct SaTouch *link){
    struct Intent carry=combat.reserve;
    land_stop(a);
    /* Jumping axe (F6) and long reload (F68) can touch down at very
     * different heights. Blend the pose, never reset the strike clock. */
    unsigned result=play(a,link->land,link->start,(link->land==4189||link->land==4164)?10:link->blend,false);
    if(!owns_ground(a))return result;
    wire.close=link->close;
    if(link->land==4072&&carry.key==SA_X){
        /* ExternalReserve spans the airborne thrust. Test at 96, the
         * source command frame, even though 4072 starts at 80 with pre=0. */
        buffer(a,carry,96.f);
    }
    return result;
}
#include "wire.inc"
#include "latch.inc"

/* Stock GU starts own their initial gauge transaction. Enter only identified
 * clips, never an arbitrary group-16 action or a common movement carrier. */
static unsigned take_over(Word a,Word held,float frame){
    unsigned action=H(a,0x250a),clip=H(a,0x4b4);
    bool roll_sword=action==41&&clip==1401&&frame>=44.f&&frame<=46.f;
    if((frame>4.f&&!roll_sword)||(held&(ZL|L)))return 0;
    unsigned id=0,start=0,undo=0;
    bool paid=false,turn=false;
    bool moving=H(a,0x1410)>=50;
    bool both=(held&(X|A))==(X|A);
    if(!U(a,0x3328)){
        if((action==2&&clip==1381)||(action==4&&clip==1384)){
            if(both)id=4103;
            else if(action==4||moving){id=choice(0)?4211:4085;turn=true;}
            else id=4081;
        }else if(action==3&&clip==1383)id=4103;
        else if(action==7&&clip==1382)id=both?4103:4098;
        else if(action==14&&clip==1392){
            id=choice(0)?302:296;
            start=choice(0)?0:20;
            turn=true;
        }else if(action==0&&clip==1421){
            id=moving?4110:4080;
            turn=moving;
        }else if(action==35&&clip==1394){
            /* GU has credited a reload at 0..41. Even Focus cannot cap
             * that sum. Apply the morph gate to the pre-reload value. */
            unsigned now=U(a,0x332c),gain=sword_credit(a,SA_RELOAD);
            if(now>=gain&&now-gain<=41&&can_morph((struct Gauge){now-gain,U(a,0x3340)})){
                undo=gain;
                id=moving?4046:4041;
                turn=moving;
            }else{
                id=3985;
                paid=true;
            }
        }else if(action==72&&clip==1397)id=choice(0)?4211:4085;
    }else{
        if(action==1&&clip==1420){
            id=moving?4046:4041;
            turn=moving;
        }else if(action==40&&clip==1422){
            id=4124;paid=true;turn=moving;
        }else if((action==5||action==38)&&clip==1400){
            id=(moving||action==38)?4047:4042;
            turn=moving;paid=true;
        }else if(action==19&&clip==1409){
            id=4057;paid=true;
        }else if(action==20&&clip==1402){
            id=4065;paid=true;
        }else if(roll_sword){
            id=moving?4047:4042;
            start=moving?0:10;
            paid=true;turn=moving;
        }
    }
    if(!id)return 0;
    if(!ground_ready(a))return 0;
    if(undo)U(a,0x332c)-=undo; /* reversal, even during Switch Charger */
    if(paid&&combat.free_sword>0.f&&!U(a,0x3340)&&state_by_id(id)->delta<0)
        adjust_gauge(a,-state_by_id(id)->delta);
    if(turn)face(a,intent(a,0,false).yaw);
    return play(a,id,start,id==4211?4:10,paid);
}
static unsigned command(Word held,Word pressed){
    if(held&(ZL|L))return 0;
    if(pressed&B)return SA_DODGE;
    if(pressed&Y)return SA_SHEATHE;
    if(pressed&(R|ZR))return SA_R;
    if((pressed&(X|A))&&(held&(X|A))==(X|A))return SA_BOTH;
    return pressed&X?SA_X:pressed&A?SA_A:0;
}
static struct Gauge order_gauge(Word a,const struct Node *s){
    struct Gauge g=gauge(a);
    if((s->id==4218||s->id==4219)&&!wire.charged)g.value+=sword_credit(a,SA_FREE_GAIN);
    return g;
}
/* GU reports several edges in one poll. Compare the eligible outgoing
 * transitions, not the numeric button bits. X+A remains one command.
 * Do not reinterpret the shared sheath, wire, latch or airborne controls. */
static unsigned ground_choice(Word a,Word held,Word pressed,unsigned fallback,float f){
    const struct Node *s=combat.node;
    if(!fallback||(held&(ZL|L))||(pressed&Y)||BYTE(a,0x2505)||
       flight_id(s->id)||attached_node(s->id))return fallback;
    unsigned face_key=command(held,pressed&(X|A));
    unsigned morph=(pressed&(R|ZR))?SA_R:0;
    unsigned roll=(pressed&B)?SA_DODGE:0;
    if((!!face_key+!!morph+!!roll)<2)return fallback;
    if(!can_evade(F(a,0x13e0)))roll=0;
    struct Intent in=intent(a,0,true);
    struct Gauge g=order_gauge(a,s);
    unsigned options=variant();
    const unsigned keys[]={roll,morph,face_key};
    const struct Gate *best=0;
    unsigned selected=0;
    for(unsigned i=0;i<3;i++){
        if(!keys[i])continue;
        in.key=keys[i];
        const struct Gate *w=choose_gate(s,in,g,options,f);
        if(w&&(!best||w<best)){best=w;selected=in.key;}
    }
    if(best)return selected;
    /* No current gate. Only MotionEnd to drawn idle may use the idle
     * ordering. Axe 236: face, morph, roll. Sword 3987: reverse. */
    if(tail_window(s,combat.group,fallback,f)){
        if(s->form)return roll?roll:morph?morph:face_key;
        return face_key?face_key:morph?morph:roll;
    }
    return fallback;
}
static void buffer(Word a,struct Intent in,float f){
    const struct Node *s=combat.node;
    struct Gauge g=order_gauge(a,s);
    if(in.key==SA_DODGE&&(!can_evade(F(a,0x13e0))||BYTE(a,0x2505)))return;
    const struct Gate *w=choose_gate(s,in,g,variant(),f);
    /* A split X+A may complete just after a finite command window.
     * Only a first press inside that very window may recover it. */
    if(!w&&in.key==SA_BOTH&&combat.pair_face&&combat.pending&&combat.pair_time<=2.01f){
        in=combat.buffered;
        in.key=SA_BOTH;
        w=choose_gate(s,in,g,variant(),combat.pair_frame);
    }
    if(w){
        sa_cancel_orders();
        combat.buffered=in;
        combat.buffered_heading=H(a,0xfec);
        combat.pending=w;
        combat.pre_morph=in.key==SA_R&&f<w->open;
    }else if(can_reserve(s,in.key,f)){
        /* Only CommandExternalReserve entries can cross an automatic cut. */
        sa_cancel_orders();
        combat.reserve=in;
    }else if(tail_window(s,combat.group,in.key,f)&&!BYTE(a,0x2505)){
        sa_cancel_orders();
        combat.tail=in;
    }
}
/* A single face button needs time only if the current leaf also accepts
 * a chord. A tap commits on release. Pre-input time counts towards the
 * delay so a buffered command does not pay a second wait at its gate. */
static bool awaiting_pair(Word a,Word held,Word pressed,unsigned key,float f){
    const struct Node *s=combat.node;
    if(key==SA_X||key==SA_A){
        if(combat.pending&&combat.buffered.key==key&&!flight_id(s->id)&&s->id!=4141){
            struct Intent both=combat.buffered;
            both.key=SA_BOTH;
            unsigned art=sa_art_id(combat.options,combat.page,key==SA_A);
            bool silk=!evade_walk(s->id)&&combat.bugs>=arts[art].cost&&wire_gate(s->id,art,f);
            if(silk||choose_gate(s,both,gauge(a),variant(),f)){
                combat.pair_face=key==SA_X?X:A;
                combat.pair_frame=f;
                combat.pair_time=0.f;
                combat.pair_limit=silk?4.f:2.f;
            }
        }
    }
    if(!combat.pair_face)return false;
    if((held&(X|A|L))==combat.pair_face&&
       (combat.pair_time<combat.pair_limit-.01f||
        ((pressed&ZL)&&combat.pair_limit==4.f&&combat.pair_time<=4.01f)))return true;
    if(sa_chord_waiting(s->id))return true;
    combat.pair_face=0;
    return false;
}
#include "evade.inc"
/* Keep the command chosen on the button edge. At a buffered normal morph's
 * StateInitOption, a held stick can refine its aim. Releasing retains the
 * tap, and a directional command (117/118) never changes its branch. */
static struct Intent gate_aim(Word a,const struct Gate *w,struct Intent in){
    if(w->neutral)return intent(a,in.key,true); /* 291 -> 303: live ConditionStick */
    if(combat.pre_morph&&w->cmd==SA_R&&w->turn&&w->condition!=4&&H(a,0x1410)>=50)
        return intent(a,in.key,true);
    return in;
}
static unsigned dispatch_gate(Word a,float f){
    const struct Gate *w=combat.pending;
    if(!w||f<w->open)return 0;
    combat.pending=0;
    struct Intent in=combat.buffered;
    if(!permitted(w->condition,gauge(a))){
        w=choose_gate(combat.node,in,gauge(a),variant(),f);
        if(!w||f<w->open)return 0;
    }
    if(in.key==SA_SHEATHE)return finish(a,1,U(a,0x3328)?161:2);
    if(in.key==SA_DODGE)return request_escape(a,w,in,f);
    in=gate_aim(a,w,in);
    bool neutral=w->neutral&&!in.direction;
    bool alt=!neutral&&w->alternate&&(w->cmd==SA_BOOK?!combat.page:choice(0));
    unsigned id=neutral?w->neutral:alt?w->alternate:w->target;
    uint16_t start_yaw=H(a,0xfec),desired_yaw=start_yaw;
    if(w->turn&&in.direction){
        uint16_t desired=in.direction==BACK&&(w->cmd==81||w->cmd==118)?in.yaw+32768:in.yaw;
        desired_yaw=steer(start_yaw,desired,w->turn);
        /* Launch velocity must use the final requested heading. */
        face(a,desired_yaw);
    }
    forge_log(1,"[rise-sa] from=%u cmd=%u dir=%u f=%u to=%u",combat.node->id,w->cmd,in.direction,(unsigned)f,id);
    int entry=alt?w->alternate_start:w->start;
    unsigned result=play(a,id,entry<0?f:(float)entry,alt?w->alternate_blend:w->blend,false);
    /* Attack gates with turn input have a windup before contact. Blend the
     * hunter heading, keeping the original command and velocity clocks. */
    unsigned span=alt?w->alternate_blend:w->blend;
    if(span&&desired_yaw!=start_yaw&&owns_ground(a)&&
       combat.node->id==id&&!combat.turn){
        combat.origin=start_yaw;
        combat.aim=desired_yaw;
        combat.aim_start=combat.previous;
        float available=motions[combat.node->mid].length-1.f-combat.previous;
        /* Leave the last tick to GU's automatic handoff. */
        combat.aim_span=available>span+1.f?span:available-1.f;
        if(combat.aim_span<=0.f)return result;
        face(a,start_yaw);
    }
    if(w->cmd==SA_BOOK&&owns_ground(a)&&combat.node->id==id)sa_book_commit(a);
    return result;
}
bool sa_swap_evading(Word a){
    if(!owns_ground(a))return false;
    unsigned m=combat.node->mid;
    return (m>=615&&m<=618)||(m>=625&&m<=628);
}
bool sa_book_active(Word a){
    return owns_ground(a)&&(combat.node->mid==619||combat.node->mid==629);
}
void sa_book_request(Word a){
    if(!owns_ground(a)){
        unsigned g=H(a,0x2506),n=H(a,0x250a),sword=U(a,0x3328);
        if(!((g==1&&!n)||(g==2&&n<=3))||sword>1||!equip_next||
           BYTE(a,0x2505)||!(BYTE(a,0x2749)&1)||!ground_ready(a))return;
        static const uint16_t idle[2][3]={SA_SWAP_0,SA_SWAP_1};
        unsigned id=idle[sword][!combat.page];
        invoke(0x2ab670,a,16,2,0);
        if(H(a,0x2506)!=16||H(a,0x250a)!=2)return;
        play(a,id,0,idle[sword][2],false);
        if(owns_ground(a)&&combat.node->id==id)sa_book_commit(a);
        return;
    }
    struct Intent in={H(a,0xfec),SA_BOOK,0};
    float f=F(a,0x500);
    buffer(a,in,f);
    if(combat.pending&&combat.pending->cmd==SA_BOOK)dispatch_gate(a,f);
}
#include "air_entry.inc"
#include "air_guide.inc"

static unsigned swing(Word a,float f,bool waiting){
    const struct Node *s=combat.node;
    /* Most GU carriers regenerate two stamina units per frame. Remove that
     * passive gain during continuous swings, without swallowing a larger
     * refill. Each actual cost still goes through GU's skill/juice logic. */
    float stamina=F(a,0x13e0);
    if(stamina>combat.stamina&&stamina-combat.stamina<=5.f*F(a,0x1c))
        F(a,0x13e0)=combat.stamina;
    for(unsigned j=0;j<2;j++){
        const struct SwingPhase *p=phases+j;
        if(!(combat.spent&(1u<<j))&&f>=p->spend){
            if(combat.previous<=p->spend){
                /* Each authored ActionSubStamina is a single debit. */
                typedef void (__attribute__((pcs("aapcs-vfp"))) *Stamina)(Word,Word,float);
                ((Stamina)(uintptr_t)(base+0x2a5ebc))(a,0,-(float)p->cost);
            }
            combat.spent|=1u<<j;
        }
        if(s->id==SWING_FIRST_LEFT||(s->id==SWING_FIRST_RIGHT&&j==0))continue;
        /* The first press starts the attack. Further presses drive the
         * 30 / 40 frame repeat checks. Respect already reserved commands. */
        if(combat.previous<p->stop&&f>=p->stop&&combat.since_a>s->repeat&&
           !waiting&&!wire.pending&&!combat.pending&&!combat.reserve.key)
            return play(a,p->exit,0,0,false);
        if(combat.previous<p->check&&f>=p->check&&F(a,0x13e0)<=0.f)
            return play(a,p->exit,0,10,false);
    }
    combat.stamina=F(a,0x13e0);
    return 0;
}
static unsigned advance(Word a){
    const struct Node *s=combat.node;
    unsigned next=combat.assist>0.f&&s->assist?s->assist:s->next;
    if(air_loop(s->id))next=s->id;
    if(s->id==4067){
        if(!U(a,0x332c)&&!U(a,0x3340))return play(a,4070,90,4,false);
        next=4068;
    }
    if(s->id==4132)next=4141;
    if(s->id==4133)next=4134;
    if(!next){
        if(U(a,0x3328)&&!U(a,0x332c)&&!U(a,0x3340))return play(a,4080,0,10,false);
        if(s->idle_exit&&combat.group==16&&!BYTE(a,0x2505)&&U(a,0x3328)==s->form){
            struct Intent in=combat.tail;
            if(in.key==SA_SHEATHE)return finish(a,1,s->form?161:2);
            if(in.key==SA_DODGE){
                const struct Gate roll={.target=s->form?SA_FREE_ROLL_1:SA_FREE_ROLL_0,
                    .blend=s->form?SA_FREE_BLEND_1:SA_FREE_BLEND_0};
                if(request_escape(a,&roll,in,F(a,0x500)))return 1;
            }
            unsigned id=idle_attack(s->form,in,gauge(a),choice(0));
            if(id){
                if(in.direction)face(a,in.yaw);
                forge_log(1,"[rise-sa] idle link from=%u key=%u to=%u",s->id,in.key,id);
                return play(a,id,0,id==4211?4:10,false);
            }
            if(H(a,0x1410)>=50){
                uint16_t yaw=H(a,0xfec);
                unsigned step=step_start(s->form,intent(a,0,false).yaw-yaw,true);
                return start_walk(a,step,step_entry(step),10,yaw);
            }
        }
        /* Moving ledge recoveries target the running loop itself. GU 2/0
         * would otherwise replay the directional start and lose foot phase. */
        if(moving_landing(s->id)&&H(a,0x1410)>=50)
            return start_walk(a,s->form?4249:797,s->start,s->blend,H(a,0xfec));
        return finish(a,1,0);
    }
    /* Transition and destination sometimes both request the same debit.
     * Only an automatic handoff carries the payment; a new button does not. */
    bool paid=s->delta<0&&s->delta==state_by_id(next)->delta&&next!=4067;
    struct Intent carry=combat.reserve;
    unsigned result=play(a,next,s->start,s->blend,paid);
    if(carry.key&&owns_ground(a)&&combat.node->id==next&&
       (combat.node->mid==106||air_thrust(next))){
        if(carry.key==SA_SILK_X||carry.key==SA_SILK_A){
            if(wire.page==combat.page&&carry.key==wire_command(wire.id))
                wire.pending=wire_gate(next,wire.id,s->start);
        }else buffer(a,carry,s->start);
    }
    return result;
}
static unsigned ground_update(Word a,Word held,Word pressed){
    if(!base||!equip_next||!(BYTE(a,0x2749)&1)||(BYTE(a,0x2505)&&!sa_airborne(a))||U(a,0x3328)>1)return 0;
    float f=F(a,0x500);
    if(!owns_ground(a)){
        combat.actor=0;
        return take_over(a,held,f);
    }
    const struct Node *s=combat.node;
    pressed=sa_order_edges(held,pressed);
    if(combat.reduce)reduce_escape_at(a,f);
    resolve_hits(a);
    sa_signal(AV_MOTION,a,s->mid,f,0);
    /* Include X on the contact tick in the airborne external reserve.
     * The landing begins at 80 and has its own restricted Cmd 2. */
    if(air_thrust(s->id)&&(pressed&X)&&!(held&(ZL|L))&&
       touch_gate(s->id,f))buffer(a,intent(a,SA_X,true),f);
    /* The axe has only quarter-turn starts. Blend the remaining angle
     * toward the live stick during the turn instead of waiting for the loop. */
    if(combat.group==2&&(s->id==1890||s->id==1891)&&combat.turn&&H(a,0x1410)>=50){
        uint16_t end=turned_heading(combat.turn,combat.origin,combat.turn->last);
        unsigned limit=(unsigned)(F(a,0x1c)*2048.f+.5f);
        combat.origin+=steer(end,intent(a,0,false).yaw,limit)-end;
    }
    if(combat.turn)face(a,turned_heading(combat.turn,combat.origin,f));
    if(combat.aim_span>0.f){
        float elapsed=f-combat.aim_start;
        if(elapsed>=combat.aim_span){
            face(a,combat.aim);
            combat.aim_span=0.f;
        }else if(elapsed>0.f){
            int delta=(int16_t)(combat.aim-combat.origin);
            face(a,combat.origin+(int)(delta*(elapsed/combat.aim_span)));
        }
    }else if(s->id==4057&&f>combat.previous&&H(a,0x1410)>=50){
        /* Sword double slash windup, AngleSpeed.Run (type 0). */
        unsigned limit=(unsigned)((f-combat.previous)*938.7347f+.5f);
        face(a,steer(H(a,0xfec),intent(a,0,false).yaw,limit));
    }
    /* Three MotionEnd gates have their own angle limits. Incoming F60
     * and F38 can already hit, so blend on the settled outgoing tail.
     * Keep the total correction relative to the authored end heading. */
    if((s->id==4224||s->id==4226||s->id==4130)&&H(a,0x1410)>=50){
        float begin=motions[s->mid].length-1.f-8.f;
        float dt=f-(combat.previous>begin?combat.previous:begin);
        if(dt>0.f){
            unsigned cap=s->id==4224?16384:5461;
            uint16_t yaw=H(a,0xfec),ref=yaw-combat.exit_adjust;
            uint16_t goal=steer(ref,intent(a,0,false).yaw,cap);
            uint16_t next=steer(yaw,goal,(unsigned)(dt*cap/7.f+.5f));
            combat.origin+=next-yaw;
            combat.exit_adjust=(int16_t)(next-ref);
            face(a,next);
        }
    }
    if(high_latch(a,s->id)&&begin_latch(a)){
        /* Cancel the remaining dive only after a successful bind.
         * The latch now owns motion until recoil or interruption. */
        F(a,0x1010)=F(a,0x1014)=F(a,0x1018)=0.f;
        F(a,0x1024)=-.44f;
        return play(a,4132,0,4,false);
    }
    if(wire_update(a,f,pressed))return 1;
    if(moving_landing(s->id)&&H(a,0x1410)>=50){
        unsigned limit=(unsigned)(F(a,0x1c)*938.7347f+.5f);
        face(a,steer(H(a,0xfec),intent(a,0,false).yaw,limit));
    }
    if((s->id==4065||s->id==4072)&&power_state.grab){
        power_state.grab=false;
        if(begin_latch(a))return play(a,4132,0,4,false);
    }
    if(attached_node(s->id)){
        if(!follow_latch(a,s->id,f))return drop_latch(a);
        if(power_state.attached.surface&&s->id!=4141)return play(a,4141,0,4,false);
    }
    strike(a,f);
    /* Allow the follow-up button while ZL is still down. These nodes
     * expose no same-key Silkbind entry. */
    unsigned key=ground_choice(a,held,pressed,command(held,pressed),f);
    if((held&ZL)&&!(held&L)){
        if((pressed&(R|ZR))&&(s->id==4462||s->id==4460||s->id==4218||s->id==4219))
            key=SA_R;
        if((pressed&X)&&!(held&A)&&(s->id==4232||s->id==4233||s->id==4239||s->id==4240))
            key=SA_X;
    }
    if((s->id==4065||s->id==4072||air_thrust(s->id)||s->id==4066||s->id==4067||s->id==4132||s->id==4133)
        &&key==SA_BOTH&&(pressed&X))key=SA_X;
    if(s->id==4066||s->id==4067||s->id==4133){
        if(key==SA_X)combat.since_x=0.f;
        else if(f>combat.previous)combat.since_x+=f-combat.previous;
        bool release=combat.since_x>s->repeat&&!combat.pending;
        if(s->id==4066&&release&&f>=40.f)return play(a,4070,90,4,false);
        if(s->id==4067&&release&&f<42.f)return play(a,4070,90,4,false);
        if(s->id==4133){
            if(f>=SA_STICK_LOOP)return play(a,4134,0,10,false);
            if(release)return play(a,4141,0,4,false);
        }
    }
    if((s->id==4459||s->id==4463)&&f>=50.f){
        play(a,4462,50,0,false);
        if(!permitted(2,gauge(a)))return play(a,4461,0,10,false);
        if((pressed&(R|ZR))&&!(held&L))key=SA_R;
        if(key)buffer(a,intent(a,key,true),50);
        dispatch_gate(a,50);
        return 1;
    }
    if(combat.pair_face)combat.pair_time+=F(a,0x1c);
    if(key&&!(air_thrust(s->id)&&key==SA_X&&touch_gate(s->id,f)))
        buffer(a,intent(a,key,true),f);
    /* The last sample of MOT144 is F92. GU hands off on the preceding
     * step, so flush a reserved F92 command before the release fallback. */
    float last=motions[s->mid].length-1.f;
    float at=f+F(a,0x1c)>=last?last:f;
    if(wire_reserved(a,s->id,f))return 1;
    bool pairing=awaiting_pair(a,held,pressed,key,f);
    bool waiting=sa_chord_waiting(s->id);
    if((!pairing||at>=last)&&dispatch_gate(a,at))return 1;
    /* Group action callbacks precede the common X+A chord resolver. On
     * this tick an input can coincide with e.g. MOT10's F38 move edge.
     * The next ticks are covered by the actual queued request. */
    bool chord=(held&ZL)&&!(held&L)&&((pressed&(X|A))||
        ((pressed&ZL)&&(held&(X|A))==(X|A)));
    if(!combat.pending&&!wire.pending&&!combat.tail.key&&!chord&&!waiting){
        /* 4220/7169 enters the axe loop directly. Cmd 8 at F120 wins. */
        if((s->id==4218||s->id==4219)&&f>=120.f&&H(a,0x1410)>=50)
            return start_walk(a,797,0,10,H(a,0xfec));
        if(walk_exit(a,s,at))return 1;
    }
    if(gait_loop(s->id))return 1;
    /* Terrain FSM gives fresh commands priority over IsGround. */
    if(ledge_source(s->id)&&(!BYTE(a,0x2505)||
        (F(a,0x44)<=F(a,0x10f0)+1.f&&F(a,0x1014)<=0.f))){
        bool move=H(a,0x1410)>=50,large=wire.air_age>=59.999f;
        unsigned land=ledge_land(s->id,large,move);
        land_stop(a);
        return play(a,land,0,!large||land==531||land==537?4:10,false);
    }
    if(s->mid==106){
        if(key==SA_A)combat.since_a=0.f;
        else if(f>combat.previous)combat.since_a+=f-combat.previous;
        /* On the actual stop tick the shared chord resolver runs after
         * this callback. Hold only for a legal scroll swap or paid route. */
        if(chord){
            unsigned art=sa_art_id(combat.options,combat.page,(held&A)!=0);
            waiting=waiting||(held&(X|A))==(X|A)||
                    (combat.bugs>=arts[art].cost&&wire_input(s->id,art,f));
        }
        if(swing(a,f,waiting))return 1;
    }
    combat.previous=f;
    if(s->cut?f>=s->cut:f+F(a,0x1c)>=motions[s->mid].length-1)
        return advance(a);
    return 1;
}


#include "reaction.inc"
