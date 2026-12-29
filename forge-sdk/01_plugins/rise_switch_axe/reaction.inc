/* Preserve GU action, phase, floor, direction and knockdown timers. Only
 * swap an identified recovery pose, never request the damage action again. */
static struct {
    unsigned n,phase,physics,area,form,drawn,mid,cell;
    Word edges,down;
    float age[6],sample;
} hit;
static void hit_cancel(void){hit.edges=hit.down=0;hit.sample=-1.f;}
/* Ordinary group 64 ticks discard ground orders but still sample recovery.
 * Closed input during a pause also cancels that independent reservation. */
void sa_cancel_blocked_orders(void){
    sa_cancel_orders();
    hit_cancel();
}
static void hit_clear(void){hit.mid=0;hit_cancel();}
static bool hit_owner(Word a){
    return a&&a==grip_owner&&hit.mid&&hit.area==BYTE(a,0x1054)&&
        hit.form==U(a,0x3328)&&hit.drawn==(BYTE(a,0x2749)&1)&&
        combat.valid&&combat.bank&&U(a,0xf18)&&U(U(a,0xf18),0x64)==combat.bank;
}
static bool hit_bound(Word a){
    return hit_owner(a)&&H(a,0x2506)==64&&H(a,0x250a)==hit.n&&
        hit.phase==BYTE(a,5)&&hit.physics==BYTE(a,0x2505)&&
        (hit.cell?H(a,0x4b4)==0x500+hit.cell&&
         U(combat.bank,8+4*hit.cell)==U(combat.bank,8+4*motions[hit.mid].slot):
         H(a,0x4b4)==hit.mid);
}
/* Aliases 5..7 normally select a weapon controller. A sheathed
 * damage pose must ask both equipment passes for GU's folded back rig. */
static bool hit_folded(Word a){
    return hit_bound(a)&&!hit.drawn&&hit.cell;
}
bool sa_hit_window(Word a){
    return hit_bound(a)&&hit.cell&&(hit.n==2||hit.n==3||hit.n==119||hit.n==120)&&
        F(a,0x500)>=0&&F(a,0x500)<motions[hit.mid].length-1.f;
}
static bool sa_ears(unsigned n){return n==80||(n>=12&&n<=15);}
/* GU enters the same wind recovery clip at F20 after light wind, F0
 * after heavy wind. The quake clip includes its own onset and hold.
 * Observe these native carriers without replacing or retiming them. */
static bool hit_wind_quake(unsigned n,unsigned phase,unsigned physics,unsigned clip,float f){
    if(physics)return false;
    if((n==16||n==17)&&phase==3&&clip==282){
        float first=n==16?20.f:0.f;
        return f>=first&&f<=first+2.1f;
    }
    return n==18&&phase==1&&clip==283&&f>=0.f&&f<=2.1f;
}
static unsigned hit_grip(Word a){
    if(!a||a!=grip_owner||!(BYTE(a,0x2749)&1)||H(a,0x2506)!=64||
       U(a,0x3328)>1||!ground_ready(a))return 0;
    if(hit_bound(a)&&hit.cell)return hit.mid;
    unsigned n=H(a,0x250a),m=H(a,0x4b4),p=BYTE(a,5),v=BYTE(a,0x2505);
    bool ears=!v&&sa_ears(n)&&((p==1&&m==267)||(p==2&&m==268));
    bool launch=v==2&&p==1&&(((n==4||n==25)&&m==261)||((n==5||n==36)&&m==264)||
        ((n==4||n==6)&&m==270)||((n==5||n==7)&&m==276)||(n==6&&m==269)||(n==7&&m==275));
    bool down=v==4&&p==2&&((n==4&&m==262)||(n==5&&m==265)||((n==6||n==7)&&m==271));
    return ears||launch||down?(U(a,0x3328)?17:1):0;
}
/* Clock the six physical edges separately. A held button from before the
 * tail is not part of a chord. Frozen poses don't advance this clock. */
static void hit_sample(const RiseContext *ctx,float frame,bool allow){
    const Word pads[]={X,A,B,Y,R,ZR};
    Word down=ctx->held&(X|A|B|Y|R|ZR),fresh=ctx->pressed&down&~hit.down;
    hit.down=down;
    hit.edges&=down;
    if(!allow||(ctx->held&(L|ZL))||!(ctx->step>0.f&&ctx->step<=6.f)||
       !(frame>=0.f&&frame>=hit.sample)){
        hit.edges=0;hit.sample=frame;return;
    }
    if(hit.sample==frame)return;
    hit.sample=frame;
    for(unsigned i=0;i<6;i++){
        Word pad=pads[i];
        if(fresh&pad){hit.age[i]=0.f;hit.edges|=pad;}
        else if((hit.edges&pad)&&(hit.age[i]+=ctx->step)>=4.f)hit.edges&=~pad;
    }
}
/* Only extend a surviving reservation by a real edge at the idle handoff.
 * If GU already chose an action, or only idle edges remain, leave it alone. */
