#include "silk.inc"
#include "../rise_switch_axe/feedback.inc"
#include "../rise_switch_axe/hud_nodes.inc"
/* GU normally turns a jump into a ledge fall at 350 units. Mask only
 * that test while the local wire carrier is airborne, including wirefall. */
static Call native_floor,native_step;
static Word sa_step(Word a,Word g,Word n,Word p){
    if((Word)(uintptr_t)__builtin_return_address(0)==base+0x2e8764&&g==4&&n==1&&
        combat_active(a)&&FIELD(uint8_t,a,PHYSICS_MODE)==2&&sa_keep_terrain(a))return 0;
    return native_step(a,g,n,p);
}
static Word wire_floor(Word a,Word b,Word c,Word d){
    if(!combat_active(a)||(!dash_airborne(a)&&!sa_airborne(a)))return native_floor(a,b,c,d);
    uint8_t jump=FIELD(uint8_t,a,JUMP_FLAG);
    FIELD(uint8_t,a,JUMP_FLAG)=0;
    Word result=native_floor(a,b,c,d);
    /* A lower follow-up surface can be detected just after GU has
     * cleared the jump bit on the previous one. Restore the live carrier
     * after the query, since restoring it in the nested call is too early. */
    if(!jump&&sa_airborne(a)&&FIELD(uint8_t,a,PHYSICS_MODE)==2&&FIELD(float,a,GRAVITY)<0.f&&
       FIELD(float,a,POSITION_Y)>FIELD(float,a,FLOOR_Y)+1.f)jump=1;
    FIELD(uint8_t,a,JUMP_FLAG)=FIELD(uint8_t,a,PHYSICS_MODE)?jump:0;
    return result;
}
static struct RiseWireRequest recovery;
static struct {unsigned face;float delay,pause;bool drawn,late;struct SaWirePress press;} pending;
static struct {
    unsigned face,gauge,before;
    float age;
    bool idle,link;
    struct SaWirePress press;
} lead;

