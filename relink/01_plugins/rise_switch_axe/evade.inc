/* Let GU initialise 1:6 once. It owns stamina, skills, terrain contacts,
 * and the countdown consulted by the native damage path. Keep the input
 * direction of the successful B across the action handoff. */
static unsigned request_escape(Word a,const struct Gate *w,struct Intent in,float f){
    if(!can_evade(F(a,0x13e0))||BYTE(a,0x2505))return 0;
    unsigned target=w->target;
    uint16_t yaw=H(a,0xfec);
    uint16_t reference=combat.buffered_heading;
    if(target==2936||target==4469){
        in=intent(a,SA_DODGE,true);
        reference=yaw;
    }
    const struct Escape *e=escape_target(target,in.direction?in.yaw-reference:0);
    if(!e)return 0;
    if(target==SA_FREE_ROLL_0||target==SA_FREE_ROLL_1)yaw=in.yaw;
    escape_request=(struct EscapeRequest){a,e,yaw,w->blend,false};
    forge_log(1,"[rise-sa] from=%u cmd=24 dir=%u f=%u to=%u",combat.node->id,in.direction,(unsigned)f,e->id);
    face(a,yaw);
    finish(a,1,6);
    /* An ordinary GU action request schedules setup one tick later. Start a
     * confirmed B on the gate tick, before the outgoing root advances again. */
    if(escape_request.actor==a&&H(a,0x2506)==1&&H(a,0x250a)==6&&!BYTE(a,5))
        sa_evade_update(a,0,0,0,0,0);
    return 1;
}
static unsigned start_walk(Word a,unsigned id,unsigned start,unsigned blend,uint16_t origin){
    if(owns_ground(a)&&combat.group==2){
        face(a,origin);
        return play(a,id,(float)start,blend,false);
    }
    walk_request.actor=a;
    walk_request.id=id;
    walk_request.origin=origin;
    walk_request.start=start;
    walk_request.blend=blend;
    finish(a,2,0);
    if(walk_request.actor==a&&H(a,0x2506)==2&&!H(a,0x250a)&&!BYTE(a,5))
        sa_walk_update(a,0,0,0,0,0);
    return 1;
}
static unsigned step_entry(unsigned id){
    return id>=4320&&id<=4323?7:4;
}
static unsigned walk_exit(Word a,const struct Node *s,float f){
    bool moving=H(a,0x1410)>=50;
    /* A short tap may end during the start clip, before the loop owns
     * neutral. Keep attack, roll and wire requests ahead of this exit. */
    if(!moving&&combat.group==2&&evade_walk(s->id)&&!gait_loop(s->id)&&
       !gait_stop(s->id)&&s->id!=291&&s->id!=293)
        return start_walk(a,s->form?4315:1884,10,6,H(a,0xfec));
    const struct WalkExit *w=walk_gate(s->id,f,moving);
    if(!w)return 0;
    if(s->form&&!permitted(2,gauge(a)))return play(a,4080,0,10,false);
    struct Intent in=intent(a,0,false);
    uint16_t origin=H(a,0xfec);
    unsigned id=in.direction==BACK?w->back:w->front;
    if(!id)id=step_start(s->form,in.yaw-origin,(BYTE(a,0x4b6)&4)!=0);
    /* Keep the sampled outgoing yaw, including partial turns (e.g. Sword
     * F14). GU steers the next strides toward the live stick. */
    unsigned start=gait_stop(id)&&gait_loop(s->id)?10:gait_stop(s->id)?step_entry(id):w->start;
    return start_walk(a,id,start,w->blend,origin);
}

/* Replace only the single native roll bind during the synchronous 1:6
 * initialiser to blend from the outgoing attack, without an intervening
 * GU roll pose. The separate root fix concerns only idle starts. */
