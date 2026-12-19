/* A thrust can hit before the hunter lands. Bind only when 4132 actually
 * begins, after rechecking the first contact and the distance to the foe.
 * The stored offset is in world axes at bind time, never a matrix pointer. */
static bool latch_range(float dx,float dy,float dz){
    return dx*dx+dy*dy+dz*dz<SA_STICK_LIMIT*SA_STICK_LIMIT;
}
static bool begin_latch(Word a){
    const struct SaPending *p=&power_state.attached;
    float at[3];
    if(!p->target.uid||!sa_point(a,p,at))return false;
    Word m=p->target.ptr;
    if(!latch_range(F(m,0x40)+power_state.x-F(a,0x40),0.f,
                    F(m,0x48)+power_state.z-F(a,0x48)))return false;
    float d2=0;
    for(unsigned j=0;j<3;j++){
        float d=F(a,0x40+4*j)-at[j];
        power_state.offset[j]=d;
        d2+=d*d;
    }
    /* Reject stale or non-finite contact coordinates before starting 144. */
    if(!(d2<400.f*400.f))return false;
    power_state.hunter_yaw=H(a,0xfec);
    power_state.monster_yaw=H(p->target.uid,0x54);
    forge_log(1,"[rise-sa] latch joint=%u offset=%d,%d,%d yaw=%u enemy=%u",p->joint,
              (int)power_state.offset[0],(int)power_state.offset[1],(int)power_state.offset[2],
              power_state.hunter_yaw,power_state.monster_yaw);
    return true;
}
static bool follow_latch(Word a,unsigned id,float frame){
    const struct SaPending *p=&power_state.attached;
    float at[3];
    if(!p->target.uid||!sa_point(a,p,at))return false;
    /* Track the bone in 3D, but rotate the upright GU hunter only around
     * the monster's heading. A twisting tail must not roll the camera. */
    uint16_t turn=H(p->target.uid,0x54)-power_state.monster_yaw;
    uint16_t yaw=power_state.hunter_yaw+turn;
    float c=sa_sin(turn+16384),s=sa_sin(turn);
    const float *o=power_state.offset;
    float x=o[0]*c+o[2]*s,z=o[2]*c-o[0]*s;
    float t=id==4132&&frame<SA_STICK_APPROACH?frame/SA_STICK_APPROACH:1.f;
    t=t*t*(3.f-2.f*t);
    /* MOT145 right-hand root (-7.4,98.7,59.7) plus 60 cm along the
     * rendered blade (.195,-.257,.946). Anchor inside the blade, so
     * weapon-specific tip length and the small recoil cannot drag us. */
    c=sa_sin(yaw+16384);s=sa_sin(yaw);
    x=at[0]+x*(1.f-t)-t*(4.f*c+116.f*s);
    z=at[2]+z*(1.f-t)-t*(116.f*c-4.f*s);
    float y=at[1]+o[1]*(1.f-t)-t*83.f;
    float ground=F(a,0x10f0);
    if(y<ground)y=ground;
    if(!latch_range(x-F(a,0x40),y-F(a,0x44),z-F(a,0x48)))return false;
    face(a,yaw);
    F(a,0x40)=x;F(a,0x44)=y;F(a,0x48)=z;
    if(y>ground+1.f){
        /* Keep a real downward acceleration, so GU can take over on
         * damage or loss of ownership, even in the middle of a lift. */
        BYTE(a,0x2505)=2;
        BYTE(a,0x2ed3)=1;
        F(a,0x1010)=F(a,0x1014)=F(a,0x1018)=0.f;
        F(a,0x1024)=-.44f;
    }else if(BYTE(a,0x2505)==2)land_stop(a);
    return true;
}
static unsigned drop_latch(Word a){
    power_state.attached.target.ptr=0;
    power_state.hit[0].live=false;
    forge_log(1,"[rise-sa] latch released node=%u",combat.node->id);
    if(F(a,0x44)>F(a,0x10f0)+1.f){
        launch_blade(a,0.f,0.f,-.44f);
        return play(a,4138,0,6,false);
    }
    land_stop(a);
    return play(a,4139,0,6,false);
}
