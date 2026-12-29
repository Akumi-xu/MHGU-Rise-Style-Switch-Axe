/* Data shared by the selector, travel adapter and live GU collision clock. */
struct SaTouch { uint16_t source,first; int16_t early; uint16_t land,start,blend,close; };
struct SaVector { unsigned source; float up,forward,gravity,drive; };
struct SaDraw { uint16_t source,cmd,pre,open,end; };
#include "sa_air.h"
static bool ledge_source(unsigned n){
    switch(n){
    case 528:case 529:case 553:case 555:case 4148:case 4149:case 4193:case 4194:return true;
    default:return false;
    }
}
static bool moving_landing(unsigned n){
    switch(n){
    case 537:case 542:case 559:case 564:case 4151:case 4156:case 4199:case 4203:return true;
    default:return false;
    }
}
static bool air_thrust(unsigned n){return n==4205||n==4206||n==4207||n==4208||n==4210;}
static bool air_loop(unsigned n){
    switch(n){
    case 528:case 555:case 4149:case 4194:case 4136:case 4138:
    case 4163:case 4175:case 4186:case 4208:case 4228:case 4233:case 4240:return true;
    default:return false;
    }
}
static bool flight_id(unsigned n){
    if(ledge_source(n)||air_thrust(n))return true;
    switch(n){
    case 4134:case 4135:case 4136:case 4138:
    case 4161:case 4162:case 4163:case 4166:case 4168:case 4169:case 4170:
    case 4173:case 4174:case 4175:case 4178:case 4179:case 4180:case 4181:
    case 4184:case 4185:case 4186:case 4228:case 4231:case 4232:case 4233:
    case 4235:case 4239:case 4240:return true;
    default:return false;
    }
}
static bool spans_motion(unsigned row){
    return row==23||row==25||row==31||row==39||row==40;
}
static bool carries_cut(unsigned n,unsigned row){
    if(n==4163||n==4164)return row==31||row==40;
    if(n==4175||n==4176)return row==23||row==39;
    return (n==4228||n==4229)&&row==25;
}
static const struct SaTouch *touch_gate(unsigned n,float f){
    for(unsigned j=0;j<sizeof air_touch/sizeof *air_touch;j++){
        const struct SaTouch *q=air_touch+j;
        if(q->source==n&&f>=q->first&&(q->early<0||f<=q->early))return q;
    }
    return 0;
}
static unsigned ledge_land(unsigned n,bool large,bool moving){
    if(n==529||n==528)return large?(moving?537:531):(moving?542:540);
    if(n==553||n==555)return large?(moving?564:566):(moving?559:561);
    if(n==4148||n==4149)return large?(moving?4156:4159):(moving?4151:4153);
    return large?(moving?4199:4196):(moving?4203:4201);
}
static unsigned draw_target(unsigned action,struct Gauge g){
    if(action==SA_DRAW_X||action==SA_HANG_X)return 4161;
    if(action==SA_WIRE_X)return 4168;
    if(action!=SA_DRAW_R&&action!=SA_WIRE_R&&action!=SA_HANG_R)return 0;
    if(!can_morph(g))return 4185;
    return action==SA_WIRE_R?4179:4178;
}
/* 0 closed, 1 reserve, 2 dispatch. Cmd 2 and 21 both draw with X. */
unsigned sa_draw_gate(unsigned source,unsigned weapon,float frame){
    for(unsigned j=0;j<sizeof air_draws/sizeof *air_draws;j++){
        const struct SaDraw *w=air_draws+j;
        if(w->source!=source||(w->cmd==22)!=weapon)continue;
        if(frame+w->pre<w->open||(w->end&&frame>w->end))return 0;
        return frame>=w->open?2:1;
    }
    return 0;
}
static const struct SaVector *source_vector(unsigned n){
    for(unsigned j=0;j<sizeof air_vectors/sizeof *air_vectors;j++)
        if(air_vectors[j].source==n)return air_vectors+j;
    return 0;
}

