#include "rise.h"
#include "forge.h"
#include "wire_rules.h"
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
enum {
    PLAYER_MANAGER=0x1885b58,LOCAL_ACTOR=0x2772c4,PLAYER_RECORD=0x275a30,
    EQUIP_RECORD=0x13c4,WEAPON_KIND=1236,NATIVE_STYLE=1241,
    ACTION_GROUP=0x2506,ACTION_NO=0x250a,PREVIOUS_ACTION_GROUP=0x2508,PREVIOUS_ACTION_NO=0x250c,
    DRAWN=0x2749,MAIN_FRAME=0x500,MAIN_MOTION=0x4b4,MAIN_MOTION_RATE=0x50c,PLAYER_MOTION_RATE=0x14b0,
    PAD_SINGLETON=0x2126888,PAD_HELD=0x1d0,PAD_PRESSED=0x1e0,PAD_L=0x100,PAD_R=0x200,
    PAD_ZL=0x400,PAD_ZR=0x800,PAD_X=0x1000,PAD_A=0x2000,PAD_B=0x4000,PAD_Y=0x8000,
    PHYSICS_MODE=0x2505,JUMP_FLAG=0x2ed3,HEADING=0xfec,ADVANCE_TARGET_HEADING=0x14a0,
    POSITION_Y=0x44,FLOOR_Y=0x10f0,VELOCITY=0x1010,GRAVITY=0x1024,STICK_MAGNITUDE=0x1410,
    ROLL_STAMINA=0x13e0,ROLL_AREA=0x1054,FIELD_STOP_ACTION=3,WIREBUG_COUNT=3,
    AIR_SWORD_SLASH=SA_DRAW_X,AIR_SHEATHED_AXE_ACTION=SA_DRAW_R,SCROLL_SHEATHED=0,SCROLL_DASH=1,SCROLL_EVADE_SWORD=2
};
static Word base;
static Word call(Word offset,Word a,Word b,Word c,Word d){
    return ((Call)(uintptr_t)(base+offset))(a,b,c,d);
}
static Word player(Word offset){
    Word m=FIELD(Word,base,PLAYER_MANAGER);
    return m?call(offset,m,0,0,0):0;
}
static bool english(void){
    Word p=FIELD(Word,base,0x1838eb8);
    Word ui=p?FIELD(Word,p,0):0;
    Word lang=ui?FIELD(Word,ui,0x24):7;
    return lang!=7 && lang!=8;
}
#define RISE_TEXT(zh,en) (english()?(en):(zh))
#include "physics.inc"
#include "profile.inc"
#include "registry.inc"
static const RiseWeapon *active;
static RiseContext ctx;
static struct {
    Word actor,wirefall_mask;
    float remaining[3],duration[3];
} book_session;
static unsigned available_bug(void){
    for(unsigned i=0;i<3;i++)if(book_session.remaining[i]<=0)return i;
    return 3;
}
static unsigned free_count(void){
    unsigned n=0;
    for(unsigned i=0;i<3;i++)n+=book_session.remaining[i]<=0;
    return n;
}
static void event(unsigned id){
    ctx.available=free_count();
    if(active->event)active->event(id,&ctx);
}
static void tick_pool(Word actor,float step){
    step*=sa_wind_speed(actor);
    bool ground=!sa_airborne(actor)&&!FIELD(uint8_t,actor,PHYSICS_MODE)&&!(FIELD(Word,actor,0x2514)&0x400);
    for(unsigned i=0;i<3;i++){
        float t=book_session.remaining[i]-step*rise_wire_speed(ground,book_session.wirefall_mask&(1u<<i));
        if(book_session.remaining[i]>0.f&&t<=0.f)
            forge_log(1,"[rise-sa] wire ready slot=%u total=%u",i,(unsigned)book_session.duration[i]);
        book_session.remaining[i]=t>0?t:0;
    }
}
bool sa_can_pay(Word a,unsigned cost){
    return a==ctx.actor&&active&&cost&&free_count()>=cost;
}
bool sa_pay(Word a,unsigned id,unsigned cost,unsigned cooldown){
    if(!sa_can_pay(a,cost))return false;
    for(unsigned n=1;n<=cost;n++){
        unsigned i=available_bug();
        book_session.wirefall_mask&=~(1u<<i);
        /* Only the wait is queued. HUD and Redirection use one bug's cost. */
        book_session.duration[i]=cooldown;
        book_session.remaining[i]=cooldown*n;
    }
    ctx.available=free_count();
    forge_log(1,"[rise-sa] skill=%u page=%u cost=%u cooldown=%u free=%u",id,ctx.page,cost,cooldown,ctx.available);
    return true;
}
static bool weapon_commands_suppressed(Word actor){
    (void)actor;
    Word pad=gameplay_pad();
    return !pad||(FIELD(Word,pad,PAD_HELD)&PAD_L)||art_modifier_held()||forge_graphics_isMenuOpen();
}
/* The native shoulder swap changes which physical button is shared.
 * Split always binds the weapon to physical ZR. */
