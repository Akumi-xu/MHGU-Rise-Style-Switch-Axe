/* Called from the same synchronous carrier as wiredash. Never let GU's
 * temporary ground action zero the incoming flight or charge a second cost. */
/* Only the field's terrain callback may relinquish a short step. In
 * flight the next floor can be lower than the previous sample. Keep
 * falling without restarting a walk-off or erasing the current hit. */
bool sa_keep_terrain(Word a){
    if(!owns_ground(a))return false;
    unsigned n=combat.node->id;
    float gap=F(a,0x44)-F(a,0x10f0);
    if(attached_node(n)&&gap>1.f)return true;
    if(flight_id(n)&&wire.air_age<=240.f&&gap>1.f&&wire.gravity<0.f){
        /* GU can project the hunter onto the old face and zero all speeds
         * before it discovers the lower one. Integrate only the unspent Y
         * of this tick. Horizontal movement and the new floor remain GU's. */
        float step=F(a,0x1c);
        if(F(a,0x1024)==0.f&&step>0.f&&step<=6.f){
            float dy=wire.gravity*step;
            float y=wire.last_y+(wire.velocity[1]+.5f*dy)*step;
            if(wire.velocity[1]<=0.f&&y<F(a,0x44)){
                if(y<=F(a,0x10f0)+1.f){
                    land_stop(a);
                    return true;
                }
                F(a,0x44)=y;
            }
            for(unsigned j=0;j<3;j++)F(a,0x1010+4*j)=wire.velocity[j];
            F(a,0x1014)+=dy;
            F(a,0x1024)=wire.gravity;
        }
        forge_log(1,"[rise-sa] flight slope node=%u gap=%d left=%d vy100=%d",n,(int)gap,
                  (int)(F(a,0x44)-F(a,0x10f0)),(int)(F(a,0x1014)*100.f));
        return true;
    }
    if(!(gap>30.f&&gap<=120.f))return false;
    /* The horizontal root of a landing can cross another short lip in
     * its input window. Use the CB limit only on attack landings and
     * paid ground windups. Regular ledge departures still go to GU. */
    /* Sword-to-axe changes set the form on entry. A short step must not
     * return that same R to GU as a new axe-to-sword/reload request. */
    bool to_axe=n==4080||n==4442||(!combat.node->form&&rapid_node(n)&&!flight_id(n));
    bool silk=n==4218||n==4219||n==4221||n==4222||n==4227||n==4230||n==4238||
              n==4450||n==4451||n==4453||n==4454;
    if(!to_axe&&!silk){
        unsigned i=0;
        while(i<sizeof air_touch/sizeof *air_touch&&air_touch[i].land!=n)i++;
        if(i==sizeof air_touch/sizeof *air_touch)return false;
    }
    F(a,0x44)=F(a,0x10f0);
    F(a,0x1014)=0.f;
    BYTE(a,0x2505)=0;
    forge_log(1,"[rise-sa] ground step=%u node=%u",(unsigned)gap,n);
    return true;
}
static bool air_owner(Word a){
    return a&&base&&equip_next&&U(a,0x3328)<=1&&ground_ready(a);
}
static bool enter_air(Word a,unsigned node,unsigned preparation){
    if(!node||!air_owner(a))return false;
    unsigned current=H(a,0x2506);
    if(current!=4&&current!=16)return false;
    float vx=F(a,0x1010),vy=F(a,0x1014),vz=F(a,0x1018),gravity=F(a,0x1024);
    uint16_t yaw=H(a,0xfec);
    unsigned value=U(a,0x332c);
    if(current==4)invoke(0x2ab670,a,16,2,0);
    if(H(a,0x2506)!=16||H(a,0x250a)!=2)return false;
    if(!(BYTE(a,0x2749)&1))invoke(0x2a2560,a,1,0,0);
    if(!(BYTE(a,0x2749)&1))return false;
    combat.actor=0;
    reset_wire();
    face(a,yaw);
    U(a,0x332c)=value;
    play(a,node,0,10,false);
    if(!owns_ground(a)||combat.node->id!=node)return false;
    if(!ledge_source(node)){
        if(preparation)flight_vector(a,preparation);
        else{
            BYTE(a,0x2505)=2;
            BYTE(a,0x2ed3)=1;
            F(a,0x1010)=vx;F(a,0x1014)=vy;F(a,0x1018)=vz;
            F(a,0x1024)=gravity<0.f?gravity:-1.5f;
            remember_flight(a);
        }
    }
    forge_log(1,"[rise-sa] air node=%u h=%d v=%d,%d,%d g=%d yaw=%u",node,
              (int)(F(a,0x44)-F(a,0x10f0)),(int)(100*F(a,0x1010)),(int)(100*F(a,0x1014)),
              (int)(100*F(a,0x1018)),(int)(1000*F(a,0x1024)),yaw);
    return true;
}
static unsigned air_draw(const RiseContext *ctx,unsigned action){
    Word a=ctx->actor;
    if(!air_owner(a)||BYTE(a,0x2505)!=2||H(a,0x2506)!=16)return 0;
    return enter_air(a,draw_target(action,gauge(a)),
                     action==SA_HANG_X?678:action==SA_HANG_R?679:0);
}
static bool ledge_action(unsigned n){return n==0||n==1||n==14;}
/* Even a released X at F3 is retained in GU's native jump command
 * buffer. Own that fallback only on the three supported ledge actions. */
bool sa_draw_owned(Word a){
    if(H(a,0x2506)!=4||(BYTE(a,0x2749)&1)||BYTE(a,0x2505)!=2)return false;
    return ledge_action(H(a,0x250a))&&air_owner(a);
}
bool sa_ledge(const RiseContext *ctx,unsigned held,unsigned pressed){
    Word a=ctx->actor;
    if(!air_owner(a)||H(a,0x2506)!=4||BYTE(a,0x2505)!=2)return false;
    unsigned n=H(a,0x250a);
    if(!ledge_action(n))return false;
    if(!(BYTE(a,0x2749)&1)){
        if(held&(ZL|L))return false;
        /* A held sprint R is never a weapon draw. */
        bool r=(pressed&(ZR|R))!=0;
        if(!r&&!(pressed&X))return false;
        if(sa_draw_gate(n==1?165:n==14?470:466,r,F(a,0x500))!=2)return false;
        unsigned node=draw_target(r?SA_DRAW_R:SA_DRAW_X,gauge(a));
        if(node!=4185&&H(a,0x1410)>=50)face(a,intent(a,0,false).yaw);
        return enter_air(a,node,0);
    }
    bool sword=U(a,0x3328);
    unsigned node=sword?(n==1?4148:4193):(n==1?529:553);
    if(!enter_air(a,node,0))return false;
    unsigned key=command(held,pressed);
    if(key){
        buffer(a,intent(a,key,true),0.f);
        dispatch_gate(a,0.f);
    }
    return true;
}

