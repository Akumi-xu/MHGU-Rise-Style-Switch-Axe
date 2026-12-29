/* Pure ground state selection, shared by the live adapter and the window test.
 * Keep game addresses, hardware keys and hit resolution out of this file. */
struct Motion { uint16_t slot,length; };
struct Impact { uint16_t start,length,power,stop,special,element,status,stagger,part; uint8_t interval[10]; };
struct SwingPhase { uint16_t spend,cost,check,stop,exit; };
struct Node {
    uint16_t id,mid,next,assist;
    uint8_t cut,start,blend,form;
    int8_t delta;
    uint8_t repeat; uint16_t first; uint8_t count,hits[3],reserve;
    int8_t until;
    uint8_t idle_exit;
};
struct Gate {
    uint16_t target,alternate,end,turn;
    uint8_t cmd,condition;
    int8_t variant;
    uint8_t pre,open;
    int8_t start;
    uint8_t blend,lane,alternate_blend;
    int8_t alternate_start;
    uint16_t neutral;
};
struct EscapeRoute {uint16_t selector,front,left,right,back;};
struct Escape {uint16_t id;uint8_t gu_kind,reduce_frame;float inv;};
struct WalkExit {uint16_t source,front,back,end;uint8_t stick,open,blend,start;};
#include "sa_ground.h"
struct EscapeTurn {uint16_t mid,offset,last;};
#include "sa_turn.h"
static const struct EscapeTurn *turn_for(unsigned mid){
    for(unsigned i=0;i<sizeof escape_turns/sizeof *escape_turns;i++)
        if(escape_turns[i].mid==mid)return escape_turns+i;
    return 0;
}
static uint16_t turned_heading(const struct EscapeTurn *t,uint16_t origin,float frame){
    if(!t||!(frame>=0.f))return origin;
    float at=frame<t->last?frame:(float)t->last;
    unsigned i=(unsigned)at;
    const float *p=escape_angles+t->offset+i;
    float v=*p;
    if(i<t->last)v+=(p[1]-v)*(at-i);
    return origin+(int)(v<0.f?v-.5f:v+.5f);
}
enum { SA_A=1, SA_X=2, SA_BOTH=4, SA_R=8, SA_DODGE=24, SA_SHEATHE=23,
       SA_SILK_X=37, SA_SILK_A=38, SA_BOOK=196 };
enum { NEUTRAL, FORWARD, BACK, SIDE };
enum { SWING_FIRST_LEFT=4089, SWING_LOOP=4090, SWING_SECOND=4097, SWING_FIRST_RIGHT=4099 };
struct Intent {
    uint16_t yaw;
    uint8_t key,direction;
};
struct Gauge { unsigned value,unlimited; };
static const struct Node *state_by_id(unsigned id){
    return nodes+(id<sizeof node_index ? node_index[id] : 0);
}
static bool can_morph(struct Gauge g){
    return g.unlimited||g.value>35;
}
static bool permitted(unsigned cond,struct Gauge g){
    switch(cond){
        case 0:case 6:case 9:return true; /* 6 and 9 also require matching finisher below. */
        case 2:return g.value||g.unlimited;
        case 3:return can_morph(g);
        case 4:return !can_morph(g);
        default:return false;
    }
}
static unsigned direction_of(int16_t diff){
    if(diff>=-8192&&diff<=8192)return FORWARD;
    if(diff>=24576||diff<=-24576)return BACK;
    return SIDE;
}
static bool matches(unsigned cmd,struct Intent in){
    switch(cmd){
        case 61:case 139:return in.key==SA_X&&in.direction!=NEUTRAL;
        case 143:return in.key==SA_X&&in.direction==NEUTRAL;
        case 71:return in.key==SA_A&&in.direction==BACK;
        case 62:return in.key==SA_X&&in.direction==BACK;
        case 81:return in.key==SA_A&&in.direction==BACK;
        case 117:return in.key==SA_R&&in.direction==FORWARD;
        case 118:return in.key==SA_R&&in.direction==BACK;
        case 24:return in.key==SA_DODGE||in.key==SA_SHEATHE;
        default:return cmd==in.key;
    }
}
static const struct Escape *escape_by_id(unsigned id){
    for(unsigned i=0;i<sizeof escape_nodes/sizeof *escape_nodes;i++)
        if(escape_nodes[i].id==id)return escape_nodes+i;
    return 0;
}
static const struct Escape *escape_target(unsigned target,int16_t delta){
    for(unsigned i=0;i<sizeof escape_routes/sizeof *escape_routes;i++){
        const struct EscapeRoute *r=escape_routes+i;
        if(r->selector!=target)continue;
        if(delta>=24576||delta<=-24576)return escape_by_id(r->back);
        if(delta>=8192)return escape_by_id(r->left);
        if(delta<=-8192)return escape_by_id(r->right);
        return escape_by_id(r->front);
    }
    return escape_by_id(target);
}
static bool gait_stop(unsigned id){return id==1884||id==4315;}
static const struct WalkExit *walk_gate(unsigned source,float f,bool moving){
    for(unsigned i=0;i<sizeof escape_moves/sizeof *escape_moves;i++){
        const struct WalkExit *w=escape_moves+i;
        if(w->source==source&&(f>=w->open||(moving&&gait_stop(source)))&&
           f<=w->end&&moving==(w->stick!=4))return w;
    }
    return 0;
}
static bool gait_loop(unsigned id){return id==797||id==4249;}
static bool evade_walk(unsigned id){
    return id==291||id==293||gait_loop(id)||gait_stop(id)||id==1887||
           id==1890||id==1891||id==4318||(id>=4320&&id<=4323);
}
static unsigned step_start(bool sword,int16_t delta,bool ended){
    unsigned angle=(uint16_t)delta;
    if(!sword){
        unsigned front=65536u*40u/360u;
        if(angle<=front||angle>=65536u-front)return 1887;
        return angle<=32768u?1891:1890;
    }
    if(angle<=8192u||angle>=57344u)return 4318;
    if(angle<=24576u)return 4320;
    if(angle>=40960u)return 4321;
    return ended?4322:4323;
}
/* The same native 150-unit readiness check gates a normal field roll.
 * GU alone applies equipment, food and stamina-drink effects to the debit. */
