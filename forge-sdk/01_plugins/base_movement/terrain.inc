/* Visual correction only. These dimensions are those of the same GU
 * skeleton used in sole_lift. Never change the body root or the floor. */
typedef struct {float x,y,z;} LegVector;
static LegVector leg_add(LegVector a,LegVector b,float scale){
    return (LegVector){a.x+b.x*scale,a.y+b.y*scale,a.z+b.z*scale};
}
static float leg_dot(LegVector a,LegVector b){
    return a.x*b.x+a.y*b.y+a.z*b.z;
}
static LegVector leg_down(Vec q){
    float x=q.v[0],y=q.v[1],z=q.v[2],w=q.v[3];
    return (LegVector){2.f*(w*z-x*y),-vertical_axis(q),-2.f*(y*z+w*x)};
}
static Vec undo_turn(Vec q){
    return (Vec){{-q.v[0],-q.v[1],-q.v[2],q.v[3]}};
}
static Vec leg_turn(LegVector a,LegVector b){
    Vec q={{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x,1.f+leg_dot(a,b)}};
    float d=0;
    for(U i=0;i<4;i++)d+=q.v[i]*q.v[i];
    if(!(d>.2f&&d<4.1f))return (Vec){{0,0,0,1}};
    float scale=1.f/positive_root(d);
    for(U i=0;i<4;i++)q.v[i]*=scale;
    return q;
}
static void support_feet(U a,Row *rows,float weight,bool landing){
    if(!(weight>0.f)||B(a,0x2505)||B(a,0x1062)||B(a,0x2ed4))return;
    float x=R(a,0x1080),y=R(a,0x1084),z=R(a,0x1088);
    float n=x*x+y*y+z*z;
    if(!(n>.96f&&n<1.04f&&y>.72f&&(landing||y<.9997f)))return;
    U yaw=H(a,0xfec);
    float sn=heading_sin(yaw),cs=heading_sin(yaw+16384);
    float side=(x*cs-z*sn)/y,forward=(x*sn+z*cs)/y;
    Vec hip=rows[0].value,pos=rows[1].value;
    LegVector base={pos.v[0],pos.v[1],pos.v[2]};
    base=leg_add(base,leg_down(hip),18.6f);
    float hx=hip.v[0],hy=hip.v[1],hz=hip.v[2],hw=hip.v[3];
    LegVector right={1.f-2.f*(hy*hy+hz*hz),2.f*(hx*hy+hz*hw),2.f*(hx*hz-hy*hw)};
    for(U j=14;j<=17;j+=3){
        Vec thigh=compose(hip,rows[j].value),shin=compose(thigh,rows[j+1].value);
        LegVector u=leg_down(thigh),v=leg_down(shin);
        LegVector reach=leg_add(leg_add((LegVector){0},u,40.f),v,36.f);
        LegVector foot=leg_add(leg_add(base,right,j==14?10.f:-10.f),reach,1.f);
        float rise=-foot.x*side-foot.z*forward;
        /* Contact normals can change between animation and collision.
         * Reserve a little clearance for a planted uphill foot. The
         * native start holds key zero for several eased evaluations. */
        float clearance=0.f;
#ifndef MOBILE_ITEM_RENDERER
        if(!landing&&(gait.clip==&start||gait.clip==&run||gait.clip==&dash)){
            clearance=smooth((rise-5.f)/10.f)*smooth((.99f-y)/.06f);
            clearance*=gait.clip==&start?2.f+7.f*smooth((5.f-R(a,0x500))/5.f):2.f;
        }
        if(landing&&gait.turn_stride)
            clearance=4.f*smooth((8.f-gait.age)/5.f)*smooth((.995f-y)/.04f);
#endif
        float gap=9.5f+clearance+rise-foot.y;
        if(!(gap>0.f&&(rise>0.f||landing)&&reach.y< -16.f))continue;
        /* Ordinary gaits only compensate the slope itself. Landing
         * blends can briefly straighten the knee even on flat ground.
         * Never pull a swinging foot down or chase a cliff edge. */
        if(!landing&&gap>rise+clearance)gap=rise+clearance;
        if(gap>34.f)gap=34.f;
        if(gap> -reach.y-10.f)gap= -reach.y-10.f;
        reach.y+=gap*weight*smooth(gap/2.f);
        float d2=leg_dot(reach,reach);
        if(!(d2>400.f&&d2<5776.f))continue;
        float along=.5f+152.f/d2;
        float bend=1600.f-along*along*d2;
        if(!(bend>0.f))continue;
        /* Local +Z of the thigh is the forward knee pole. Preserve the
         * original bend plane, even as the hunter turns across a slope. */
        float tx=thigh.v[0],ty=thigh.v[1],tz=thigh.v[2],tw=thigh.v[3];
        LegVector pole={2.f*(tx*tz+tw*ty),2.f*(ty*tz-tw*tx),1.f-2.f*(tx*tx+ty*ty)};
        pole=leg_add(pole,reach,-leg_dot(pole,reach)/d2);
        float p2=leg_dot(pole,pole);
        if(!(p2>.08f))continue;
        LegVector knee=leg_add(leg_add((LegVector){0},reach,along),pole,positive_root(bend/p2));
        LegVector lower=leg_add(reach,knee,-1.f);
        Vec top=compose(leg_turn(u,leg_add((LegVector){0},knee,1.f/40.f)),thigh);
        Vec bottom=compose(leg_turn(v,leg_add((LegVector){0},lower,1.f/36.f)),shin);
        rows[j].value=compose(undo_turn(hip),top);
        rows[j+1].value=compose(undo_turn(top),bottom);
        rows[j+2].value=compose(undo_turn(bottom),compose(shin,rows[j+2].value));
    }
}
