#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "../rise_switch_axe/talents.h"
#define EXPORT __attribute__((visibility("default")))
#define OPTIONAL extern __attribute__((weak,visibility("default")))
#define RISE_ABI 0x52420100u
typedef uint32_t Word;
typedef struct { uint16_t major, minor, patch; char name[64]; } PluginInitParam;
typedef struct { uint16_t slot, frames; } RiseClip;
struct SaHud { Word live,sword,charge,limit; float high,assist,free_sword; };
extern struct SaHud sa_hud;
float sa_rail_fraction(Word actor);
enum { AV_BIND, AV_CLEAR, AV_BEGIN, AV_MOTION, AV_END, AV_FRAME, AV_SWING, AV_CAST, AV_HIGH, AV_BURST, AV_MARK, AV_SWAP, AV_AIKI, AV_THRUST_CONTACT, AV_PAD_NODE, AV_PAD_HIT, AV_PAD_SHELL };
void sa_signal(unsigned what,Word a,unsigned id,float frame,const float *pos);
enum { RISE_OK, RISE_BAD_ABI, RISE_BAD_WEAPON, RISE_DUPLICATE, RISE_UNSUPPORTED, RISE_LATE };
enum { RISE_ENTER, RISE_AREA, RISE_SWAP, RISE_LAND, RISE_EXIT, RISE_TICK, RISE_PASSIVE };
typedef struct {
    Word actor, page, area, available;
    float step;
    /* Available to RiseSwitchWeapon only. Original context prefix is unchanged. */
    Word options, held, pressed;
} RiseContext;
typedef struct {
    const char *zh, *en;
    unsigned cost, cooldown;
    /* Commit cost only on success. The weapon must confirm the action here. */
    unsigned (*start)(const RiseContext *);
} RiseArt;
/* Keep v0.5 and the existing two pages unchanged. Reserved zero bits give
 * red Gambit/Charger and blue Wire Step/Counter. */
static inline unsigned sa_art_id(unsigned flags,unsigned page,unsigned key){
    unsigned bits=flags>>(10+3*page);
    if(key)return 3+(((bits>>2)&1u)^page);
    unsigned value=(bits&3u)+2*page;
    return value>=3?value-3:value;
}
const RiseArt *sa_art(unsigned flags,unsigned page,unsigned key);
struct SaSilk { unsigned wrist,kind; float age,move,x,y,z; };
bool sa_latch_light(Word a,float *at);
bool sa_wire_visual(Word a,struct SaSilk *out);
bool sa_airborne(Word a);
bool sa_keep_terrain(Word a);
void sa_book_request(Word a);
struct SaAirGuide { const char *keys[3],*names[3]; bool ready[3]; };
enum {SA_GUIDE_BASE,SA_GUIDE_COMMANDS,SA_GUIDE_WIRE};
unsigned sa_air_guide(Word a,bool zl,bool en,unsigned bugs,struct SaAirGuide *out);
void sa_book_commit(Word a);
bool sa_book_active(Word a);
bool sa_swap_evading(Word a);
bool sa_back_motion(Word a);
enum {SA_DRAW_X=1,SA_DRAW_R,SA_WIRE_X,SA_WIRE_R,SA_HANG_X,SA_HANG_R};
unsigned sa_draw_gate(unsigned source,unsigned weapon,float frame);
Word sa_walk_update(Word a,Word b,Word c,Word d,Word held,Word pressed);
Word sa_evade_update(Word a,Word b,Word c,Word d,Word held,Word pressed);
bool sa_ledge(const RiseContext *ctx,unsigned held,unsigned pressed);
unsigned sa_ground_draw_action(Word actor);
bool sa_draw_owned(Word a);
struct SaWirePress { uint16_t source,yaw; uint8_t direction; bool moving,reserved; float frame; };
void sa_capture_wire(Word a,unsigned key,unsigned bugs,struct SaWirePress *press);
bool sa_chord_waiting(unsigned source);
void sa_cancel_orders(void);
void sa_cancel_blocked_orders(void);
bool sa_can_pay(Word a,unsigned cost);
bool sa_promote_wire(const RiseContext *ctx,unsigned key,unsigned before);
bool sa_request(const RiseContext *ctx,unsigned key,float elapsed,const struct SaWirePress *press);
float sa_wind_speed(Word a);
bool sa_pay(Word a,unsigned id,unsigned cost,unsigned cooldown);

typedef struct {
    Word abi, size, kind, vtable, carrier;
    const char *zh, *en;
    const RiseClip *clips;
    unsigned count;
    const RiseArt *art[2][2]; /* [red/blue][X/A], NULL leaves the binding unassigned */
    unsigned (*air_draw)(const RiseContext *,unsigned weapon_key);
    void (*event)(unsigned,const RiseContext *);
} RiseWeapon;
/* Optional suffix. Existing v1 descriptors retain the exact prefix size. */
typedef struct {
    RiseWeapon weapon;
    bool (*owns)(Word actor);
    unsigned (*ground)(Word actor,Word held,Word pressed);
} RiseGroundWeapon;
/* Bit pairs 4/5 and 6/7 keep the original opener and swing choices. */
typedef struct {
    const char *label[2], *choice[2][2], *help[2][2];
} RiseSkillPair;
typedef struct {
    RiseGroundWeapon combat;
    RiseSkillPair pair[2];
} RiseSwitchWeapon;
static inline unsigned rise_choice(unsigned flags,unsigned page,unsigned row){
    return page ^ ((flags>>(4+page*2+row))&1u);
}
static inline const RiseGroundWeapon *rise_ground(const RiseWeapon *w){
    if(!w||(w->size!=sizeof(RiseGroundWeapon)&&w->size!=sizeof(RiseSwitchWeapon)))return 0;
    return (const RiseGroundWeapon*)w;
}
extern void forge_log(int,const char *,...);
static inline void rise_name(PluginInitParam *p,const char *name) {
    p->major=2;p->minor=0;p->patch=0;
    for(unsigned i=0;i<sizeof p->name;++i)if(!(p->name[i]=name[i]))break;
}
