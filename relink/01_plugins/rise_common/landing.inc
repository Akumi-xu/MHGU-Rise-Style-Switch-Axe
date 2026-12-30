/* Carry the selected medicine across wirefall stages only. A changed
 * cursor, menu, follow-up attack or interrupted carrier cancels the use. */
static unsigned fall_medicine(Word a){
    bool by_id=(FIELD(Word,a,0x2500)&0x400)!=0;
    unsigned cursor=FIELD(uint16_t,a,by_id?0x329c:0x3298);
    Word row=call(by_id?0x28802c:0x287fec,a,cursor,2,0);
    return row?FIELD(uint16_t,row,0):0;
}
static bool drink_after_fall(Word a,unsigned item){
    typedef Word (*Resolve)(Word,uint16_t*,uint16_t*,uint16_t*,Word*,Word,uint16_t*,Word*);
    Word entry=FIELD(Word,FIELD(Word,a,0),0x5b8);
    if(!item||entry!=base+0x2f80f8||fall_medicine(a)!=item)return false;
    uint16_t group=0,action=0,param=12,detail=0xffff;
    Word related=0,heading=FIELD(Word,a,ADVANCE_TARGET_HEADING);
    Word ok=((Resolve)(uintptr_t)entry)(a,&group,&action,&param,&heading,item,&detail,&related);
    forge_log(1,"[rise-sa] wirefall item=%u result=%u action=%u:%u",item,ok,group,action);
    if(ok!=1||group!=1||action!=85||related)return false;
    Word flags=FIELD(Word,a,0x2500);
    uint16_t old=FIELD(uint16_t,a,0x2520);
    FIELD(uint16_t,a,0x2520)=item;
    FIELD(Word,a,0x2500)=flags|0x10;
    call(0x2ab670,a,group,action,param|(detail==0xffff?0:0x20));
    if(is_action(a,group,action)){
        wiredash.actor=0;
        event(RISE_LAND);
        return true;
    }
    FIELD(uint16_t,a,0x2520)=old;
    FIELD(Word,a,0x2500)=flags;
    return false;
}
enum { FALL_LANDING=8, FALL_ITEM_SHIFT=8 };
static bool fall_item_allowed(unsigned held){
    return !(held&(PAD_L|PAD_ZL))&&!scroll_menu_open()&&!forge_graphics_isMenuOpen();
}
static unsigned sa_gait_action(Word a,unsigned held){
    unsigned sprint=(ctx.options&SPLIT)||!native_swapped()?PAD_R:PAD_ZR;
    if((held&sprint)&&!(held&PAD_L)&&FIELD(float,a,ROLL_STAMINA)>150.f)return 2;
    return FIELD(uint16_t,a,STICK_MAGNITUDE)>=110?1:0;
}
/* Keep the wirefall landing tag, but discard unspent commands and items.
 * A closed input path must still allow natural movement and motion ends. */
static void cancel_travel_orders(void){
    wiredash.follow&=FALL_LANDING;
    wiredash.attack=0;
    wiredash.evade=false;
    wiredash.pending_wire=0;
    wiredash.pending_swap=false;
}
/* Resolve only the wire-specific landing. Let GU select walking, rolling,
 * draw and sheath clips so Base Movement sees the real weapon and form. */
