/* GU owns the carrier, the field collision and the time step. Velocities in
 * the source actions are metres per 60 Hz tick. GU positions use cm. */
static void remember_flight(Word a){
    if(BYTE(a,0x2505)!=2||!(F(a,0x1024)<0.f))return;
    for(unsigned j=0;j<3;j++)wire.velocity[j]=F(a,0x1010+4*j);
    wire.gravity=F(a,0x1024);
    wire.last_y=F(a,0x44);
}
static void launch_blade(Word a,float up,float forward,float gravity){
    uint16_t yaw=H(a,0xfec);
    BYTE(a,0x2505)=2;
    BYTE(a,0x2ed3)=1;
    F(a,0x1010)=sa_sin(yaw)*forward;
    F(a,0x1014)=up;
    F(a,0x1018)=sa_sin(yaw+16384)*forward;
    F(a,0x1024)=gravity;
    remember_flight(a);
}
static void flight_vector(Word a,unsigned source){
    const struct SaVector *v=source_vector(source);
    if(!v)return;
    launch_blade(a,v->up,v->forward,v->gravity);
    wire.drive=v->drive;
}
/* Sunbreak EscapeMutekiTimer type 9, EquipSkill_064 Lv3 / Lv5.
 * Map GU's active Evasion tier once per cast. Negative Evasion follows
 * GU's 6/12 ratio. Never extend a native roll or a later attack. */
static float step_duration(int tier){
    return SA_INV_2*(tier>=2?2.1f:tier==1?1.6f:tier<0?.5f:1.f);
}
static void wire_enter(Word a,unsigned id,unsigned from){
    wire.close=0;
    if(id!=4465||from!=4464)wire.counter_armor_end=0;
    if(flight_id(id)&&!flight_id(from)){
        wire.air_age=0;
        wire.diving=false;
        wire.drive=0;
    }
    switch(id){
        case 4450:case 4451:case 4453:case 4454:{
            Word e=U(a,0x13c4);
            int tier=base&&e&&U(e,0x18c)?(int)invoke(0x2a69dc,a,0,0,0):0;
            wire.step_inv=step_duration(tier);
            forge_log(1,"[rise-sa] step node=%u tier=%d inv100=%u",id,tier,(unsigned)(wire.step_inv*100.f+.5f));
            break;
        }
        case 4218:case 4219:wire.charged=false;break;
        case 529:case 553:case 4148:case 4193:
        case 4134:case 4135:case 4232:case 4239:
        case 4235:case 4231:
            wire.air_age=0;
            wire.diving=false;
            flight_vector(a,id==4235?4371:id==4231?4305:id);
            break;
        case 4459:case 4463:
            wire.drain=0;
            break;
        case 4464:
            wire.counter_in=wire.created=false;
            break;
        case 4465:
            power_state.charge=0;
            power_state.high=duration_ticks(SA_AMP_TIME);
            sa_signal(AV_HIGH,a,0,0,0);
            power_state.fade=SA_WAIT;
            if(power_state.hit[1].row==7)BYTE(a,0x3025+SA_EXTRA)=0;
            forge_log(1,"[rise-sa] counter success high=%u",(unsigned)power_state.high);
            break;
    }
    if(from==4229&&id!=4229)BYTE(a,0x3025)=0;
}
static unsigned wire_source(Word a){
    if(owns_ground(a))return combat.node->id;
    unsigned g=H(a,0x2506),n=H(a,0x250a);
    if((g==1&&!n)||(g==2&&n<=3))return U(a,0x3328)?3987:236;
    return 0;
}
/* CmdType 12 is the same left sector as Swap Evade (2936 / 4469).
 * A neutral, forward, back or right input takes the default right leaf. */