Word __attribute__((pcs("aapcs-vfp"))) sa_evade_bind(Word a,Word layer,Word motion,
                                           Word flags,float blend,float start,float rate){
    struct EscapeRequest *q=binding_escape;
    if(q&&q->actor==a&&!layer&&motion==28&&H(a,0x2506)==1&&H(a,0x250a)==6){
        const struct Node *s=state_by_id(q->evade->id);
        binding_escape=0;
        face(a,q->yaw);
        motion=5000+bind_slot(motions[s->mid].slot);
        flags|=0x81;
        blend=q->blend>2?q->blend-2.f:0.f;
        start=0.f;rate=1.f;
    }
    PlayMotion native=(PlayMotion)(uintptr_t)(base+0x2a1d8c);
    if(!layer&&a&&a==grip_owner){
        idle_slot=0;
        if((BYTE(a,0x2749)&1)&&!BYTE(a,0x2505)){
            /* GU reads the clip again on later ticks. Bind the actual
             * loop through a free rotating slot, as on Charge Blade. */
            if((motion==5001||motion==5020)&&H(a,0x2506)==1&&!H(a,0x250a)&&ground_ready(a)){
                /* GU may request 5001 again when a rotating slot was 5,
                 * even with Sword Mode still active. Trust the live form. */
                unsigned mid=U(a,0x3328)?17:1;
                unsigned slot=bind_slot(motions[mid].slot);
                Word result=native(a,layer,5000+slot,flags|0x81,blend<8.f?8.f:blend,start,rate);
                if(H(a,0x4b4)==0x500+slot)idle_slot=slot;
                return result;
            }
            /* Native morph and discharge carriers render one update
             * before take_over starts MOT 120/121 or 116. */
            if(H(a,0x2506)==16&&(((motion==5140||motion==5141)&&H(a,0x250a)<=1)||
               (motion==5122&&H(a,0x250a)==20))&&ground_ready(a)){
                flags|=0x81;
                blend=8.f;
            }
        }
    }
    return native(a,layer,motion,flags,blend,start,rate);
}
/* Only the GU setup tick runs for an imported roll. Restore the movement
 * term from 0x2cf8a4 (roll) or W08 0x2dffbc (step), never the stock root,
 * stamina charge or invulnerability. The GU interval helpers account for
 * partial motion samples, hitstop and the end of a window. */