static void update_wire_landing(Word a,float f,unsigned pressed,unsigned held){
    const struct WireLandMotion *land=&wire_land_motions[wiredash.landing];
    if(!gameplay_pad()||(held&PAD_L)||scroll_menu_open()||forge_graphics_isMenuOpen()){
        cancel_travel_orders();
        pressed=0;
    }
    if(wiredash.pending_swap&&f>=land->wire){
        wiredash.pending_swap=false;
        swap_scroll(a);
        if(!wire_landing_active(a))return;
    }
    if(wiredash.pending_wire && f>=land->wire){
        unsigned kind=wiredash.pending_wire-1;
        wiredash.pending_wire=0;
        if(start_wiredash(a,kind))return;
    }
    if(!(held&PAD_ZL)){
        if((pressed&PAD_X)&&f>=land->draw-land->draw_pre)wiredash.follow|=WIRE_FOLLOW_SWORD;
        /* The carrier reads the edge before the displayed motion advances. */
        if((pressed&PAD_B)&&land->roll&&f+FIELD(float,a,0x1c)>=land->roll-land->roll_pre)
            wiredash.follow|=WIRE_FOLLOW_ROLL;
    }
    if(wiredash.follow&FALL_LANDING){
        if(!fall_item_allowed(held)||wiredash.pending_wire||wiredash.pending_swap||
           (wiredash.follow&(WIRE_FOLLOW_SWORD|WIRE_FOLLOW_ROLL)))wiredash.follow&=255;
        else{
            if(pressed&PAD_Y)wiredash.follow=(wiredash.follow&255)|(fall_medicine(a)<<FALL_ITEM_SHIFT);
            unsigned item=wiredash.follow>>FALL_ITEM_SHIFT;
            if(item&&f<(land->item?land->item:land->move))return;
            if(item&&f>=(land->item?land->item:land->move)){
                wiredash.follow&=255;
                if(drink_after_fall(a,item))return;
            }
        }
    }
    bool move=FIELD(uint16_t,a,STICK_MAGNITUDE)>=50;
    /* Spend the buffered edge at its first opening, even if stamina is
     * short. Regeneration alone must not start a roll or block walking. */
    bool roll_due=land->roll && f>=land->roll && (wiredash.follow&WIRE_FOLLOW_ROLL);
    if(roll_due)wiredash.follow&=~WIRE_FOLLOW_ROLL;
    unsigned next=0;
    if((wiredash.follow&WIRE_FOLLOW_SWORD)&&f>=land->draw)next=1;
    else if(roll_due&&FIELD(float,a,ROLL_STAMINA)>=150.f)next=6;
    else {
        if(wiredash.landing==WIRE_LARGE_RUN&&move&&f>=30.f&&f<=34.f&&
           wire_steer(a,FIELD(uint16_t,a,HEADING))==WIRE_BACK&&play_wire_landing(a,WIRE_LARGE_TURN)){
            wiredash.land_heading=input_heading(a);
            return;
        }
        /* Follow the source slide's authored pivot once. Hand off the gait
         * to GU afterwards, without replacing Base Movement's root curve. */
        if(land->pivot&&!wiredash.pivot_checked&&f>=land->pivot){
            wiredash.pivot_checked=true;
            if(move){
                enum WireHeading turn=wire_steer(a,wiredash.land_heading);
                unsigned direction=turn==WIRE_LEFT?1:turn==WIRE_RIGHT?2:0;
                unsigned entry=wiredash.landing-WIRE_SLIDE_FRONT;
                if(entry<ARRAY_SIZE(wire_slide_runs)&&stage_wire_landing(a,WIRE_SLIDE_RUN,
                   wire_slide_runs[entry][direction].slot,wire_slide_runs[entry][direction].length,direction?4:10)){
                    if(direction)wiredash.land_heading=wire_steered_heading(wiredash.land_heading,turn);
                    return;
                }
            }
        }
        unsigned gate=wiredash.landing==WIRE_MIDDLE_WAIT?wire_land_motions[WIRE_MIDDLE_RUN].move:land->move;
        if(wiredash.landing==WIRE_SLIDE_RUN&&move&&wire_steer(a,wiredash.land_heading)==WIRE_BACK)gate=5;
        bool ready=move&&f>=gate;
        if(f+FIELD(float,a,0x1c)<wiredash.land_length&&!ready)return;
        if(ready&&!wiredash.pending_wire&&!wiredash.pending_swap&&!(wiredash.follow&~FALL_LANDING)&&
           !scroll_menu_open()&&!forge_graphics_isMenuOpen()){
            face_heading(a,input_heading(a));
            finish_wire_landing(a);
            request_action(a,2,sa_gait_action(a,held));
            event(RISE_LAND);
            return;
        }
    }
    if(move)face_heading(a,input_heading(a));
    else if(wiredash.landing>=WIRE_SLIDE_FRONT)face_heading(a,wiredash.land_heading);
    finish_wire_landing(a);
    request_action(a,1,next);
    event(RISE_LAND);
}