static Word hit_take(const RiseContext *ctx,bool idle){
    Word keys=hit.edges&ctx->held;
    if(!idle||(ctx->held&(ZL|L)))keys=0;
    if(keys)keys|=ctx->pressed&ctx->held&~hit.down&(X|A|B|Y|R|ZR);
    hit_clear();
    return keys;
}
bool sa_split_draw(void);
static unsigned hit_choice(Word keys,bool drawn,bool sword,bool split,bool can_roll){
    unsigned roll=(can_roll&&(keys&B))?SA_DODGE:0;
    unsigned morph=(keys&(R|ZR))?SA_R:0;
    unsigned face_key=command(keys,keys&(X|A));
    /* 1: Cmd22,21,24. A shared sprint shoulder alone is not Cmd22. */
    if(!drawn){
        if(morph&&(split||face_key==SA_BOTH))return morph;
        return (keys&X)?SA_X:roll;
    }
    /* 236 refs 484..491, 3987 refs 6448..6458. */
    unsigned sheath=(keys&Y)?SA_SHEATHE:0;
    if(sword)return roll?roll:morph?morph:face_key?face_key:sheath;
    return face_key?face_key:morph?morph:sheath?sheath:roll;
}
static unsigned hit_pick(Word a,Word keys,bool split){
    if(BYTE(a,0x2505)||BYTE(a,0x31e0))return 0;
    /* 3987 checks the forced change back to axe before even the roll. */
    if(hit.drawn&&hit.form&&!permitted(2,gauge(a)))return 0;
    return hit_choice(keys,hit.drawn,hit.form,split,can_evade(F(a,0x13e0)));
}
static void hit_exit(Word a,Word keys){
    if(!keys)return;
    unsigned key=hit_pick(a,keys,sa_split_draw());
    if(!key)return;
    if(key==SA_DODGE){
        invoke(0x2ab670,a,1,6,0);
        return;
    }
    if(!hit.drawn){
        if(key==SA_X||key==SA_R)invoke(0x2ab670,a,16,key==SA_X?14:sa_ground_draw_action(a),0);
        return;
    }
    if(key==SA_SHEATHE){invoke(0x2ab670,a,1,hit.form?161:2,0);return;}
    struct Intent in=intent(a,key,false);
    unsigned id=idle_attack(hit.form,in,gauge(a),choice(0));
    if(!id)return;
    invoke(0x2ab670,a,16,2,0);
    if(H(a,0x2506)!=16||H(a,0x250a)!=2)return;
    if(in.direction)face(a,in.yaw);
    play(a,id,0,id==4211?4:10,false);
}
static void hit_tick(const RiseContext *ctx){
    Word a=ctx->actor;
    unsigned g=H(a,0x2506),n=H(a,0x250a),m=H(a,0x4b4),p=BYTE(a,5),v=BYTE(a,0x2505);
    if(g!=64){
        bool idle=hit_owner(a)&&g==1&&!n&&H(a,0x2508)==64&&H(a,0x250c)==hit.n;
        hit_exit(a,hit_take(ctx,idle));
        return;
    }
    float f=F(a,0x500);
    if(!hit_bound(a)){
        hit_clear();
        if(U(a,0x3328)>1||!ground_ready(a)||BYTE(a,0x31e0))return;
        unsigned mid=0,form=U(a,0x3328),drawn=BYTE(a,0x2749)&1;
        unsigned offset=!drawn?400:form?100:0;
        if(!v&&p==2&&sa_ears(n)&&m==268)mid=n==80?268:455+offset;
        if(!v&&p==1&&drawn&&n<=1&&(m==(form?1482:1481)||m==257||(!n&&m==256)))
            mid=400+form*5+n*3;
        if(!v&&p==2&&((n==2&&m==272)||(n==3&&m==263))){
            mid=450+offset+n-2;
            f-=n==2?34.f:58.f;
        }
        if(v==4&&p==1&&H(a,0x2508)==64&&
           ((n==119&&m==263&&H(a,0x250c)==4)||(n==120&&m==272&&H(a,0x250c)==5)))
            mid=452+offset+n-119;
        if(v==4&&p==3&&((n==25&&m==285)||(n==36&&m==287)))mid=m;
        if(hit_wind_quake(n,p,v,m,f))mid=m;
        else if(!mid||!(f>=0.f&&f<=2.1f))return;
        unsigned cell=0;
        if(mid!=m){
            cell=bind_slot(motions[mid].slot);
            PlayMotion native=(PlayMotion)(uintptr_t)(base+0x2a1d8c);
            native(a,0,5000+cell,0x81,6.f,f,1.f);
            if(H(a,0x4b4)!=0x500+cell)return;
            F(a,0x50c)=F(a,0x14b0)=1.f;
        }
        hit.n=n;hit.phase=p;hit.physics=v;hit.area=BYTE(a,0x1054);
        hit.drawn=drawn;hit.form=form;hit.mid=mid;hit.cell=cell;
    }
    /* Native clips keep their GU exit. Never advance the recovery itself. */
    hit_sample(ctx,f,!BYTE(a,0x31e0)&&(!hit.cell||f+4.f>=motions[hit.mid].length-1.f));
}

