/* One GU strip and one GU Wirebug. Never claim another mod's emitters. */
#include "silk_glue.inc"
typedef void (*Draw)(Word,Word,Word,Word);
static Draw native_model,native_strip;
enum { NO_SILK, CAST_SILK, FALL_SILK, HANG_SILK };
struct SilkObject {Word proof,child,resource;};
static struct {
    Word actor,manager,area;
    unsigned kind,wrist;
    float start[3],end[3],tip[3],age;
    struct SilkObject strip,bug;
} silk;
static bool silk_owner(Word a){
    return a&&a==silk.actor&&silk.manager==FIELD(Word,base,0x18509e8)&&
        silk.manager==FIELD(Word,base,0x188a0d4)&&silk.area==FIELD(uint8_t,a,ROLL_AREA);
}
static Word silk_child(struct SilkObject *obj){
    if(obj->proof){
        obj->child=wirebug_child(obj->proof,obj->resource);
        if(obj->child)obj->proof=0;
    }
    return wirebug_child_matches(obj->child,obj->resource)?obj->child:0;
}
static void finish_silk(struct SilkObject *obj){
    Word child=silk_child(obj);
    if(child&&FIELD(Word,FIELD(Word,child,0),0x70)==base+0x9bd2d4)call(0x9bd2d4,child,0,0,0);
}
static void reset_silk(Word a){
    if(silk_owner(a)){
        finish_silk(&silk.strip);
        finish_silk(&silk.bug);
    }
    silk.kind=NO_SILK;
    silk.actor=0;
}
static struct SilkObject emit_silk(Word a,const float *at,unsigned uid,unsigned index,bool orient,float roll){
    struct SilkObject o={.resource=shared_effect[index]};
    /* As in LS 1.36, reserve 32 of 144 slots and keep constructor priority 0. */
    if(FIELD(volatile Word,base,0x1850a50)>=112)return o;
    uint8_t storage[0x110] __attribute__((aligned(16)));
    Word request=(Word)storage;
    call(0x40b10,request,0,0,0);
    FIELD(Word,request,20)|=1;
    for(unsigned i=0;i<3;i++)FIELD(float,request,32+4*i)=at[i];
    FIELD(Word,request,44)=0;
    if(orient){
        /* GU placement requests take degrees. Leave priority at zero. */
        FIELD(Word,request,20)|=2;
        FIELD(float,request,48)=0.f;
        FIELD(float,request,56)=roll;
        FIELD(float,request,52)=FIELD(uint16_t,a,HEADING)*(360.f/65536.f);
    }
    typedef Word (*Spawn)(Word,Word,Word,Word,Word,Word);
    Spawn spawn=(Spawn)FIELD(Word,FIELD(Word,a,0),0x138);
    o.proof=spawn(a,shared_handle,2,uid,request,FIELD(Word,a,0x3310));
    call(0x40b50,request,0,0,0);
    return o;
}
static struct SilkObject create_silk(Word a,const float *at,unsigned uid,unsigned index){
    return emit_silk(a,at,uid,index,false,0.f);
}
static unsigned silk_phase(Word a,float *age){
    if(!dash_bound(a))return NO_SILK;
    float f=FIELD(float,a,MAIN_FRAME);
    switch(wiredash.phase){
        case DASH_CAST:{
            static const unsigned starts[2][3]={{7,10,10},{5,10,10}};
            *age=f-(wiredash.wait_cast?(wiredash.kind==DASH_HIGH?13:10):starts[wiredash.airborne][wiredash.kind]);
            return *age>=0?CAST_SILK:NO_SILK;
        }
        case DASH_PULL:*age=silk.age+ctx.step;return silk.kind==CAST_SILK?CAST_SILK:NO_SILK;
        case DASH_WIREFALL_CAST:*age=f-12;return *age>=0?FALL_SILK:NO_SILK;
        case DASH_WIREFALL_FLIGHT:
            *age=silk.age+ctx.step;
            return silk.kind==FALL_SILK&&f<(wiredash.ground_wirefall?30.f:16.f)?FALL_SILK:NO_SILK;
        case DASH_HANG:*age=wiredash.age;return HANG_SILK;
        default:return NO_SILK;
    }
}
static void update_silk(Word a){
    if(!native_strip||!native_model)return;
    float age=0;
    struct SaSilk art={0};
    bool weapon=sa_wire_visual(a,&art);
    unsigned phase=weapon?16+art.kind:silk_phase(a,&age);
    if(weapon)age=art.age;
    if(silk.kind&&(!silk_owner(a)||silk.kind!=phase||age<silk.age))reset_silk(a);
    if(!phase||!load_shared_wire())return;
    bool hang=phase==HANG_SILK;
    if(!silk.kind){
        silk.actor=a;
        silk.manager=shared_manager;
        silk.area=ctx.area;
        silk.kind=phase;
        silk.wrist=weapon?art.wrist:phase==CAST_SILK?8:12;
        Word hand=pin_joint_matrix(a,silk.wrist);
        uint16_t yaw=FIELD(uint16_t,a,HEADING);
        float offset[3]={hang?0:600*hopper_sine(yaw),hang?217.245f:250.f,
                         hang?0:600*hopper_sine(yaw+16384u)};
        if(weapon){
            float dx=hopper_sine(yaw),dz=hopper_sine(yaw+16384u);
            offset[0]=art.z*dx+art.x*dz;
            offset[1]=art.y;
            offset[2]=art.z*dz-art.x*dx;
        }
        for(unsigned i=0;i<3;i++){
            float pos=FIELD(float,a,0x40+i*4);
            silk.start[i]=hand?FIELD(float,hand,48+i*4):pos;
            silk.end[i]=phase==CAST_SILK?wiredash.anchor[i]:pos+offset[i];
        }
        if(weapon)sa_signal(AV_CAST,a,art.kind,age,silk.start);
        silk.strip=create_silk(a,silk.start,hang?SW_UID_SILK_LINE_HANG:SW_UID_SILK_LINE,
                              hang?SW_SILK_LINE_HANG:SW_SILK_LINE);
        silk.bug=create_silk(a,hang?silk.end:silk.start,hang?SW_UID_WIREBUG_HANG:SW_UID_WIREBUG,
                            hang?SW_WIREBUG_HANG:SW_WIREBUG);
    }
    silk.age=age;
    float span=weapon?art.move:10.f;
    float f=hang||age>=span?1:age/span;
    for(unsigned i=0;i<3;i++)silk.tip[i]=silk.start[i]+f*(silk.end[i]-silk.start[i]);
}
static bool draw_sa_strip(Word g,Word effect,Word resource);
static void draw_strip(Word g,Word r,Word p,Word out){
    Word effect=FIELD(Word,g,8),res=effect?FIELD(Word,effect,0xf4):0;
    if(res&&res==shared_effect[SW_SA_ORBIT]&&!draw_sa_strip(g,effect,res))return;
    if(res&&(res==shared_effect[SW_SILK_LINE]||res==shared_effect[SW_SILK_LINE_HANG])){
        if(!silk_owner(ctx.actor)||effect!=silk_child(&silk.strip)||(silk.kind<16&&!dash_bound(ctx.actor)))return;
        Word particle=FIELD(Word,g,0xb0),offset=FIELD(uint16_t,g,0xd4);
        if(!particle||FIELD(uint8_t,particle,125)!=2||offset<0x80||offset>0x300)return;
        Word wrist=pin_joint_matrix(silk.actor,silk.wrist);
        if(!wrist)return;
        float span=0;
        for(unsigned i=0;i<3;i++){
            float start=FIELD(float,wrist,48+i*4),length=silk.tip[i]-start;
            span+=length*length;
            for(unsigned s=0;s<2;s++){
                float origin=FIELD(float,particle,0x20+16*s+4*i);
                FIELD(float,particle,offset+32*s+4*i)=start-origin;
                FIELD(float,particle,offset+32*s+16+4*i)=silk.tip[i]-origin;
            }
        }
        if(!(span>=4.f))return;
        static bool shown;
        if(!shown){shown=true;forge_log(1,"[rise-base] native silk strip drawn");}
    }
    native_strip(g,r,p,out);
}
static bool draw_aiki(Word generator);
static bool sa_place_light(Word g,Word effect,Word resource);
static bool mounted_model(unsigned k){
    return k==SW_SA_CHARGE||k==SW_SA_SURGE||k==SW_SA_BITE||k==SW_SA_PRESSURE;
}
static void draw_bug(Word g,Word r,Word p,Word out){
    Word effect=FIELD(Word,g,8),res=effect?FIELD(Word,effect,0xf4):0;
    if(res&&(res==shared_effect[SW_SA_CHARGE]||res==shared_effect[SW_SA_SURGE]||
             res==shared_effect[SW_SA_BITE]||res==shared_effect[SW_SA_PRESSURE])){
        if(!sa_place_light(g,effect,res))return;
    }else if(res&&res==shared_effect[SW_AIKI]){
        if(!draw_aiki(g))return;
    }else if(res&&(res==shared_effect[SW_WIREBUG]||res==shared_effect[SW_WIREBUG_HANG])){
        if(!silk_owner(ctx.actor)||effect!=silk_child(&silk.bug)||(silk.kind<16&&!dash_bound(ctx.actor)))return;
        Word particle=FIELD(Word,g,0xb0);
        if(!particle)return;
        float yaw=FIELD(int16_t,silk.actor,HEADING)*(3.14159265f/32768.f);
        float roll=.18f*hopper_sine((uint16_t)(silk.age*5900.f));
        for(unsigned s=0;s<2;s++){
            for(unsigned i=0;i<3;i++){
                FIELD(float,particle,0x20+16*s+4*i)=silk.tip[i];
                FIELD(float,particle,0x80+16*s+4*i)=0;
                FIELD(float,particle,0xd0+16*s+4*i)=2;
            }
            FIELD(float,particle,0x40+4*s)=1;
            FIELD(float,particle,0x60+16*s)=0;
            FIELD(float,particle,0x64+16*s)=yaw;
            FIELD(float,particle,0x68+16*s)=roll;
        }
        static bool shown;
        if(!shown){shown=true;forge_log(1,"[rise-base] native wirebug drawn");}
    }
    static unsigned seen;
    if(res&&seen!=(1u<<(SW_SA_PARRY-SW_SA_CRESCENT+1))-1u){
        for(unsigned k=SW_SA_CRESCENT;k<=SW_SA_PARRY;k++){
            unsigned bit=1u<<(k-SW_SA_CRESCENT);
            if(!(seen&bit)&&res==shared_effect[k]){
                seen|=bit;
                forge_log(1,"[rise-sa] native accent drawn=%u",k);
                break;
            }
        }
    }
    native_model(g,r,p,out);
}
static void install_silk(void){
    if(cb_renderer(0xab1bec,0xe92d4800,0xe5d0c046,0xe24cc001,0xe35c002f)&&
       cb_renderer(0xa956d8,0xe5d03046,0xe353001e,0x0a000002,0xe3530005)){
        forge_hook_create((void*)(base+0xab1bec),(void*)draw_strip,(void**)&native_strip);
        forge_hook_create((void*)(base+0xa956d8),(void*)draw_bug,(void**)&native_model);
    }
    if(!native_strip||!native_model)forge_log(2,"[rise-base] silk effects unavailable");
}
