static bool combat_active(Word a){
    if(!a||!active||a!=ctx.actor||FIELD(Word,a,0)!=base+active->vtable||
       FIELD(Word,a,0x13c8)||FIELD(int16_t,a,0x13d6)<=0)return false;
    Word equip=FIELD(Word,a,EQUIP_RECORD);
    return registered(equip)==active&&coop_selected()&&!FIELD(uint8_t,equip,NATIVE_STYLE);
}
static bool scroll_auto_evade;
static unsigned scroll_redirection_area;
static bool scroll_evade_invulnerable(Word a){
    return scroll_bound(a)&&scroll_auto_evade&&FIELD(float,a,MAIN_FRAME)<17.f;
}
static bool redirection_bound(Word a){
    return scroll_bound(a)||sa_book_active(a);
}
static bool begin_scroll_evade(Word a,bool automatic){
    if(!(automatic?redirection_bound(a):scroll_bound(a))||scroll_pose==SCROLL_EVADE_SWORD||
       FIELD(float,a,ROLL_STAMINA)<150.f)return false;
    uint16_t yaw=automatic?FIELD(uint16_t,a,HEADING)+32768:input_heading(a);
    face_heading(a,yaw);
    scroll_actor=0;
    request_action(a,1,6);
    return is_action(a,1,6);
}
static bool morph_weapon_entry(Word addr,Word first,Word second){
    Word a=FIELD(Word,base,addr),b=FIELD(Word,base,addr+4);
    return (a==first&&b==second)||(a==0xe51ff004&&b&&!(b&3));
}
#include "redirect.inc"
static void swap_scroll(Word a){
    bool landing=wire_landing_active(a);
    if(FIELD(uint8_t,a,PHYSICS_MODE))return;
    if(!landing&&(FIELD(uint8_t,a,DRAWN)&1)){
        sa_book_request(a);
        return;
    }
    if(!landing&&!scroll_idle(a))return;
    if(landing){
        const struct WireLandMotion *land=&wire_land_motions[wiredash.landing];
        float f=FIELD(float,a,MAIN_FRAME);
        if(f<land->wire){
            if(f>=(float)land->wire-land->swap_pre){
                wiredash.pending_swap=true;
                wiredash.pending_wire=0;
            }
            return;
        }
    }
    bool drawn=FIELD(uint8_t,a,DRAWN)&1;
    /* A weapon must supply its own drawn poses. In the common-only adapter,
       keep GU's current drawn pose and change only the binding page. */
    if(!drawn){
        unsigned pose=is_action(a,2,2)?SCROLL_DASH:SCROLL_SHEATHED;
        unsigned slot=27+pose;
        if(!landing)request_action(a,16,SCROLL_ACTION);
        else finish_wire_landing(a);
        if(!is_action(a,16,SCROLL_ACTION))return;
        if(!play_blade_motion_blended(a,slot,0,1,5)){
            request_action(a,1,0);
            return;
        }
        scroll_actor=a;
        scroll_slot=slot;
        scroll_pose=pose;
        scroll_redirection_area=ctx.area;
    }
    sa_book_commit(a);
}
void sa_book_commit(Word a){
    bool drawn=FIELD(uint8_t,a,DRAWN)&1;
    scroll_blue^=1;
    scroll_hud_age=0;
    scroll_hud_first_frame=true;
    scroll_redirection_area=ctx.area;
    event(RISE_SWAP);
    sa_signal(AV_SWAP,a,scroll_blue,0,0);
    forge_log(1,"[rise-base] swap page=%u drawn=%u free=%u",scroll_blue,drawn,free_count());
}
static void update_swap(Word a){
    Word pad=gameplay_pad();
    float f=FIELD(float,a,MAIN_FRAME);
    if(pad&&!scroll_menu_open()&&!weapon_commands_suppressed(a)&&(FIELD(Word,pad,PAD_PRESSED)&PAD_B)&&
       (scroll_pose==SCROLL_DASH||f>=70.f)&&begin_scroll_evade(a,false))return;
    if(f+FIELD(float,a,0x1c)>=(scroll_pose==SCROLL_DASH?32.f:128.f)||
       (f>=70.f&&FIELD(uint16_t,a,STICK_MAGNITUDE)>=50)){
        scroll_actor=0;
        request_action(a,1,0);
    }
}
