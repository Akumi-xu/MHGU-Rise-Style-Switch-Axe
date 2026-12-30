/* Commands 37/38 are selected independently on each scroll. The air
 * version of Wyvern Blade is a distinct single-action dispatch. */
struct SaArtEdge {uint16_t source,pre,open,end;uint8_t mask,blend;};
#include "sa_wire.h"
enum {GAMBIT,WYVERN,WIRE_STEP,CHARGER,COUNTER,WYVERN_AIR};
static const RiseArt arts[]={
    {"金刚连斧","Invincible Gambit",SA_COST_0,SA_CD_0,0},
    {"飞翔龙剑","Soaring Wyvern Blade",SA_COST_1,SA_CD_1,0},
    {"铁虫丝步伐","Wire Step",SA_COST_2,SA_CD_2,0},
    {"斩击充能","Switch Charger",SA_COST_3,SA_CD_3,0},
    {"属性充填反击","Elemental Burst Counter",SA_COST_4,SA_CD_4,0},
    {"飞翔龙剑","Soaring Wyvern Blade",SA_COST_5,SA_CD_5,0}
};
const RiseArt *sa_art(unsigned flags,unsigned page,unsigned key){
    return page<2&&key<2?arts+sa_art_id(flags,page,key):0;
}
static struct {
    const struct SaArtEdge *pending;
    unsigned id,page;
    struct Intent input;
    float drain,air_age,drive,velocity[3],gravity,last_y,counter_armor_end,step_inv;
    float sweep_armor_end;
    unsigned close;
    bool counter_in,created,diving,charged;
} wire;
#include "air_rules.inc"
static bool attached_node(unsigned n){return n==4132||n==4133||n==4141;}
bool sa_airborne(Word a){
    return owns_ground(a)&&(flight_id(combat.node->id)||attached_node(combat.node->id));
}
static void reset_wire(void){
    wire.pending=0;
    wire.counter_in=wire.created=wire.diving=wire.charged=false;
    wire.counter_armor_end=0;
    wire.sweep_armor_end=0;
    wire.step_inv=SA_INV_2;
    wire.air_age=wire.drain=wire.drive=wire.gravity=0;
    wire.close=0;
}
static Call damage_orig,hp_orig,flinch_orig,armor_orig;
static Word armor_actor,light_actor,debit_actor;
static unsigned reduction;
static Word sa_guard_hp(Word a,Word value,Word c,Word d){
    int change=(int)value;
    if(a&&a==debit_actor&&change<0&&(d==1||d==2)){
        debit_actor=0;
        change=(int)((float)change*(100u-reduction)*.01f);
        value=change?(Word)change:(Word)-1;
    }
    return hp_orig(a,value,c,d);
}
/* GU tests the KO meter again at 4ef294 even after accepting armor.
 * Preserve buildup from earlier hits, only discard the countered hit's gain. */
static Word reflex_actor,reflex_ko;
static void protect_reflex(Word a){
    if(a&&a==reflex_actor&&U(a,0x2898)>reflex_ko)U(a,0x2898)=reflex_ko;
}
static Word sa_guard_flinch(Word a,Word b,Word c,Word d){
    protect_reflex(a);
    Word native=flinch_orig(a,b,c,d);
    return a&&(a==armor_actor||a==light_actor)?1:native;
}
static Word sa_guard_armor(Word a,Word type,Word c,Word d){
    protect_reflex(a);
    Word native=armor_orig(a,type,c,d);
    if(a&&a==armor_actor)switch(type){
        /* GU 4f170c uses the same armor gate for types 2 through 6. */
        case 2:case 3:case 4:case 5:case 6:case 7:case 10:case 13:case 18:case 19:case 30:case 31:case 49:return 1;
    }
    return native;
}
/* The original FSM checks the active child on the MOT clock, not time
 * since GU entered a clip. A nonzero entry frame must never extend a tag. */
static bool sa_armor_active(unsigned end,float f){
    return f>=0.f&&(end==255||f<end);
}
/* Only the automatic MOT122 -> MOT338 handoff resets the sweep clock.
 * At F98 there are two ticks left, but a late update may leave less. */
