/* Stock Switch Axe PEL. GU supplies the equipment parent and phial
 * material itself, including the exhaust variant. No private sword trail. */
static bool w08_ready(Word a){
    return a&&a==ctx.actor&&av.area==FIELD(uint8_t,a,ROLL_AREA)&&
        av.manager&&av.manager==FIELD(Word,base,0x18509e8)&&av.manager==FIELD(Word,base,0x188a0d4)&&
        FIELD(Word,a,0x3304)&&FIELD(volatile Word,base,0x1850a50)<112;
}
static void w08_sword(bool repeat){
    Word a=av.actor;
    if(!w08_ready(a)||!(FIELD(uint8_t,a,0x2749)&1))return;
    Word model=FIELD(Word,a,0x23a0);
    if(!model||FIELD(Word,model,0x30)!=a)return;
    call(0x11a72bc,a,repeat,0,0);
    forge_log(1,"[rise-sa] w08 blade=%u mot=%u f=%u",repeat,av.mid,(unsigned)av.f);
}
/* GU shell/pl/w08, pl_w08_000 / pl_w08_001. Select only the visual
 * variant. Spawning the actual shell would apply GU's damage a second time.
 * The native release uses a separate colour field from the sword. */
static unsigned w08_shell(Word a,Word req,bool short_release){
    Word table=FIELD(Word,a,0);
    Call query=(Call)(uintptr_t)FIELD(Word,table,0x15c);
    unsigned phial=query(a,27,0,0),element=query(a,17,0,0);
    unsigned uid=510+short_release;
    if(phial==3)return uid+2;
    if(phial==1&&element>=1&&element<=5){
        Call sealed=(Call)(uintptr_t)FIELD(Word,table,0x1b4);
        if(sealed(a,0x300,0,0)==1&&(call(0x2864c4,a,0xb9,0,0)!=1||element!=4))return uid;
        static const uint8_t variant[]={4,6,8,12,10};
        return uid+variant[element-1];
    }
    static const uint8_t palette[]={8,9,10,0,12,11};
    Word slots=FIELD(Word,av.manager,0x40);
    Word colours=slots?FIELD(Word,slots,4):0;
    if(colours&&phial<ARRAY_SIZE(palette)&&FIELD(Word,colours,0x74)){
        Word tone=FIELD(Word,FIELD(Word,colours,0x74),4*palette[phial]);
        if(tone){
            FIELD(Word,req,0x18)|=0x40;
            FIELD(Word,req,0x94)=FIELD(Word,tone,8);
        }
    }
    return uid;
}
/* Group 1 resolves the stock hand joints, offsets and axes. Group 2
 * takes a snapshot of the real burst point before recoil moves the blade. */
static void w08_emit(unsigned uid,const float *at){
    Word a=av.actor;
    if(!w08_ready(a)||(!at&&FIELD(Word,a,0xfd4)!=a))return;
    uint8_t storage[0x110] __attribute__((aligned(16)));
    Word req=(Word)(uintptr_t)storage;
    call(0x40b10,req,0,0,0);
    FIELD(Word,req,8)=2;
    if(at){
        uid=w08_shell(a,req,uid==511);
        FIELD(Word,req,20)|=1;
        for(unsigned k=0;k<3;k++)FIELD(float,req,32+k*4)=at[k];
        FIELD(Word,req,44)=0;
    }else{
        FIELD(Word,req,0x1c)|=2;
        FIELD(Word,req,0xd0)=a+0xfd0;
    }
    Word proof=call(0x2ae620,a,at?2:1,uid,req);
    call(0x40b50,req,0,0,0);
    forge_log(1,"[rise-sa] w08 group=%u uid=%u proof=%u mot=%u f=%u",at?2:1,uid,!!proof,av.mid,(unsigned)av.f);
}