static unsigned wire_step_node(bool sword,int16_t delta){
    bool left=delta>=8192&&delta<24576;
    return sword?(left?4453:4454):(left?4451:4450);
}
static bool wire_start(Word a,unsigned id,struct Intent in,unsigned blend){
    if(id>WYVERN_AIR||!sa_can_pay(a,arts[id].cost))return false;
    bool sword=U(a,0x3328);
    unsigned node=0;
    struct Gauge g=gauge(a);
    switch(id){
        case GAMBIT:node=sword?4222:4221;break;
        case WYVERN:node=sword?(permitted(2,g)?4227:4238):(can_morph(g)?4230:4238);break;
        case WIRE_STEP:node=wire_step_node(sword,in.direction?in.yaw-H(a,0xfec):0);break;
        case CHARGER:node=sword?4219:4218;break;
        case COUNTER:node=sword?4459:4463;break;
        case WYVERN_AIR:node=4235;break;
        default:return false;
    }
    if(!owns_ground(a)){
        invoke(0x2ab670,a,16,2,0);
        if(H(a,0x2506)!=16||H(a,0x250a)!=2)return false;
    }
    if(id!=WIRE_STEP&&in.direction)face(a,in.yaw);
    play(a,node,0,blend,false);
    if(!owns_ground(a)||combat.node->id!=node)return false;
    if(!sa_pay(a,id,arts[id].cost,arts[id].cooldown))return false;
    start_wind();
    return true;
}
static bool wire_reserved(Word a,unsigned source,float f){
    const struct SaArtEdge *e=wire.pending;
    if(!e)return false;
    if(e->source!=source||combat.page!=wire.page){wire.pending=0;return false;}
    if(f<e->open)return false;
    wire.pending=0;
    return wire_start(a,wire.id,wire.input,e->blend);
}
static const struct SaArtEdge *wire_gate(unsigned source,unsigned id,float at){
    const struct SaArtEdge *best=0;
    unsigned mask=(1u<<id)|(id==WYVERN?32u:0u);
    /* The evade guide queries both bindings every frame. Jump to this
     * source's contiguous rows without traversing the whole move list. */
    unsigned lo=0,hi=sizeof sa_edges/sizeof *sa_edges;
    while(lo<hi){
        unsigned mid=(lo+hi)/2;
        if(sa_edges[mid].source<source)lo=mid+1;
        else hi=mid;
    }
    for(unsigned i=lo;i<sizeof sa_edges/sizeof *sa_edges&&sa_edges[i].source==source;i++){
        const struct SaArtEdge *e=sa_edges+i;
        if(!(mask&e->mask)||at+e->pre<e->open||(e->end&&at>e->end))continue;
        /* Wild Swing lists F54 before F12, both accepting input from F0. */
        if(!best||e->open<best->open)best=e;
    }
    return best;
}
/* A late command on MOT106 is owned by the following swing, even when
 * 4090 loops to itself. Never arm F12 against the ending motion's clock. */
static unsigned wire_command(unsigned id){
    return id==CHARGER||id==COUNTER?SA_SILK_A:SA_SILK_X;
}
static const struct SaArtEdge *next_swing_wire(unsigned source,unsigned id,float at){
    const struct Node *s=state_by_id(source);
    if(s->id!=source||s->mid!=106||!can_reserve(s,wire_command(id),at))return 0;
    return wire_gate(s->next,id,s->start);
}
static bool wire_input(unsigned source,unsigned id,float at){
    return wire_gate(source,id,at)||next_swing_wire(source,id,at);
}
static void queue_wire(const struct SaArtEdge *e,unsigned id,struct Intent in,unsigned page,bool carry){
    sa_cancel_orders();
    wire.id=id;
    wire.input=in;
    wire.page=page;
    if(carry){
        combat.reserve=in;
        combat.reserve.key=wire_command(id);
    }else wire.pending=e;
}
/* Check the original route and direction before the X+A chord delay.
 * A tap in midair must not become a ground skill. A queued grounded
 * skill must not be redirected by a walk transition during the delay. */