static bool can_evade(float stamina){return stamina>=150.f;}
static float evade_invulnerability(const struct Escape *e,float native){
    /* Preserve GU's negative skill as well as the +1/+2 extension. */
    if(native>=12.f)return e->inv+(native-12.f);
    return native;
}
static bool can_reserve(const struct Node *s,unsigned key,float frame){
    unsigned bit=(key==SA_X||key==SA_R)?key:key==SA_SILK_X?16u:
                 key==SA_SILK_A?32u:key==SA_BOOK?64u:0u;
    return (s->reserve&bit)&&(s->until<0||frame<=s->until);
}
/* A short end buffer is a GU adaptation. It never changes any attack's
 * authored window, cost, exit frame or automatic successor. */
static bool tail_window(const struct Node *s,unsigned group,unsigned key,float frame){
    return group==16&&s->idle_exit&&frame>=motions[s->mid].length-1.f-6.f&&
           (key==SA_X||key==SA_A||key==SA_BOTH||key==SA_R||key==SA_DODGE||key==SA_SHEATHE);
}
/* Free leaves of 236 / 3987, refs 484-489, 6453-6456. Do not continue
 * a combo after its last command has closed. Recheck the live bottle. */
static unsigned idle_attack(bool sword,struct Intent in,struct Gauge g,bool overhead){
    if(sword){
        if(!permitted(2,g))return 0;
        switch(in.key){
        case SA_R:return 4080;
        case SA_X:return 4042;
        case SA_A:return 4057;
        case SA_BOTH:return 4065;
        }
    }else switch(in.key){
        case SA_R:return can_morph(g)?4041:3985;
        case SA_X:return in.direction?(overhead?4211:4085):4081;
        case SA_A:return 4098;
        case SA_BOTH:return 4103;
    }
    return 0;
}
static bool in_window(const struct Gate *w,float frame){
    return frame+w->pre>=w->open&&(!w->end||frame<=w->end);
}
/* Preserve file order on tied gates. Wild Swing can have two future edges
 * with the same input on one motion. Take the first reachable half-cycle. */
static const struct Gate *choose_gate(const struct Node *s,struct Intent in,
                                      struct Gauge gauge,unsigned variant,float frame){
    const struct Gate *best=0;
    for(unsigned j=0;j<s->count;j++){
        const struct Gate *w=gates+s->first+j;
        if(w->cmd==24&&in.key==SA_SHEATHE&&
           (s->mid==619||s->mid==629||evade_walk(s->id)||escape_by_id(s->id)))continue;
        if(!matches(w->cmd,in)||!permitted(w->condition,gauge))continue;
        if(w->variant>=0){
            unsigned selected=w->variant>=2?2+((variant>>1)&1):variant&1;
            if((unsigned)w->variant!=selected)continue;
        }
        if(!in_window(w,frame))continue;
        if(frame>=w->open)return w; /* already open: original file priority, including 2939/F90 */
        if(!best||w->open<best->open)best=w;
    }
    return best;
}
static uint16_t steer(uint16_t yaw,uint16_t target,unsigned limit){
    int diff=(int16_t)(target-yaw);
    if(diff>(int)limit)diff=limit;
    if(diff<-(int)limit)diff=-(int)limit;
    return yaw+diff;
}

