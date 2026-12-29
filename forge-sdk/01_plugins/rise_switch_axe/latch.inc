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
/* For high contacts, waiting for touchdown can put a confirmed hit
 * outside the 400-unit reach. Use the live limb, not the monster root
 * or species. Keep the regular landing route for low contacts. */
static bool high_latch(Word a,unsigned id){
    if(!power_state.grab||(id!=4207&&id!=4210&&id!=4208)||BYTE(a,0x2505)!=2)return false;
    float at[3];
    if(!sa_point(a,&power_state.attached,at))return false;
    float h=at[1]-F(a,0x10f0),x=at[0]-F(a,64),z=at[2]-F(a,72);
    return h>0.f&&F(a,68)>F(a,0x10f0)+1.f&&x*x+h*h+z*z>=400.f*400.f;
}
static bool latch_range(float dx,float dy,float dz){
    return dx*dx+dy*dy+dz*dz<SA_STICK_LIMIT*SA_STICK_LIMIT;
}
static bool begin_latch(Word a){
    const struct SaPending *p=&power_state.attached;
    float at[3];
    if(!p->target.uid||p->surface||!sa_point(a,p,at)||
       F(a,0x10f0)-at[1]>SA_STICK_LIMIT)return false;
    Word m=p->target.ptr;
    if(!latch_range(F(m,0x40)+power_state.x-F(a,0x40),0.f,
                    F(m,0x48)+power_state.z-F(a,0x48)))return false;
    float d2=0;
    for(unsigned j=0;j<3;j++){
        float d=F(a,0x40+4*j)-at[j];
        power_state.offset[j]=F(a,64+4*j)-(j==1?0.f:F(m,64+4*j));
        d2+=d*d;
    }
    /* Reject stale or non-finite contact coordinates before starting 144. */
    if(!(d2<400.f*400.f))return false;
    power_state.floor_lift=power_state.blade_slide=0.f;
    for(unsigned j=0;j<3;j++)power_state.travel[j]=0.f;
    power_state.catching_up=power_state.flinch_step=power_state.flinch_wait=false;
    power_state.last_action=U(m,0x73e0);
    for(unsigned j=0;j<3;j++)power_state.last_root[j]=F(m,64+4*j);
    power_state.hunter_yaw=H(a,0xfec);
    Word mat=joint_matrix(m,p->joint);
    if(!mat||!bind_axes(mat,power_state.hunter_yaw))return false;
    power_state.monster_yaw=H(p->target.uid,0x54);
    forge_log(1,"[rise-sa] latch joint=%u offset=%d,%d,%d yaw=%u enemy=%u",p->joint,
              (int)(F(a,64)-at[0]),(int)(F(a,68)-at[1]),(int)(F(a,72)-at[2]),
              power_state.hunter_yaw,power_state.monster_yaw);
    return true;
}
static bool follow_latch(Word a,unsigned id,float frame){
    struct SaPending *p=&power_state.attached;
    float at[3];
    if(!p->target.uid||!sa_point(a,p,at))return false;
    if(p->surface)return id==4141;
    /* Check the actual contact before approach weighting or floor clamping.
     * Sunbreak 4143 -> 4141: keep the short finisher at the visible blade,
     * even if the target resurfaces during its 18-frame windup. */
    if(F(a,0x10f0)-at[1]>SA_STICK_LIMIT){
        uint16_t yaw=H(a,0xfec);
        p->surface=true;
        float sn=sa_sin(yaw),cs=sa_sin(yaw+16384),slide=power_state.blade_slide;
        p->local[0]=F(a,64)+95.f*sn+slide*(.195f*cs+.946f*sn);
        p->local[1]=F(a,68)+89.f-slide*.257f;
        p->local[2]=F(a,72)+95.f*cs+slide*(.946f*cs-.195f*sn);
        power_state.floor_lift=0.f;
        power_state.hit[0].live=false;
        forge_log(1,"[rise-sa] latch surface joint=%u depth=%d node=%u",p->joint,(int)(F(a,0x10f0)-at[1]),id);
        return true;
    }
    Word mat=joint_matrix(p->target.ptr,p->joint);
    if(!mat)return false;
    uint16_t turn=H(p->target.uid,0x54)-power_state.monster_yaw;
    uint16_t yaw=joint_yaw(mat,power_state.hunter_yaw+turn);
    /* StickMoveToEm starts at the hunter in the monster's root frame.
     * Weight the limb's travel as well as the closing distance. Otherwise
     * a tail flick at F5 already applies the entire motion to the hunter. */
    float c=sa_sin(turn+16384),s=sa_sin(turn);
    const float *o=power_state.offset;
    Word m=p->target.ptr;
    float x=F(m,64)+o[0]*c+o[2]*s,z=F(m,72)+o[2]*c-o[0]*s;
    float t=id==4132&&frame<SA_STICK_APPROACH?frame/SA_STICK_APPROACH:1.f;
    t=t*t*(3.f-2.f*t);
    /* Calibrated point 38 units along the MOT145 blade. Move the
     * hunter back another 22 along the same axis over the approach.
     * This uncovers the hilt without moving the puncture on the limb. */
    c=sa_sin(yaw+16384);s=sa_sin(yaw);
    x=x*(1.f-t)+t*(at[0]-95.f*s);
    z=z*(1.f-t)+t*(at[2]-95.f*c);
    /* GU can move the monster root vertically by several metres
     * when a leap transfers motion out of the skeleton. Only the
     * actual limb should lift us from the starting height. */
    float y=o[1]*(1.f-t)+t*(at[1]-89.f);
    float ground=F(a,0x10f0);
    /* When the feet reach terrain, keep the same point on the limb.
     * Use more of the descending blade, without pitching the wrist or
     * snapping the hunter along the weapon on a sudden stomp. */
    float need=(ground-y)/.257f;
    /* A sweeping tail may drop 8 units per frame. At this pitch the
     * corresponding shift along the edge is about 31. Keep 10 units
     * clear of the end of the 170-unit blade. Ease back at stock speed. */
    if(need<22.f*t)need=22.f*t;
    if(need>122.f)need=122.f;
    float delta=need-power_state.blade_slide;
    float step=t>=1.f?30.f:10.f;
    float slide=power_state.blade_slide+(delta>step?step:delta< -10.f?-10.f:delta);
    power_state.blade_slide=slide;
    x-=slide*(.195f*c+.946f*s);
    z-=slide*(.946f*c-.195f*s);
    y+=slide*.257f;
    power_state.floor_lift=t>=1.f&&y<ground?ground-y:0.f;
    if(y<ground)y=ground;
    float root[3],root2=0;
    for(unsigned j=0;j<3;j++){
        float v=F(p->target.ptr,64+4*j),d=v-power_state.last_root[j];
        root[j]=d;root2+=d*d;
        power_state.last_root[j]=v;
    }
    float dx=x-F(a,64),dy=y-F(a,68),dz=z-F(a,72);
    /* GU keeps current and preceding group/number pairs together.
     * A second knockdown can restart 10:20 without changing its ID. */
    Word action=U(m,0x73e0);
    /* An action request can precede the new skeleton by one update.
     * Consume at most once, either immediately or on that next pose. */
    bool changed=(action&255)==10&&action!=power_state.last_action;
    bool flinch=changed||(power_state.flinch_wait&&action==power_state.last_action);
    power_state.flinch_wait=changed;
    bool second=power_state.flinch_step&&action==power_state.last_action;
    power_state.last_action=action;
    power_state.flinch_step=false;
    /* A long tail can sweep hundreds of units over several animation
     * frames between renders. Accept only continuous, aligned movement
     * with a stationary root, never a jump from rest or a reversal. */
    float *last=power_state.travel;
    float span=frame-combat.previous;
    if(span>3.f)span=3.f;
    float dist2=dx*dx+dy*dy+dz*dz;
    float prior=last[0]*last[0]+last[1]*last[1]+last[2]*last[2];
    float dot=dx*last[0]+dy*last[1]+dz*last[2];
    bool sweep=id==4133&&span>1.5f&&root2<3600.f&&!power_state.catching_up&&
               !flinch&&prior>40.f*40.f&&dot>0.f&&dot*dot>.5f*prior*dist2&&
               dist2<145.f*145.f*span*span;
    if(!latch_range(dx,dy,dz)&&!sweep){
        forge_log(1,"[rise-sa] latch limit joint=%u f=%u delta=%d,%d,%d root2=%u",
                  p->joint,(unsigned)frame,(int)dx,(int)dy,(int)dz,(unsigned)root2);
        /* At reduced render rates one update can span several frames.
         * Accept a fast root only if its translation accounts for the
         * excess. Neither the total limit nor the partial step grows. */
        bool moving=span>1.f&&root2<3600.f*span*span&&
                    latch_range(dx-root[0],dy-root[1],dz-root[2]);
        /* Wyvern take-off transfers height from the skeleton to the
         * root. A steady limb need not inherit the 550-unit Y jump.
         * Keep the normal one-step limb cap and reject planar warps. */
        bool lift=root[0]*root[0]+root[2]*root[2]<3600.f&&
                  root[1]>=200.f&&root[1]<=600.f&&dy*dy<10000.f;
        float d2=dx*dx+dy*dy+dz*dz,remain=.3f;
        /* Group 10 can change the head pose in place (10:7) or move
         * both the root and limb on knockdown (10:20). Only bridge
         * the transition itself, never a sustained warp. Each move
         * is under 200, and a large flinch gets one extra step only
         * if the same action continues and the gap is now under 320. */
        if(!power_state.catching_up&&flinch&&root2<400.f*400.f&&d2<480.f*480.f){
            power_state.flinch_wait=false;
            if(d2>=1.96f*SA_STICK_LIMIT*SA_STICK_LIMIT){
                remain=.6f;
                power_state.flinch_step=true;
            }
            forge_log(1,"[rise-sa] latch flinch joint=%u action=%u",p->joint,(action>>8)&255);
        }else if(second&&root2<60.f*60.f&&d2<320.f*320.f){
            remain=.4f;
        }else if(power_state.catching_up||!(root2<60.f*60.f||moving||lift)||
                 !(d2<1.96f*SA_STICK_LIMIT*SA_STICK_LIMIT))return false;
        /* On the vertical root hand-off the same limb has already
         * moved to its final coordinates. Do not leave the blade 30%
         * behind. Keep the one-use flag and the 280-unit gate. */
        if(lift&&!flinch&&!second)remain=0.f;
        x-=remain*dx;y-=remain*dy;z-=remain*dz;
        power_state.catching_up=true;
        forge_log(1,"[rise-sa] latch catch-up joint=%u",p->joint);
    }else power_state.catching_up=false;
    if(sweep&&dist2>=40000.f)
        forge_log(1,"[rise-sa] latch sweep joint=%u f=%u span100=%u",p->joint,(unsigned)frame,(unsigned)(span*100));
    last[0]=x-F(a,64);last[1]=y-F(a,68);last[2]=z-F(a,72);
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