void sa_capture_wire(Word a,unsigned key,unsigned bugs,struct SaWirePress *press){
    *press=(struct SaWirePress){0};
    unsigned n;
    bool movement=false;
    bool owned=owns_ground(a);
    if(owned){
        n=combat.node->id;
        /* Ground attack links also need their exact pre-input frame.
         * Never reinterpret an airborne follow-up as a grounded cast. */
        movement=!flight_id(n)&&n!=4141;
    }else if(H(a,0x2506)==4){
        bool walk=H(a,0x250a)==1;
        n=U(a,0x3328)?(walk?4148:4193):(walk?529:553);
    }else return;
    struct Intent in=intent(a,0,owned);
    float f=F(a,0x500);
    unsigned id=sa_art_id(combat.options,combat.page,key);
    bool reserve=movement&&bugs>=arts[id].cost&&wire_input(n,id,f);
    *press=(struct SaWirePress){n,in.yaw,in.direction,movement,reserve,f};
}
static bool accepts_wire_press(const struct SaWirePress *press,unsigned id,const struct SaArtEdge *now){
    if(!press->source)return now->mask!=32;
    if(press->moving)return now->mask!=32&&wire_gate(press->source,id,press->frame)!=0;
    return now->mask==32&&wire_gate(press->source,id,0.f)!=0;
}
static const struct SaArtEdge *wire_route(const struct SaWirePress *press,unsigned source,
                                         unsigned id,float f,float elapsed,bool *carry){
    *carry=false;
    float at=f>elapsed?f-elapsed:0;
    if(press->moving&&press->source==source)at=press->frame;
    const struct SaArtEdge *e=wire_gate(source,id,at);
    if(e&&accepts_wire_press(press,id,e))return e;
    if(!press->moving||!press->reserved||wire_gate(press->source,id,press->frame))return 0;
    e=next_swing_wire(press->source,id,press->frame);
    if(!e)return 0;
    /* The four-tick chord can finish after MotionEnd. Accept only
     * the immediate successor, still before its first legal gate. */
    *carry=source==press->source&&f>=press->frame;
    return *carry||(source==e->source&&f<=e->open)?e:0;
}
bool sa_request(const RiseContext *ctx,unsigned key,float elapsed,const struct SaWirePress *press){
    Word a=ctx->actor;
    if(key>1||ctx->page>1||!equip_next||!damage_orig||!a||!(BYTE(a,0x2749)&1)||
       (BYTE(a,0x2505)&&!sa_airborne(a))||U(a,0x3328)>1||!ground_ready(a))return false;
    unsigned source=wire_source(a),id=sa_art_id(ctx->options,ctx->page,key);
    if(!source)return false;
    float f=F(a,0x500);
    bool carry;
    const struct SaArtEdge *e=wire_route(press,source,id,f,elapsed,&carry);
    if(!e)return false;
    if(ctx->available<arts[id].cost){
        forge_log(1,"[rise-sa] insufficient skill=%u free=%u source=%u",id,ctx->available,source);
        return false;
    }
    unsigned action=e->mask==32?WYVERN_AIR:id;
    struct Intent in=press->source?(struct Intent){press->yaw,0,press->direction}:intent(a,0,owns_ground(a));
    if(!carry&&f>=e->open)return wire_start(a,action,in,e->blend);
    queue_wire(e,action,in,ctx->page,carry);
    return true;
}
/* An X/A pressed just before ZL can already have started the first
 * swing. Limit the correction to untouched idle/walk openers. */