static float sweep_remainder(unsigned from,unsigned to,float f,float start){
    return from==4128&&to==4129&&f>=state_by_id(4128)->cut&&f<SA_SWEEP_END?
           start+SA_SWEEP_END-f:0.f;
}
static Word sa_damage(Word a,Word b,Word c,Word d){
    if(!a||!owns_ground(a)||!BYTE(a,0x31e0)||(int16_t)H(a,0x321c)<0)return damage_orig(a,b,c,d);
    unsigned type=BYTE(a,0x3216);
    if((type>=25&&type<=29)||type==58||type==67||type==68||type==70)return damage_orig(a,b,c,d);
    float f=F(a,0x500);
    unsigned id=combat.node->id;
    bool counter=id==4464&&f>=SA_REFLEX_START&&f<=SA_REFLEX_END;
    bool release=id==4464&&f>=SA_RELEASE_ARMOR_START&&f<SA_RELEASE_ARMOR_END;
    bool carry=id==4465&&f<wire.counter_armor_end;
    /* Reflex is an incoming event. A distant projectile may never overlap
     * the axe. Stop zero-damage reactions before GU queues their stagger;
     * damaging hits still use the native HP path with the FSM reduction. */
    if(counter){
        /* A rock and the foreleg can arrive separately before the F24
         * handoff. Commit the first hit once, like the success i-frames. */
        if(wire.counter_in){
            BYTE(a,0x31e0)=0;
            forge_log(1,"[rise-sa] reflex follow f=%u type=%u",(unsigned)f,type);
            return damage_orig(a,b,c,d);
        }
        wire.counter_in=true;
        if(!H(a,0x321c)){
            BYTE(a,0x31e0)=0;
            forge_log(1,"[rise-sa] reflex zero f=%u type=%u",(unsigned)f,type);
            return damage_orig(a,b,c,d);
        }
    }
    bool step=id==4450||id==4451||id==4453||id==4454;
    bool ignore=(step&&f<wire.step_inv)||((id==4218||id==4219)&&f<SA_INV_3)||
                (id==4465&&f>=SA_SUCCESS_INV_START&&f<SA_SUCCESS_INV_END);
    if(ignore){
        if(step)hone(a);
        BYTE(a,0x31e0)=0;
        forge_log(1,"[rise-sa] evade node=%u f=%u type=%u",id,(unsigned)f,type);
        return damage_orig(a,b,c,d);
    }
    bool gambit=(id==4221||id==4222)&&f<SA_ARMOR_0;
    bool armed=id==4464&&f<SA_RELEASE_END;
    bool success=id==4465&&f<SA_SUCCESS_END;
    const struct SaArmorWindow tag=sa_armor[id<sizeof node_index?node_index[id]:0];
    /* MOT151 switches from the heavy 4073 to the light 4074 at F70.
     * The separate damage reduction continues until F72. */
    bool compress=(id==4073||id==4074)&&f<SA_COMP_END;
    bool light=sa_armor_active(tag.light,f)||
               (id==4074&&f>=SA_COMP_LIGHT_START&&f<SA_COMP_LIGHT_END);
    bool sweep=((id==4128||id==4130)&&f>=SA_SWEEP_START&&f<SA_SWEEP_END)||
               (id==4129&&f<wire.sweep_armor_end);
    bool recoil=id==4134&&f<SA_RECOIL_TIME;
    /* Stick protection belongs to the attached state. The independent
     * DamageReduce timers do not grant or delimit hit resistance. */
    bool bound=attached_node(id);
    bool heavy=sa_armor_active(tag.heavy,f)||bound||gambit||recoil||counter||release||carry||sweep;
    /* GU queues the non-damaging roar reaction independently of the
     * knockback gate. Do not suppress damaging hitboxes or status packets. */
    if((bound||recoil||release||(id==4465&&heavy))&&type==43&&!H(a,0x321c)){
        BYTE(a,0x31e0)=0;
        forge_log(1,"[rise-sa] discharge roar node=%u f=%u type=%u",id,(unsigned)f,type);
        return damage_orig(a,b,c,d);
    }
    bool stick=(id==4132&&f<SA_STICK_START_GUARD)||(id==4133&&f<SA_STICK_LOOP_GUARD);
    if(!heavy&&!light&&!armed&&!success&&!compress)return damage_orig(a,b,c,d);
    Word old=armor_actor,prev=debit_actor,old_light=light_actor;
    unsigned before=H(a,0x13d6),last=reduction;
    armor_actor=heavy?a:0;
    light_actor=light?a:0;
    reduction=stick?SA_STICK_RATE:recoil?SA_RECOIL_RATE:gambit?SA_RATE_0:
              compress?SA_COMP_RATE:success?SA_SUCCESS_RATE:
              armed?(f<SA_WAIT_END?SA_WAIT_RATE:SA_RELEASE_RATE):0;
    debit_actor=reduction?a:0;
    Word old_reflex=reflex_actor,old_ko=reflex_ko;
    reflex_actor=counter?a:0;
    reflex_ko=counter?U(a,0x2898):0;
    Word ret=damage_orig(a,b,c,d);
    protect_reflex(a);
    if(counter)forge_log(1,"[rise-sa] reflex ko=%u->%u",reflex_ko,U(a,0x2898));
    reflex_actor=old_reflex;reflex_ko=old_ko;
    light_actor=old_light;armor_actor=old;debit_actor=prev;reduction=last;
    forge_log(1,"[rise-sa] defend node=%u f=%u reflex=%u type=%u hp=%u->%u",id,(unsigned)f,counter,type,before,H(a,0x13d6));
    return ret;
}
static bool install_defence(void){
    static const struct Hook {Word address,first,second;Call hook;Call *next;} hooks[]={
        {0x2f0c9c,0xe92d47f0,0xe1a07002,sa_guard_hp,&hp_orig},
        {0x2f4ee0,0xe92d4070,0xe1a04000,sa_guard_flinch,&flinch_orig},
        {0x2f147c,0xe92d4070,0xe1a06001,sa_guard_armor,&armor_orig},
        {0x2ee508,0xe92d4ff0,0xe28db01c,sa_damage,&damage_orig}
    };
    for(unsigned j=0;j<4;j++){
        const struct Hook *h=hooks+j;
        if(*h->next)continue;
        Word site=base+h->address;
        if((U(site,0)==h->first&&U(site,4)==h->second)||
             (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3)))
            forge_hook_create((void*)site,(void*)h->hook,(void**)h->next);
        if(!*h->next)return false;
    }
    return true;
}
/* The effect uses the same guard interval as the local reaction owner.
 * Inherit its age through the successful counter's animation reset. */
