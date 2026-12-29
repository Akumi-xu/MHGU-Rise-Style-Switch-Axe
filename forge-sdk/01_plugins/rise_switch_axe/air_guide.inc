/* Derive the hints from the live command tables. Shaded names on an
 * airborne strike preview its landing. White includes the reserve window. */
#define AIR_TEXT(z,e) (en?(e):(z))
static const char *air_label(unsigned target,bool en){
    switch(target){
        case 4161:return AIR_TEXT("斧跳跃斩","Jumping Axe Slash");
        case 4173:return AIR_TEXT("剑跳跃斩","Jumping Sword Slash");
        case 4166:return AIR_TEXT("空中变斧斩","Morph to Axe");
        case 4184:return AIR_TEXT("空中变剑斩","Morph to Sword");
        case 4205:case 4206:return AIR_TEXT("空中属性解放","Aerial Discharge");
        case 4185:case 3985:return AIR_TEXT("装填","Reload");
        case 4231:return AIR_TEXT("突进斩","Diving Slash");
        case 4167:return AIR_TEXT("横斩","Side Slash");
        case 4098:return AIR_TEXT("挥舞","Wild Swing");
        case 4122:return AIR_TEXT("变形二连斩","Morph Double Slash");
        case 4081:return AIR_TEXT("斧纵斩","Axe Overhead Slash");
        case 4085:case 2953:return AIR_TEXT("突进斩","Forward Slash");
        case 4211:case 2954:return AIR_TEXT("突进直斩","Forward Overhead Slash");
        case 4103:case 4105:return AIR_TEXT("上捞斩","Rising Slash");
        case 4057:case 4064:return AIR_TEXT("二连斩","Double Slash");
        case 2936:case 4469:return AIR_TEXT("先驱","Swap Evade");
        case 299:case 4044:case 4045:case 4055:return AIR_TEXT("变剑斩","Morph to Sword");
        case 4046:return AIR_TEXT("前进变剑斩","Forward Morph Slash");
        case 4041:return AIR_TEXT("变剑","Morph to Sword");
        case 4080:return AIR_TEXT("变斧","Morph to Axe");
        case 4047:return AIR_TEXT("前进纵斩","Advancing Slash");
        case 4049:case 4042:return AIR_TEXT("纵斩","Overhead Slash");
        case 4116:return AIR_TEXT("右上捞斩","Right Rising Slash");
        case 4059:return AIR_TEXT("二连斩","Double Slash");
        case 4115:case 4110:return AIR_TEXT("变形斩","Morph Slash");
        default:return 0;
    }
}
static bool landing_swap(const struct Node *s){
    for(unsigned i=0;i<s->count;i++)if(gates[s->first+i].cmd==SA_BOOK)return true;
    return false;
}
unsigned sa_air_guide(Word a,bool zl,bool en,unsigned bugs,struct SaAirGuide *out){
    if(!owns_ground(a))return SA_GUIDE_BASE;
    const struct Node *s=combat.node;
    unsigned id=s->id;
    bool rise=id==4232||id==4233||id==4239||id==4240;
    bool recoil=id==4134||id==4135||id==4136||id==4138||id==4141;
    bool flying=flight_id(id),preview=false;
    float frame=F(a,0x500);
    struct Gauge g=gauge(a);
    unsigned opt=variant();
    bool swapping=s->mid==619||s->mid==629;
    bool escaping=escape_by_id(id)||evade_walk(id)||swapping;
    if(id==4132||id==4133){
        if(zl)return SA_GUIDE_WIRE;
        out->keys[1]=AIR_TEXT("连按 X","Repeat X");
        out->names[1]=AIR_TEXT("零距离解放","Zero Sum Discharge");
        out->ready[1]=id==4132||frame<SA_STICK_LOOP;
        if(id==4133){
            out->keys[2]=AIR_TEXT("后+X","Back + X");
            out->names[2]=AIR_TEXT("提前终结","Early Finisher");
            out->ready[2]=frame<SA_STICK_LOOP;
        }
        return SA_GUIDE_COMMANDS;
    }
    if(zl&&!rise){
        if(!flying&&!recoil&&id!=4072&&id!=4234&&id!=4241&&!escaping&&!landing_swap(s))return SA_GUIDE_BASE;
        out->ready[1]=!BYTE(a,0x2505)&&(choose_gate(s,(struct Intent){0,SA_BOOK,0},g,opt,frame)||
                                       can_reserve(s,SA_BOOK,frame));
        for(unsigned k=0;k<2;k++){
            unsigned art=sa_art_id(combat.options,combat.page,k);
            out->ready[2*k]=bugs>=arts[art].cost&&wire_input(id,art,frame);
        }
        return SA_GUIDE_WIRE;
    }
    if(recoil){
        if(sa_art_id(combat.options,combat.page,0)==WYVERN&&wire_gate(id,WYVERN,frame)){
            out->keys[1]="ZL+X";
            out->names[1]=en?arts[WYVERN_AIR].en:arts[WYVERN_AIR].zh;
            out->ready[1]=bugs>=arts[WYVERN_AIR].cost;
        }
        return SA_GUIDE_COMMANDS;
    }
    if(air_thrust(id)||id==4072){
        bool compressed=(opt&2)!=0;
        out->keys[1]=compressed?"X":AIR_TEXT("连按 X","Repeat X");
        out->names[1]=compressed?AIR_TEXT("压缩解放终结","Compressed Finisher"):
                                  AIR_TEXT("属性解放终结","Discharge Finisher");
        out->ready[1]=can_reserve(s,SA_X,frame)||choose_gate(s,(struct Intent){0,SA_X,0},g,opt,frame);
        return SA_GUIDE_COMMANDS;
    }
    bool ledge=ledge_source(id);
    if(flying&&!ledge&&!rise){
        switch(id){
            case 4161:case 4162:case 4163:case 4166:case 4168:case 4169:case 4170:id=4164;break;
            case 4173:case 4174:case 4175:case 4178:case 4179:case 4180:case 4181:case 4184:id=4176;break;
            case 4228:case 4231:case 4235:id=4229;break;
            default:return SA_GUIDE_COMMANDS;
        }
        s=state_by_id(id);
        preview=true;
    }
    if(!escaping&&!ledge&&!rise&&id!=4164&&id!=4176&&id!=4177&&id!=4229&&id!=4234)return SA_GUIDE_BASE;
    struct Intent aim={0};
    if(escaping)aim=intent(a,0,true);
    for(unsigned k=0;k<3;k++){
        if(rise&&k!=1)continue;
        unsigned cmd=rise||!k?SA_X:k==2?SA_R:swapping?SA_DODGE:ledge?SA_BOTH:SA_A;
        struct Intent in={aim.yaw,cmd,aim.direction};
        const struct Gate *w=preview?0:choose_gate(s,in,g,opt,frame);
        out->ready[k]=w&&(cmd!=SA_DODGE||can_evade(F(a,0x13e0)));
        if(!w){
            /* A future input is grey. Do not revive an expired command. */
            for(unsigned j=0;j<s->count;j++){
                const struct Gate *p=gates+s->first+j;
                if(!matches(p->cmd,in)||(!preview&&frame>=p->open))continue;
                w=choose_gate(s,in,g,opt,p->open);
                if(w)break;
            }
        }
        if(!w)continue;
        unsigned target=w->neutral&&!in.direction?w->neutral:
                        w->alternate&&choice(0)?w->alternate:w->target;
        const char *label=air_label(target,en);
        if(!label)continue;
        out->keys[k]=cmd==SA_X?"X":cmd==SA_R?"R":cmd==SA_DODGE?"B":cmd==SA_BOTH?"X+A":"A";
        out->names[k]=label;
    }
    return SA_GUIDE_COMMANDS;
}
#undef AIR_TEXT