static bool wire_opener(unsigned n,unsigned key){
    if(key)return n==4098||n==4057;
    return n==4081||n==4085||n==4211||n==4042||n==4047;
}
bool sa_promote_wire(const RiseContext *ctx,unsigned key,unsigned before){
    Word a=ctx->actor;
    if(!owns_ground(a)||BYTE(a,0x2505)||!(BYTE(a,0x2749)&1)||!damage_orig||
       !wire_opener(combat.node->id,key)||F(a,0x500)>9.f||combat.next_hit||
       combat.pending||wire.pending||BYTE(a,0x3025))return false;
    unsigned id=sa_art_id(ctx->options,ctx->page,key);
    const struct SaArtEdge *e=wire_gate(combat.node->form?3987:236,id,0.f);
    if(!e||ctx->available<arts[id].cost)return false;
    unsigned paid=U(a,0x332c);
    /* Native openers and managed walks both debit four on sword start.
     * Only restore an observed debit, never award gauge during free sword. */
    if(combat.node->delta==-4&&before<=100&&paid+4==before)U(a,0x332c)=before;
    if(wire_start(a,id,intent(a,0,true),e->blend))return true;
    U(a,0x332c)=paid;
    return false;
}
static unsigned wire_update(Word a,float f,Word pressed){
    unsigned id=combat.node->id;
    /* AngleSpeed type 8 on both Gambit entries. Keep the tether straight.
     * Use GU's camera direction and the landing turn rate after detachment.
     * Integrate only elapsed action frames, never repeated hit-stop samples. */
    if((id==4221||id==4222)&&!combat.pending&&
       !(f>=160.f&&(pressed&(A|R|ZR))&&intent(a,0,true).direction==BACK)&&
       f>70.f&&combat.previous<180.f&&H(a,0x1410)>=50){
        float dt=(f<180.f?f:180.f)-(combat.previous>70.f?combat.previous:70.f);
        if(dt>0.f)face(a,steer(H(a,0xfec),intent(a,0,false).yaw,(unsigned)(dt*938.7347f+.5f)));
    }
    if(id==4218||id==4219){
        if(!wire.charged&&f>=100.f){
            wire.charged=true;
            adjust_gauge(a,(int)sword_credit(a,SA_FREE_GAIN));
            power_state.refill=SA_WAIT;
            combat.free_sword=SA_FREE_TIME;
            forge_log(1,"[rise-sa] charger f=%u gauge=%u free=%u",(unsigned)f,U(a,0x332c),SA_FREE_TIME);
        }
    }else if(flight_id(id)){
        float step=F(a,0x1c);
        wire.air_age+=step;
        if(!wire.diving&&(id==4231||id==4235)&&f>=43.f){
            wire.diving=true;
            flight_vector(a,id==4235?4372:4306);
        }else if(wire.diving&&wire.drive){
            unsigned yaw=H(a,0xfec);
            F(a,0x1010)+=wire.drive*step*sa_sin(yaw);
            F(a,0x1018)+=wire.drive*step*sa_sin(yaw+16384);
        }
        remember_flight(a);
        /* Air attack startup is allowed to complete on very short drops.
         * Only a node with an IsGround edge can enter its landing clip. */
        if(!ledge_source(id)){
            bool floor=F(a,0x44)<=F(a,0x10f0)+1.f&&F(a,0x1014)<=0.f;
            const struct SaTouch *link=touch_gate(id,f);
            if(link&&(floor||!BYTE(a,0x2505)))return air_touchdown(a,link);
        }
        if(wire.air_age>240.f&&F(a,0x1014)<=0.f)return finish(a,4,1);
    }else if(wire.close&&f>=wire.close){
        close_flight_hit(a);
        wire.close=0;
    }
    else if(id==4462||id==4460){
        wire.drain+=f>combat.previous?f-combat.previous:0;
        while(wire.drain>=SA_DRAIN_TIME){
            wire.drain-=SA_DRAIN_TIME;
            adjust_gauge(a,-(int)SA_DRAIN_VALUE);
        }
        if(!permitted(2,gauge(a)))return play(a,4461,0,10,false);
    }else if(id==4464&&f>=SA_RELEASE_START){
        if(!wire.created){wire.created=true;emit_burst(a,7);}
        if(wire.counter_in){
            /* MOT185 resets its clock. Keep only the unspent part of
             * 4467's timer, independent of Muteki and DamageReduce. */
            wire.counter_armor_end=f>=SA_RELEASE_ARMOR_START&&f<SA_RELEASE_ARMOR_END?
                                   SA_RELEASE_ARMOR_END-f:0.f;
            return play(a,4465,0,10,false);
        }
    }
    return 0;
}
