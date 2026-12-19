/* Store the two hunter axes in the struck joint's basis. Project the
 * current pose back to upright yaw, rejecting a singular upside-down pose. */
static bool bind_axes(Word mat,uint16_t yaw){
    float c=sa_sin(yaw+16384),s=sa_sin(yaw);
    for(unsigned j=0;j<3;j++){
        float x=F(mat,16*j),y=F(mat,16*j+4),z=F(mat,16*j+8);
        float n=x*x+y*y+z*z;
        if(!(n>.0001f))return false;
        power_state.right[j]=(x*c-z*s)/n;
        power_state.forward[j]=(x*s+z*c)/n;
    }
    power_state.twist=0;
    return true;
}
static uint16_t joint_yaw(Word mat,uint16_t base_yaw){
    float c=0,s=0;
    for(unsigned j=0;j<3;j++){
        float x=F(mat,16*j),z=F(mat,16*j+8);
        c+=x*power_state.right[j]+z*power_state.forward[j];
        s+=x*power_state.forward[j]-z*power_state.right[j];
    }
    /* Root turns apply immediately. Limit only local articulation so a
     * rolling limb can't spin the hunter or pull them through the torso. */
    int target=0;
    if(c*c+s*s>.16f){
        float co=sa_sin(base_yaw+16384),si=sa_sin(base_yaw);
        float side=s*co-c*si,ahead=s*si+c*co;
        int sign=side<0?-1:1;
        if(side<0)side=-side;
        unsigned lo=0,hi=8192;
        while(lo<hi){
            unsigned mid=(lo+hi)/2;
            if(side*sa_sin(mid+16384)>ahead*sa_sin(mid))lo=mid+1;
            else hi=mid;
        }
        target=sign*(int)lo;
    }
    int delta=target-power_state.twist;
    power_state.twist+=delta>1092?1092:delta< -1092?-1092:delta;
    return base_yaw+power_state.twist;
}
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
    power_state.blade_slide=0.f;
    power_state.catching_up=false;
    for(unsigned j=0;j<3;j++)power_state.last_root[j]=F(m,64+4*j);
    power_state.hunter_yaw=H(a,0xfec);
    Word mat=joint_matrix(m,p->joint);
    if(!mat||!bind_axes(mat,power_state.hunter_yaw))return false;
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
    Word mat=joint_matrix(p->target.ptr,p->joint);
    if(!mat)return false;
    uint16_t turn=H(p->target.uid,0x54)-power_state.monster_yaw;
    uint16_t yaw=joint_yaw(mat,power_state.hunter_yaw+turn);
    turn=yaw-power_state.hunter_yaw;
    float c=sa_sin(turn+16384),s=sa_sin(turn);
    const float *o=power_state.offset;
    float x=o[0]*c+o[2]*s,z=o[2]*c-o[0]*s;
    float t=id==4132&&frame<SA_STICK_APPROACH?frame/SA_STICK_APPROACH:1.f;
    t=t*t*(3.f-2.f*t);
    /* MOT145 right-hand root (-7.4,98.7,59.7) plus 38 cm along the
     * rendered blade (.195,-.257,.946). Anchor inside the blade, so
     * weapon-specific tip length and the small recoil cannot drag us. */
    c=sa_sin(yaw+16384);s=sa_sin(yaw);
    /* Seat the blade 22 units deeper. Moving back along its sloping
     * axis keeps the nearer blade point on the same joint. */
    x=at[0]+x*(1.f-t)-t*(95.f*s);
    z=at[2]+z*(1.f-t)-t*(95.f*c);
    float y=at[1]+o[1]*(1.f-t)-t*89.f;
    float ground=F(a,0x10f0);
    /* When the feet reach terrain, keep the same point on the limb.
     * Use more of the descending blade, without pitching the wrist or
     * snapping the hunter along the weapon on a sudden stomp. */
    float need=(ground-y)/.257f;
    if(need<0.f)need=0.f;
    if(need>80.f)need=80.f;
    float delta=need-power_state.blade_slide;
    float slide=power_state.blade_slide+(delta>10.f?10.f:delta< -10.f?-10.f:delta);
    power_state.blade_slide=slide;
    x-=slide*(.195f*c+.946f*s);
    z-=slide*(.946f*c-.195f*s);
    y+=slide*.257f;
    if(y<ground)y=ground;
    float root2=0;
    for(unsigned j=0;j<3;j++){
        float v=F(p->target.ptr,64+4*j),d=v-power_state.last_root[j];
        root2+=d*d;
        power_state.last_root[j]=v;
    }
    float dx=x-F(a,64),dy=y-F(a,68),dz=z-F(a,72);
    if(!latch_range(dx,dy,dz)){
        /* One fast limb stroke can cross the step limit. Allow only
         * one partial step, never chase a warp or a stale target. */
        if(power_state.catching_up||!(root2<60.f*60.f)||
           !(dx*dx+dy*dy+dz*dz<1.96f*SA_STICK_LIMIT*SA_STICK_LIMIT))return false;
        x-=.3f*dx;y-=.3f*dy;z-=.3f*dz;
        power_state.catching_up=true;
        forge_log(1,"[rise-sa] latch catch-up joint=%u",p->joint);
    }else power_state.catching_up=false;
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
