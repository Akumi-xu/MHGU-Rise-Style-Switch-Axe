/* The weapon owns Cmd 21/22. The travel state owns the source motion, not
 * the GU alias, which rotates across three slots. Preserve a tapped yaw. */
static unsigned wire_air_source(const struct WirePullMotion *pull){
    static const uint16_t sources[2][3][4]={
        {{1166,1167,1163,1164},{1168,1169,1170,1171},{1123,1122,1124,1125}},
        {{1066,1067,1068,1069},{1130,1131,1127,1128},{1117,1118,1119,1120}}
    };
    unsigned motion=extended_source[wiredash.slot];
    switch(wiredash.phase){
    case DASH_HANG:return motion==WIRE_HANG_START?668:669;
    case DASH_EVADE:return 456;
    case DASH_DROP:return motion==WIRE_HANG_RELEASE?671:670;
    case DASH_PULL:case DASH_FALL:
        return sources[wiredash.airborne][wiredash.kind][(wiredash.phase==DASH_FALL?2:0)+(motion!=pull->start)];
    default:return 0;
    }
}
static bool update_wire_air_commands(Word actor,float frame,unsigned pressed,unsigned held,
                                     const struct WirePullMotion *pull){
    bool hanging=wiredash.phase==DASH_HANG;
    bool travelling=wiredash.phase==DASH_PULL||wiredash.phase==DASH_FALL;
    bool steering=FIELD(uint16_t,actor,STICK_MAGNITUDE)>=50;
    unsigned node=wire_air_source(pull);
    unsigned gx=sa_draw_gate(node,0,frame),gr=sa_draw_gate(node,1,frame);
    if(!(held&(PAD_ZL|PAD_L))){
        uint16_t aim=steering?input_heading(actor):FIELD(uint16_t,actor,HEADING);
        if(gr&&sheathed_axe_pressed(pressed)){
            wiredash.attack|=WIRE_FOLLOW_AXE;
            wiredash.wirefall_weapon_yaw=aim;
        }
        if(gx&&(pressed&PAD_X)){
            wiredash.attack|=WIRE_FOLLOW_SWORD;
            wiredash.wirefall_sword_yaw=aim;
        }
    }
    if(hanging&&(pressed&PAD_B)){
        if(steering){
            wiredash.evade=true;
            wiredash.evade_heading=input_heading(actor);
        }else if((node!=668||frame>=30.f)&&release_wire_hang(actor,false))return true;
    }
    if(wiredash.evade&&wiredash.age>=10.f){
        if(start_wire_dodge(actor,wiredash.evade_heading))return true;
        wiredash.evade=false;
    }
    bool r=(wiredash.attack&WIRE_FOLLOW_AXE)&&gr==2;
    if((r||((wiredash.attack&WIRE_FOLLOW_SWORD)&&gx==2))&&!wiredash.evade&&!(held&(PAD_ZL|PAD_L))){
        unsigned action=travelling?(r?SA_WIRE_R:SA_WIRE_X):hanging?(r?SA_HANG_R:SA_HANG_X):
                        (r?SA_DRAW_R:SA_DRAW_X);
        float gravity=FIELD(float,actor,GRAVITY);
        uint16_t yaw=FIELD(uint16_t,actor,HEADING);
        face_heading(actor,steering?input_heading(actor):r?wiredash.wirefall_weapon_yaw:wiredash.wirefall_sword_yaw);
        if(travelling)FIELD(float,actor,GRAVITY)=-1.5f;
        if(start_air_follow(actor,action,false)){
            wiredash.actor=0;
            return true;
        }
        wiredash.attack=0;
        face_heading(actor,yaw);
        FIELD(float,actor,GRAVITY)=gravity;
    }
    if(travelling&&steering&&(pressed&PAD_B)&&start_wire_dodge(actor,input_heading(actor)))return true;
    if(!travelling||!(pressed&PAD_A)||!dash_stage_blended(actor,DASH_HANG,WIRE_HANG_START,10))return false;
    FIELD(float,actor,GRAVITY)=0.f;
    for(unsigned i=0;i<3;i++)FIELD(float,actor,VELOCITY+i*4)=0.f;
    return true;
}