static bool native_swapped(void){
    Word options=FIELD(Word,base,0x1897f78);
    return options&&FIELD(uint8_t,options,0x446e);
}
static Word weapon_pad(unsigned flags){
    return (flags&SPLIT)||native_swapped()?PAD_ZR:PAD_R;
}
static bool sheathed_axe_pressed(unsigned pressed){return (pressed&weapon_pad(ctx.options))!=0;}
static bool start_air_follow(Word actor,unsigned action,bool unused){
    (void)unused;
    ctx.available=free_count();
    return actor==ctx.actor && active->air_draw && active->air_draw(&ctx,action);
}
static bool start_air_follow_from(Word a,unsigned action,bool axe,bool back){
    (void)back;
    return start_air_follow(a,action,axe);
}
static bool scroll_idle(Word a){
    unsigned g=FIELD(uint16_t,a,ACTION_GROUP),n=FIELD(uint16_t,a,ACTION_NO);
    if(g==1)return n==0;
    if(g!=2)return false;
    if(n<=FIELD_STOP_ACTION)return true;
    /* LS normalizes escape sprint to dash. Keep GU's actual gait here,
     * but give the wire chord priority across its sheathed handoffs. */
    if((FIELD(uint8_t,a,DRAWN)&1)||FIELD(uint8_t,a,PHYSICS_MODE))return false;
    switch(n){
    case 4:case 5:             /* pivot and return to run */
    case 9:case 11:            /* light walk and tired run */
    case 12:case 13:case 15:   /* escape sprint and its transitions */
        return true;
    default:return false;
    }
}
static Word scroll_actor;
static unsigned scroll_pose,scroll_slot;
static float scroll_hud_age;
static bool scroll_hud_first_frame;
static const float rise_roll_invulnerability=7.9f;
#define SCROLL_ACTION (active->carrier)
#define scroll_blue (ctx.page)
static bool scroll_bound(Word a){
    return a && a==scroll_actor && is_action(a,16,SCROLL_ACTION) && FIELD(uint16_t,a,MAIN_MOTION)==0x500+scroll_slot;
}
static bool scroll_sheathed(Word a){return scroll_bound(a)&&!(FIELD(uint8_t,a,DRAWN)&1);}
static void request_action(Word actor,unsigned group,unsigned action){
    call(0x2ab670,actor,group,action,0);
}
static unsigned extended_source[11];
static unsigned private_motion_slot(Word actor,unsigned slot){
    if(slot<256)return slot;
    static const unsigned aliases[]={8,10,0};
    static unsigned index;
    Word bank=FIELD(Word,FIELD(Word,actor,0xf18),0x64);
    unsigned alias=aliases[index++%3];
    FIELD(Word,bank,8+alias*4)=FIELD(Word,bank,8+slot*4);
    extended_source[alias]=slot;
    return alias;
}
static bool play_blade_motion_blended(Word actor,unsigned slot,float start,float speed,unsigned blend){
    PlayMotion play=(PlayMotion)(uintptr_t)FIELD(Word,FIELD(Word,actor,0),0xc4);
    float fade=blend>2?blend-2.f:blend==2?0x1p-24f:0.f;
    play(actor,0,5000+slot,blend?0x81:0,fade,start,speed);
    return FIELD(uint16_t,actor,MAIN_MOTION)==0x500+slot;
}
static bool play_private_motion(Word actor,unsigned slot,unsigned *bound){
    if(!contains_motion_set(actor,&slot,1))return false;
    slot=private_motion_slot(actor,slot);
    if(!play_blade_motion_blended(actor,slot,0,1,0))return false;
    *bound=slot;
    return true;
}
static void swap_scroll(Word actor);
#include "travel.inc"
/* Like LS rise_carry_closed, use the displayed clip even during the
 * handoff to a GU action. Combat aliases (5..7) never belong to travel. */
bool sa_back_motion(Word a){
    if(!a||a!=ctx.actor||(FIELD(uint8_t,a,DRAWN)&1))return false;
    unsigned slot=FIELD(uint16_t,a,MAIN_MOTION)-0x500u;
    if(slot==27+SCROLL_SHEATHED||slot==27+SCROLL_DASH)return true;
    if(slot!=0&&slot!=8&&slot!=10)return false;
    unsigned src=extended_source[slot];
    if(!(src==WIRE_WAIT_HIGH||src==WIRE_WAIT_LOW||(src>=295&&src<=342))||
       !contains_motion_set(a,&src,1))return false;
    Word bank=FIELD(Word,FIELD(Word,a,0xf18),0x64);
    return FIELD(Word,bank,8+4*slot)==FIELD(Word,bank,8+4*src);
}
#include "scroll.inc"
#include "display.inc"
#include "menu.inc"
#include "controls.inc"
#include "dispatch.inc"