float sa_guard_age(Word a){
    if(!owns_ground(a))return -1.f;
    unsigned id=combat.node->id;
    float f=F(a,0x500);
    if(id==4464&&f>=SA_RELEASE_ARMOR_START&&f<SA_RELEASE_ARMOR_END)
        return f-SA_RELEASE_ARMOR_START;
    if(id==4465&&f<wire.counter_armor_end)
        return SA_RELEASE_ARMOR_END-SA_RELEASE_ARMOR_START-wire.counter_armor_end+f;
    return -1.f;
}
/* Values in cm, lifted from the FSM HunterWireCreate tracks. */
bool sa_wire_visual(Word a,struct SaSilk *out){
    if(!owns_ground(a))return false;
    float f=F(a,0x500);
    unsigned node=combat.node->id;
    switch(node){
        case 4221:case 4222:*out=(struct SaSilk){8,1,f-14,12,-80,80,600};return f>=14&&f<70;
        case 4218:case 4219:*out=(struct SaSilk){12,2,f-36,10,0,30,600};return f>=36&&f<52;
        case 4450:case 4451:case 4453:case 4454:
            /* HunterWireCreate uses the opposite hand on each sidestep. */
            *out=(struct SaSilk){(node==4451||node==4453)?12:8,3,f-6,10,0,100,400};
            return f>=6&&f<52;
        case 4227:case 4230:case 4238:*out=(struct SaSilk){8,4,f-20,4,0,480,100};return f>=20;
        case 4232:case 4239:*out=(struct SaSilk){8,4,f+55,4,0,480,100};return f<10;
        /* Start child 4305/4371 creates the line. The imported fall
         * child starts at F43 and winds it back over the next 15 ticks. */
        case 4231:case 4235:*out=(struct SaSilk){8,5,f-23,10,0,-460,530};return f>=23&&f<58;
        default:return false;
    }
}