bool sa_chord_waiting(unsigned source){
    return pending.face&&pending.drawn&&pending.press.reserved&&pending.press.source==source;
}
static void clear_keys(void){
    lead.face=0;
    lead.idle=false;
    pending.face=0;
    recovery.remaining=0.f;
}
static void update_keys(Word a){
    Word pad=gameplay_pad();
    if(!pad){clear_keys();sa_cancel_blocked_orders();return;}
    unsigned held=FIELD(Word,pad,PAD_HELD),pressed=FIELD(Word,pad,PAD_PRESSED);
    if(held&PAD_L){clear_keys();sa_cancel_blocked_orders();return;}
    if(FIELD(uint16_t,a,ACTION_GROUP)==64){
        sa_cancel_orders();
        lead.face=0;
        lead.idle=false;
        pending.face=0;
        unsigned edge=rise_recovery_edge(held,pressed,PAD_ZL|PAD_B);
        if(rise_request_ready(&recovery,FIELD(uint16_t,a,ACTION_NO),edge,ctx.step)&&try_wirefall(a))
            recovery.remaining=0.f;
        return;
    }
    recovery.remaining=0.f;
    bool drawn=FIELD(uint8_t,a,DRAWN)&1;
    if(drawn&&!(held&PAD_ZL)&&(pressed&(PAD_R|PAD_ZR|PAD_B|PAD_Y)))
        pending.face=0;
    unsigned mask=PAD_X|PAD_A;
    unsigned faces=(held&PAD_ZL)?(pressed&mask):0;
    /* Both press orders share the four-frame chord window. Never delay
     * an ordinary swing or reinterpret an old held button as a new cast. */
    lead.age+=ctx.step;
    if(!drawn||(held&(PAD_R|PAD_ZR|PAD_B|PAD_Y))||
       (held&mask)!=lead.face||lead.age>4.01f)lead.face=0;
    bool late=!faces&&(pressed&PAD_ZL)&&(held&PAD_ZL)&&lead.face;
    if(late)faces=lead.face;
    if(held&PAD_ZL)lead.face=0;
    else if(drawn&&!(held&(PAD_R|PAD_ZR|PAD_B|PAD_Y))&&
            (pressed&mask)&&(held&mask)!=mask){
        /* Keep the original evade/attack window, not the later ZL frame. */
        lead.link=!lead.idle;
        if(lead.link)sa_capture_wire(a,(pressed&mask)==PAD_A,free_count(),&lead.press);
        lead.face=(!lead.link||lead.press.reserved)?pressed&mask:0;
        lead.before=lead.gauge;
        lead.age=0.f;
    }
    lead.idle=drawn&&scroll_idle(a)&&!FIELD(uint8_t,a,PHYSICS_MODE);
    lead.gauge=FIELD(Word,a,0x332c);
    if((held&PAD_ZL)&&(((held&mask)==mask&&(pressed&(PAD_ZL|mask)))||
       (faces&&pending.face&&pending.face!=faces))){
        pending.face=0;
        swap_scroll(a);
        return;
    }
    if(!drawn&&(held&PAD_ZL)&&(pressed&PAD_ZR)){
        pending.face=0;
        queue_wiredash_input(a,DASH_AIM);
        return;
    }
    if(faces){
        pending.face=faces;
        pending.pause=0.f;
        pending.late=late&&!lead.link;
        pending.delay=late?4.f-lead.age:4.f;
        pending.drawn=drawn;
        if(late&&lead.link)pending.press=lead.press;
        else if(drawn)sa_capture_wire(a,faces==PAD_A,free_count(),&pending.press);
        return;
    }
    if(!pending.face)return;
    if(drawn!=pending.drawn){pending.face=0;return;}
    pending.delay-=ctx.step;
    /* A released chord is complete. Preserve its actual age when
     * checking the command window, even on a one-frame tap. */
    /* Wire Step only needs the next input sample for a staggered X+A.
     * Keep delay on the original clock for pre-input and late ZL routes.
     * A-first swap, other arts and sheathed wiredashes retain four ticks. */
    bool step=drawn&&pending.face==PAD_X&&sa_art_id(ctx.options,ctx.page,0)==2;
    if(pending.delay>(step?3.f:0.f)&&(!drawn||((held&PAD_ZL)&&(held&pending.face))))return;
    unsigned key=pending.face==PAD_A;
    pending.face=0;
    if(drawn){
        ctx.available=free_count();
        ctx.held=held;
        ctx.pressed=pressed;
        if(!dash_bound(a)&&!scroll_bound(a)){
            if(pending.late&&sa_promote_wire(&ctx,key,lead.before))return;
            sa_request(&ctx,key,4.f-pending.delay,&pending.press);
        }
    }
    else queue_wiredash_input(a,key?DASH_LOW:DASH_HIGH);
}
static Word allow_action(Word a,Word g,Word n,Word p){
    if(combat_active(a)){
        /* GU retries an early draw on every tick until landing. Only the
         * fresh Cmd 2 / 22 handled by sa_ledge may enter a jump attack. */
        if(g==16&&(n==48||n==56)&&sa_draw_owned(a))return 0;
        bool attack=g==16||g==32||(g==1&&n==1);
        const RiseGroundWeapon *w=rise_ground(active);
        if(w&&w->owns&&w->owns(a)){
            if(g==16)return 0;
            /* GU axe backstep and sidestep must not supersede a Rise evasion gate. */
            if(g==1&&(n==6||n==13||n==14||n==2||n==161))return 0;
        }
        if((dash_bound(a)||scroll_bound(a))&&(attack||(g==1&&n==6)))return 0;
        if(attack&&scroll_idle(a)&&!scroll_menu_open()&&!forge_graphics_isMenuOpen()){
            Word pad=gameplay_pad(),held=pad?FIELD(Word,pad,PAD_HELD):0;
            if(pending.face||((held&PAD_ZL)&&(held&(PAD_X|PAD_A|PAD_ZR))))return 0;
        }
    }
    return call(0x2ab670,a,g,n,p);
}
static bool block_orders(Word pad){
    if(pad&&!scroll_menu_open()&&!forge_graphics_isMenuOpen())return false;
    clear_keys();
    sa_cancel_orders();
    return true;
}
static Word update_walk(Word a,Word b,Word c,Word d){
    /* GU's stop waits for MotionEnd even after the stick returns. Only
     * interrupt known sheathed ground clips, never another mod's gait. */
    if(FIELD(uint16_t,a,ACTION_GROUP)==2&&!(FIELD(uint8_t,a,DRAWN)&1)&&
       FIELD(uint8_t,a,5)&&!FIELD(uint8_t,a,PHYSICS_MODE)&&combat_active(a)&&
       !scroll_menu_open()&&!forge_graphics_isMenuOpen()){
        Word pad=gameplay_pad();
        unsigned n=FIELD(uint16_t,a,ACTION_NO),clip=FIELD(uint16_t,a,MAIN_MOTION);
        if(pad&&!(FIELD(Word,pad,PAD_PRESSED)&(PAD_X|PAD_A|PAD_B|PAD_Y|PAD_ZR))){
            bool move=FIELD(uint16_t,a,STICK_MAGNITUDE)>=50;
            bool pivot=n==4&&clip==42;
            if(move&&((n==3&&clip==30)||pivot)){
                face_heading(a,input_heading(a));
                request_action(a,2,sa_gait_action(a,FIELD(Word,pad,PAD_HELD)));
            }else if(!move&&(pivot||((n==1||n==2||n==5)&&(clip==3||clip==4))||
                             (n==13&&clip==38)))request_action(a,2,FIELD_STOP_ACTION);
        }
    }
    if(FIELD(uint16_t,a,ACTION_GROUP)==2&&!FIELD(uint16_t,a,ACTION_NO)&&
       (FIELD(uint8_t,a,DRAWN)&1)&&!FIELD(uint8_t,a,PHYSICS_MODE)&&combat_active(a)){
        Word p=gameplay_pad();
        bool blocked=block_orders(p);
        return sa_walk_update(a,b,c,d,blocked?0:combat_keys(a,p,PAD_HELD),
                              blocked?0:combat_keys(a,p,PAD_PRESSED));
    }
    return call(0x2e5810,a,b,c,d);
}
/* Preserve GU's group-1 entry and collision bookkeeping. Only the drawn
 * local roll is eligible, including the first tick of a queued step. */