static bool evade_extender(Word a,unsigned id){
    switch(id){
    case 238:case 239:case 240:case 243:
    case 3993:case 3994:case 3995:case 4004:case 4013:
        return gu_skill(a,166)||gu_skill(a,267)||gu_skill(a,285)||gu_skill(a,318);
    default:return false; /* Switch Skill Swap Evade owns its own travel. */
    }
}
static void extend_evade(Word a,unsigned id){
    typedef void (__attribute__((pcs("aapcs-vfp"))) *Window)(Word,float*,float,float);
    typedef void (__attribute__((pcs("aapcs-vfp"))) *Until)(Word,float*,float);
    typedef void (__attribute__((pcs("aapcs-vfp"))) *Travel)(Word,float,float);
    bool step=id!=240&&id!=243&&id!=4013;
    bool side=id==238||id==239||id==3993||id==3995;
    bool reverse=id==239||id==243||id==3995||id==4004;
    float span=0.f;
    if(step)((Until)(uintptr_t)(base+0x281660))(a,&span,20.f);
    else ((Window)(uintptr_t)(base+0x281748))(a,&span,10.f,40.f);
    if(span>0.f){
        float speed=step?4.f:5.f;
        ((Travel)(uintptr_t)(base+(side?0x280254:0x280310)))(a,reverse?-speed:speed,span);
    }
}
static unsigned ground_update(Word a,Word held,Word pressed);
Word sa_evade_update(Word a,Word b,Word c,Word d,Word held,Word pressed){
    if(owns_ground(a)){
        /* GU must still own environmental transitions and interruptions. */
        const struct Node *before=combat.node;
        if(ground_update(a,held,pressed)){
            if(combat.extend_escape&&combat.node==before&&owns_ground(a)&&
               combat.group==1&&combat.action==6&&BYTE(a,5)==2&&!BYTE(a,0x2505))
                extend_evade(a,before->id);
            return 0;
        }
        return invoke(0x2cbfcc,a,b,c,d);
    }
    if(BYTE(a,5)||!equip_next||BYTE(a,0x2505)||U(a,0x3328)>1||!ground_ready(a))
        return invoke(0x2cbfcc,a,b,c,d);
    struct EscapeRequest q=escape_request;
    escape_request.actor=0;
    if(q.actor!=a){
        unsigned from=H(a,0x2508),prev=H(a,0x250c);
        if(!((from==1&&!prev)||(from==2&&prev<=3)))return invoke(0x2cbfcc,a,b,c,d);
        bool sword=U(a,0x3328);
        q.evade=escape_by_id(sword?SA_FREE_ROLL_1:SA_FREE_ROLL_0);
        q.blend=sword?SA_FREE_BLEND_1:SA_FREE_BLEND_0;
        q.yaw=intent(a,SA_DODGE,false).yaw;
    }
    if(!q.evade)return invoke(0x2cbfcc,a,b,c,d);
    q.actor=a;
    q.deferred=false;
    binding_escape=&q;
    Word result=invoke(0x2cbfcc,a,b,c,d);
    bool bound=!binding_escape;
    binding_escape=0;
    if(!bound||H(a,0x2506)!=1||H(a,0x250a)!=6||H(a,0x4b4)!=0x500+combat.alias||
       !(BYTE(a,0x2749)&1)||BYTE(a,0x2505)){
        /* A rejected replacement that stayed a native roll must still
         * get its original reduction. Never retain it across an exit. */
        if(q.deferred&&H(a,0x2506)==1&&H(a,0x250a)==6&&H(a,0x4b4)==28)
            invoke(0x2a645c,a,0,0,0);
        return result;
    }
    float native=F(a,0x2b40);
    face(a,q.yaw);
    play(a,q.evade->id,0,q.blend,false);
    if(owns_ground(a)){
        if(q.deferred)combat.reduce=q.evade;
        combat.extend_escape=evade_extender(a,q.evade->id);
        F(a,0x2b40)=evade_invulnerability(q.evade,native);
        forge_log(1,"[rise-sa] evade=%u yaw=%u inv100=%u native100=%u stamina=%u",
                  q.evade->id,q.yaw,(unsigned)(100*F(a,0x2b40)+.5f),
                  (unsigned)(100*native+.5f),(unsigned)F(a,0x13e0));
    }
    return result;
}

/* The original group-2 carrier still handles terrain, re-presses and
 * environmental exits. Our start, loop and stop leaves own the buttons. */
static void walk_rate(Word a){
    F(a,0x273c)=F(a,0x14b0)=F(a,0x50c)=1.f;
}
Word sa_walk_update(Word a,Word b,Word c,Word d,Word held,Word pressed){
    if(!equip_next||U(a,0x3328)>1||!ground_ready(a))return invoke(0x2e5810,a,b,c,d);
    bool sword=U(a,0x3328);
    if(!owns_ground(a)){
        bool requested=walk_request.actor==a;
        uint16_t origin=requested?walk_request.origin:H(a,0xfec);
        unsigned id=requested?walk_request.id:
            step_start(sword,intent(a,0,false).yaw-origin,(BYTE(a,0x4b6)&4)!=0);
        unsigned start=requested?walk_request.start:step_entry(id),blend=requested?walk_request.blend:10;
        walk_request.actor=0;
        Word result=invoke(0x2e5810,a,b,c,d);
        if(H(a,0x2506)!=2||H(a,0x250a)||H(a,0x4b4)!=(sword?0x518:0x504)||
           BYTE(a,0x2505)||!(BYTE(a,0x2749)&1)||U(a,0x3328)!=sword)return result;
        face(a,origin);
        play(a,id,start,blend,false);
        if(owns_ground(a))walk_rate(a);
        return result;
    }
    unsigned id=combat.node->id;
    bool moving=H(a,0x1410)>=50;
    if(moving&&!gait_stop(id)){
        Word result=invoke(0x2e5810,a,b,c,d);
        if(!owns_ground(a)||BYTE(a,0x2505))return result;
    }
    walk_rate(a);
    if(sword&&!permitted(2,gauge(a))){
        play(a,4080,0,10,false);
        return 0;
    }
    ground_update(a,held,pressed);
    return 0;
}
