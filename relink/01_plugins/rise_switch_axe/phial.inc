/* The axe has no Sakura shell resource. Use an independent GU attack ID
 * and move only its own freshly computed sphere during collision. */
static Word (*native_shapes)(Word);
static float sa_sin(uint16_t heading){
    int angle=(int16_t)heading;
    if(angle>16384)angle=32768-angle;
    if(angle< -16384)angle=-32768-angle;
    float x=(float)angle*(3.14159265f/32768.f),q=x*x;
    return x*(1.f+q*(-1.f/6.f+q*(1.f/120.f-q/5040.f)));
}
static Word active_shape(Word manager,Word a,unsigned lane,unsigned shape){
    const struct SaContact *c=power_state.hit+lane;
    Word hit=a+0x3020+lane*SA_EXTRA;
    if(!c->live||H(hit,0x34)!=c->id||U(hit,0x88)!=shape||!BYTE(hit,5))return 0;
    /* Only touch a record that is actually in this manager's current list.
     * Indices are recycled between frames, including on hitstop. */
    Word entry=U(manager,0x2020);
    for(unsigned i=0;entry&&entry!=hit&&i<4096;i++)entry=U(entry,0x2c);
    if(entry!=hit||!(BYTE(hit,8)&1)||BYTE(hit,7)!=BYTE(a,0x1054))return 0;
    unsigned first=U(hit,0x1c);
    return first<64?manager+0x2030+first*32:0;
}
/* Only while constrained, put the nearest point of the active 170 cm
 * blade segment on the bound joint. Translate both endpoints equally.
 * Preserve GU's hit IDs, radius, active windows and damage resolution. */
static bool pin_blade(Word shape,const float at[3]){
    if(BYTE(shape,0)!=2&&BYTE(shape,0)!=3)return false;
    float v[3],d[3],len=0.f,dot=0.f;
    for(unsigned j=0;j<3;j++){
        v[j]=F(shape,20+4*j)-F(shape,8+4*j);
        d[j]=at[j]-F(shape,8+4*j);
        len+=v[j]*v[j];dot+=v[j]*d[j];
    }
    if(!(len>1.f&&len<400.f*400.f))return false;
    float ratio=dot<0.f?0.f:dot>len?1.f:dot/len;
    float dist=0.f;
    for(unsigned j=0;j<3;j++){
        d[j]-=ratio*v[j];
        dist+=d[j]*d[j];
    }
    if(!(dist<SA_STICK_LIMIT*SA_STICK_LIMIT))return false;
    for(unsigned j=0;j<3;j++){
        F(shape,8+4*j)+=d[j];
        F(shape,20+4*j)+=d[j];
    }
    return true;
}
/* Only resize the active local discharge. Shape 6 is also used by
 * Soaring Wyvern Blade and shape 4 by several unrelated explosions.
 * Set the radius once from the unscaled GU value, never compound it. */
static void discharge_radius(Word shape,unsigned lane,unsigned row){
    if(!shape)return;
    float original;
    if(lane==0&&(BYTE(shape,0)==2||BYTE(shape,0)==3)&&row>=13&&row<=18)
        original=row<17?52.f:50.f;
    else if(lane==1&&BYTE(shape,0)==1&&row<=3)original=170.f;
    else return;
    if(F(shape,4)==original)F(shape,4)=original*1.1f;
#ifdef SA_RANGE_TRACE
    static unsigned traced[2];
    if(!(traced[lane]&(1u<<row))){
        traced[lane]|=1u<<row;
        forge_log(1,"[rise-sa] range lane=%u row=%u kind=%u radius100=%u",
                  lane,row,BYTE(shape,0),(unsigned)(F(shape,4)*100.f+.5f));
    }
#endif
}
static Word position_phial(Word manager){
    Word result=native_shapes(manager);
    const struct SaContact *blade=power_state.hit,*c=blade+1;
    bool stick=blade->live&&(blade->row==17||blade->row==18);
    bool thrust=blade->live&&blade->row>=13&&blade->row<=16&&!(variant()&2);
    if(!c->live&&!stick&&!thrust)return result;
    Word players=U(base,0x1885b58);
    Word a=players?invoke(0x2772c4,players,0,0,0):0;
    if(!a||a!=power_state.owner)return result;
    if((stick||thrust)&&owns_ground(a)&&combat.node->id==blade->node){
        Word shape=active_shape(manager,a,0,stick?7:6);
        discharge_radius(shape,0,blade->row);
        float at[3];
        if(stick&&shape&&attached_node(blade->node)&&sa_point(a,&power_state.attached,at))pin_blade(shape,at);
    }
    if(!c->live)return result;
    Word sphere=active_shape(manager,a,1,c->row==6?5:4);
    if(!sphere||BYTE(sphere,0)!=1)return result;
    discharge_radius(sphere,1,c->row);
    Word hit=a+0x3020+SA_EXTRA;
    const struct SaPending *p=&power_state.emitted;
    if(c->row==0||c->row==1||c->row==4||c->row==7){
        /* A free finisher stays in front of the hunter even on a miss.
         * Never pull a distant monster back into a normal discharge. */
        unsigned yaw=H(a,0xfec);
        F(sphere,8)=F(a,0x40)+150.f*sa_sin(yaw);
        F(sphere,12)=F(a,0x44)+90.f;
        F(sphere,16)=F(a,0x48)+150.f*sa_sin(yaw+16384);
        return result;
    }
    float pos[3];
    if(!sa_point(a,p,pos)){BYTE(hit,5)=0;F(sphere,4)=0.f;return result;}
    for(unsigned j=0;j<3;j++)F(sphere,8+4*j)=pos[j];
    return result;
}
static bool ensure_shapes(void){
    if(!native_shapes){
        Word site=base+0x17260c;
        if((U(site,0)==0xe92d4ff0&&U(site,4)==0xe24dd0e4)||
           (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3)))
            forge_hook_create((void*)site,(void*)position_phial,(void**)&native_shapes);
        if(!native_shapes)forge_log(2,"[rise-sa] phial position hook unavailable");
    }
    return native_shapes!=0;
}
static void fire_followup(Word a,const struct SaPending *p){
    if(!native_shapes)return;
    power_state.emitted=*p;
    emit_burst(a,p->row);
}