static Word update_evade(Word a,Word b,Word c,Word d){
    if(FIELD(uint16_t,a,ACTION_GROUP)==1&&FIELD(uint16_t,a,ACTION_NO)==6&&
       (FIELD(uint8_t,a,DRAWN)&1)&&combat_active(a)){
        Word p=gameplay_pad();
        bool blocked=block_orders(p);
        return sa_evade_update(a,b,c,d,blocked?0:combat_keys(a,p,PAD_HELD),
                               blocked?0:combat_keys(a,p,PAD_PRESSED));
    }
    return call(0x2cbfcc,a,b,c,d);
}
static Word update_ledge(Word a,Word b,Word c,Word d){
    if(combat_active(a)&&FIELD(uint16_t,a,ACTION_GROUP)==4&&
       !scroll_menu_open()&&!forge_graphics_isMenuOpen()){
        Word pad=gameplay_pad();
        if(pad&&sa_ledge(&ctx,combat_keys(a,pad,PAD_HELD),combat_keys(a,pad,PAD_PRESSED)))return 0;
    }
    return call(0x2c8110,a,b,c,d);
}
static Word update_carrier(Word a,Word b,Word c,Word d){
    if(combat_active(a)){
        if(dash_bound(a)){
            bool fall=wiredash.phase==DASH_WIREFALL_CAST||wiredash.phase==DASH_WIREFALL_FLIGHT||wiredash.phase==DASH_WIREFALL_LOOP;
            Word pad=gameplay_pad();
            if(wiredash.phase!=DASH_LAND&&(!pad||(FIELD(Word,pad,PAD_HELD)&PAD_L)||
               scroll_menu_open()||forge_graphics_isMenuOpen()))cancel_travel_orders();
            unsigned item=wiredash.follow>>FALL_ITEM_SHIFT;
            if(fall){
                if(!pad||!fall_item_allowed(FIELD(Word,pad,PAD_HELD)))item=0;
                else if(FIELD(Word,pad,PAD_PRESSED)&PAD_Y)item=fall_medicine(a);
            }
            update_wiredash(a);
            if(fall&&wiredash.actor==a){
                if(wiredash.phase==DASH_LAND)wiredash.follow|=FALL_LANDING;
                wiredash.follow=(wiredash.follow&255)|(item<<FALL_ITEM_SHIFT);
            }
            return 0;
        }
        if(scroll_bound(a)){update_swap(a);return 0;}
        const RiseGroundWeapon *w=rise_ground(active);
        if(w&&FIELD(uint16_t,a,ACTION_GROUP)==16){
            Word p=gameplay_pad();
            bool blocked=block_orders(p);
            if(w->ground&&w->ground(a,blocked?0:combat_keys(a,p,PAD_HELD),
                                      blocked?0:combat_keys(a,p,PAD_PRESSED)))return 0;
        }
    }
    return call(0x2b8178,a,b,c,d);
}
static void release_travel(Word a){
    if(a&&a==wiredash.actor){
        if(FIELD(float,a,GRAVITY)==0.f)FIELD(float,a,GRAVITY)=wiredash.gravity;
        if(wire_uses_fast_landing(a)){
            if(FIELD(float,a,PLAYER_MOTION_RATE)==1.3f)FIELD(float,a,PLAYER_MOTION_RATE)=1.f;
            if(FIELD(float,a,MAIN_MOTION_RATE)==1.3f)FIELD(float,a,MAIN_MOTION_RATE)=1.f;
        }
    }
    wiredash.actor=0;
}
static void reset_short_state(Word a){
    clear_keys();
    reset_silk(a);
    release_travel(a);
    scroll_actor=0;
    stop_wirefall_recovery_clock(a);
}
#include "native_arts.inc"
static void leave(Word a){
    release_quest_arts(a);
    if(a&&a==av.actor)sa_signal(AV_CLEAR,a,0,0,0);
    reset_short_state(a);
    ctx.actor=0;
    event(RISE_EXIT);
    active=0;
    book_session.actor=0;
    update_hud(0,0.f,0,false);
}
EXPORT void forge_onLoad(PluginInitParam *p){rise_name(p,"Rise Style - Switch Axe");}
EXPORT void forge_onInit(void){base=forge_mem_getMainTextAddr();}
EXPORT void forge_onUpdate(float dt){
    (void)dt;
    Word sampled=sampled_actor;
    sampled_actor=0;
    static unsigned frame;
    static Word owner,bank;
    static float previous_frame;
    static unsigned previous_motion;
    static bool valid,installed;
    if(!base)return;
    if(!sealed){
        if(!frame++){
            if(!registry[8]){
                unsigned result=rise_base_register_v1(sa_weapon(base));
                if(result)forge_log(3,"[rise-base] registration refused: %u",result);
            }
            return;
        }
        sealed=true;
        for(unsigned k=0;k<KINDS;k++)if(registry[k])installed=true;
        if(!installed){forge_log(2,"[rise-base] no adapter, no hooks installed");return;}
        install_axe_input();
        if(morph_weapon_entry(0x2e846c,0xe92d4df0,0xe28db018))
            forge_hook_create((void*)(base+0x2e846c),(void*)wire_floor,(void**)&native_floor);
        if(!native_floor){
            installed=false;
            forge_log(3,"[rise-base] incompatible floor query, GU retained");
            return;
        }
        if(FIELD(Word,base,0x2e8760)==0xebfe6a9e&&morph_weapon_entry(0x2831e0,0xe92d4800,0xe3a0cc25))
            forge_hook_create((void*)(base+0x2831e0),(void*)sa_step,(void**)&native_step);
        if(morph_weapon_entry(0x24e54,0xe92d4ff0,0xe24dd004))
            forge_hook_create((void*)(base+0x24e54),(void*)sa_camera,(void**)&sa_camera_next);
        install_quest_arts();
        if(!arts_ready)forge_log(2,"[rise-sa] incompatible hunter arts, GU retained");
        install_scroll_redirection();
        install_menu();
        install_silk();
        install_sa_meter();
        if(cb_renderer(0xa7b580,0xe5d03046,0xe3530018,0xca000004,0xe3530000))
            forge_hook_create((void*)(base+0xa7b580),(void*)sa_draw_glow,(void**)&sa_native_sprite);
    }
    if(!installed)return;
    Word stage=FIELD(Word,base,0x188ca48);
    Word a=stage&&call(0x3f8634,stage,0,0,0)==1?player(LOCAL_ACTOR):0;
    Word equip=a?FIELD(Word,a,EQUIP_RECORD):0;
    const RiseWeapon *w=registered(equip);
    sync_editor(w?w:registered(player(PLAYER_RECORD)));
    unsigned flags=w?settings(w->kind):0;
    bool enabled=w&&(flags&ENABLE)&&FIELD(Word,a,0)==base+w->vtable&&!FIELD(Word,a,0x13c8)&&
        !FIELD(uint8_t,equip,NATIVE_STYLE)&&FIELD(int16_t,a,0x13d6)>0;
    Word resource=enabled?FIELD(Word,a,0xf18):0;
    Word motion=resource?FIELD(Word,resource,0x64):0;
    if(owner!=a||bank!=motion){
        if(active)leave(a==ctx.actor?a:0);
        owner=a;
        bank=motion;
        valid=enabled&&bank_matches(w,bank);
        if(enabled&&bank&&!valid)forge_log(2,"[rise-base] incompatible w%02u motions, GU retained",w->kind);
    }
    if(!enabled||!valid){
        if(active)leave(a==ctx.actor?a:0);
        return;
    }
    unsigned zone=FIELD(uint8_t,a,ROLL_AREA);
    bool live_sample=sampled==a&&active&&ctx.area==zone;
    ctx.step=FIELD(float,a,0x1c);
    ctx.options=flags;
    if(!active){
        previous_frame=-1;
        ctx.actor=book_session.actor=a;
        ctx.page=0;
        ctx.area=zone;
        active=w;
        scroll_hud_age=11;
        book_session.wirefall_mask=0;
        for(unsigned i=0;i<3;i++)book_session.remaining[i]=0.f;
        event(RISE_ENTER);
        forge_log(1,"[rise-base] w%02u enabled character %u zone %u",w->kind,character(),zone);
    }else if(ctx.area!=zone){
        reset_short_state(a);
        ctx.area=zone;
        event(RISE_AREA);
        forge_log(1,"[rise-base] zone %u page=%u free=%u",zone,ctx.page,free_count());
    }
    sync_quest_arts(a);
    if(wiredash.actor&&!dash_bound(a))release_travel(a);
    if(scroll_actor&&!scroll_bound(a))scroll_actor=0;
    /* GU keeps a non-zero delta while tutorial text freezes the actor.
     * Do not dispatch buffered inputs or regenerate bugs during that pause. */
    float current=FIELD(float,a,MAIN_FRAME);
    unsigned clip=FIELD(uint16_t,a,MAIN_MOTION);
    /* The drawn walk blends at frame zero while still moving. Preserve the
     * ZL chord during that blend, but leave menus and tutorial pauses alone. */
    bool walking=FIELD(uint16_t,a,ACTION_GROUP)==2&&FIELD(uint16_t,a,ACTION_NO)<=3&&
                 FIELD(uint16_t,a,0x1410)>=50&&current==0.f;
    bool frozen=!walking&&clip==previous_motion&&current==previous_frame;
    previous_frame=current;
    previous_motion=clip;
    bool menu=scroll_menu_open()||forge_graphics_isMenuOpen();
    float hud_step=ctx.step>0.f&&ctx.step<=6.f?ctx.step:0.f;
    /* The local GU reader still runs during reactions with a static pose.
     * Never replay combat, and consume at most one delta per Forge sample. */
    bool sim=ctx.step>0.f&&ctx.step<30.f&&!menu;
    bool passive=sim&&live_sample&&(frozen||!hud_step);
#ifdef SA_PROBE
    if(book_session.remaining[0]>0||sa_hud.free_sword>0)
        forge_log(1,"[clock] group=%u action=%u step100=%u read=%u frozen=%u menu=%u bug100=%u free=%u",
            FIELD(uint16_t,a,ACTION_GROUP),FIELD(uint16_t,a,ACTION_NO),(unsigned)(ctx.step*100),
            live_sample,frozen,menu,(unsigned)(book_session.remaining[0]*100),(unsigned)sa_hud.free_sword);
#endif
    if(frozen||!hud_step||menu){
        Word pad=gameplay_pad();
        bool blocked=menu||!pad||(FIELD(Word,pad,PAD_HELD)&PAD_L);
        if(blocked){sa_cancel_blocked_orders();cancel_travel_orders();}
        if(menu)current_pose(a,true);
        if(passive){
            if(!(dash_bound(a)&&wiredash.phase==DASH_HANG))pool_with_recall(a,ctx.step);
            event(RISE_PASSIVE);
        }
        /* A stationary motion clock pauses combat, not the HUD. */
        update_hud(a,hud_step,flags,menu);
#ifdef SA_SCENE
        if(!menu)sax_frame(a,0.f);
#endif
        if(blocked||!hud_step||!pending.drawn||!pending.face||
           (pending.pause+=hud_step)>4.f)clear_keys();
        return;
    }
    if(!(dash_bound(a)&&wiredash.phase==DASH_HANG))pool_with_recall(a,ctx.step);
    update_wirefall_recovery_clock(a);
    update_keys(a);
    update_silk(a);
    Word pad=gameplay_pad();
    ctx.held=pad?combat_keys(a,pad,PAD_HELD):0;
    ctx.pressed=pad?combat_keys(a,pad,PAD_PRESSED):0;
    event(RISE_TICK);
    current_pose(a,false);
    update_hud(a,hud_step,flags,false);
#ifdef SA_SCENE
    sax_frame(a,hud_step);
#endif
}


