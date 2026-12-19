/* The GU remap is from the animation bone to the model's palette, not a
 * uniform ordering across models. Never retain a palette pointer across frames. */
static Word sa_joint(Word model,unsigned bone){
    Word count=FIELD(Word,model,0x490),map=FIELD(Word,model,0x498),pal=FIELD(Word,model,0x494);
    if(!pal||!map||count<4||count>64||bone>=count)return 0;
    unsigned id=FIELD(uint8_t,map,bone);
    if(id>=count)return 0;
    Word m=pal+160*id+16;
    float distance=0.f,size=0.f;
    for(unsigned k=0;k<3;k++){
        float v=FIELD(float,m,48+4*k)-FIELD(float,model,0xe0+4*k);
        float z=FIELD(float,m,32+4*k);
        distance+=v*v;
        size+=z*z;
    }
    return distance<260.f*260.f&&size>.04f&&size<10.f?m:0;
}
static void joint_at(Word a,unsigned mount,float *pos){
    Word model=FIELD(Word,a,0x23a0);
    if(mount<=BODY||mount>=ARRAY_SIZE(sa_mounts)||!model||FIELD(Word,model,0x30)!=a){
        for(unsigned k=0;k<3;k++)pos[k]=FIELD(float,a,0x40+4*k)+(k==1?100.f:0.f);
        return;
    }
    const struct SaMount *p=sa_mounts+mount;
    float local[3]={p->xyz[0],p->xyz[1],p->xyz[2]};
    if(mount==TIP||mount==ELECTRIC){
        float sword=sa_rail_fraction(a);
        const float *lo=sa_mounts[mount==TIP?TIP:AXE_ARC].xyz;
        const float *hi=sa_mounts[mount==TIP?SWORD_TIP:ELECTRIC].xyz;
        for(unsigned k=0;k<3;k++)local[k]=lo[k]+sword*(hi[k]-lo[k]);
    }
    Word m=sa_joint(model,p->bone);
    if(!m){
        /* Missing palette / incompatible third-party model. Use a bounded
         * model-relative location for this frame only. */
        m=model+0xb0;
        if(p->bone){
            local[0]=local[1]=0.f;
            local[2]=p->bone==2?48.f:119.f;
        }
    }
    for(unsigned k=0;k<3;k++)
        pos[k]=FIELD(float,m,48+4*k)+FIELD(float,m,4*k)*local[0]+
               FIELD(float,m,16+4*k)*local[1]+FIELD(float,m,32+4*k)*local[2];
#ifdef SA_PROBE
    static Word seen;
    if(!(seen&(1u<<mount))){
        seen|=1u<<mount;
        forge_log(1,"[mount] id=%u bone=%u palette=%u mot=%u f=%u local=%d,%d,%d",
            mount,p->bone,(unsigned)(m!=model+0xb0),av.mid,(unsigned)av.f,
            (int)(local[0]*100),(int)(local[1]*100),(int)(local[2]*100));
    }
#endif
}
static unsigned pressure_joint(unsigned id){
    return id==53||id==5001?VENT:NOZZLE;
}
