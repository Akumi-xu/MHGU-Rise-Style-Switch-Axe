/* Visual-only support on the local 19-joint GU hunter. Reuse the shared
   two-bone solver in its standalone mode, without the other mod's gait. */
typedef Word U;
typedef struct { float v[4]; } Vec;
typedef struct { Word type,flags[3]; Vec value; Word tail; } Row;
static float smooth(float x){return x<0?0:x>1?1:x*x*(3.f-2.f*x);}
static float positive_root(float x){
    float y;
    __asm__("vsqrt.f32 %0, %1":"=t"(y):"t"(x));
    return y;
}
static float vertical_axis(Vec q){return 1.f-2.f*(q.v[0]*q.v[0]+q.v[2]*q.v[2]);}
static Vec compose(Vec a,Vec b){
    Vec q;
    for(unsigned i=0;i<3;i++){
        unsigned j=(i+1)%3,k=(i+2)%3;
        q.v[i]=a.v[3]*b.v[i]+a.v[i]*b.v[3]+a.v[j]*b.v[k]-a.v[k]*b.v[j];
    }
    q.v[3]=a.v[3]*b.v[3]-a.v[0]*b.v[0]-a.v[1]*b.v[1]-a.v[2]*b.v[2];
    return q;
}
#define B(a,o) BYTE(a,o)
#define R(a,o) F(a,o)
#define heading_sin sa_sin
#define MOBILE_ITEM_RENDERER
#include "../base_movement/terrain.inc"
#undef MOBILE_ITEM_RENDERER
#undef heading_sin
#undef R


static Call sa_pose_a,sa_pose_b;
static unsigned slope_motion(Word a){
    if(!a||a!=grip_owner||!sample_walk||!sa_pose_b||BYTE(a,0x2505)||
       BYTE(a,0x31e0)||BYTE(a,0x1062)||BYTE(a,0x2ed4))return 0;
    float ny=F(a,0x1084);
    if(!(ny>.72f&&ny<.9997f)||!ground_ready(a))return 0;
    unsigned g=H(a,0x2506),n=H(a,0x250a),m=H(a,0x4b4);
    /* Native standing draw and put-away flip DRAWN before the pose is
     * finished. Keep support through the last sample handed to idle. */
    if(g==1){
        unsigned prev=H(a,0x2508)==1?H(a,0x250c):0;
        if((n==1||(!n&&prev==1))&&m==0x502)return 1282;
        if((n==2||(!n&&prev==2))&&m==0x503)return 1283;
        if((n==161||(!n&&prev==161))&&m==0x5f0)return 1520;
        if(!n&&m==0x501&&prev==1&&(BYTE(a,0x2749)&1))return 1281;
    }
    if(!(BYTE(a,0x2749)&1)){
        bool gait=g==2&&((n==1||n==2||n==5||n==12||n==22)&&(m==3||m==4||m==29));
        bool stop=g==2&&n==3&&(m==30||m==31);
        bool dash=g==2&&((n==13&&m==38)||(n==21&&m==80));
        bool roll=g==1&&n==6&&m==28;
        return gait||stop||dash||roll||(g==1&&!n&&(m==1||m==63||m==65))?1000+m:0;
    }
    if(g==1&&!n){
        /* GU changes group on the last stop sample. Losing support here
         * also poisons the entire blend into idle on steep slopes. */
        unsigned idle=idle_grip(a);
        if(idle)return idle;
        if(H(a,0x2508)==16&&((m==0x500+motions[120].slot&&U(a,0x3328)==1)||
            (m==0x500+motions[121].slot&&!U(a,0x3328))))return m-0x500==motions[120].slot?120:121;
        if(m<0x505||m>0x507||(H(a,0x2508)!=2&&H(a,0x2508)!=16))return 0;
        unsigned stop=U(a,0x3328)?24:8;
        return U(combat.bank,8+4*(m-0x500))==U(combat.bank,8+4*motions[stop].slot)?stop:0;
    }
    if(!owns_ground(a))return 0;
    unsigned id=combat.node->id,mid=combat.node->mid;
    return evade_walk(id)||escape_by_id(id)||moving_landing(id)||mid==8||mid==24||mid==120||mid==121||
        (mid>=77&&mid<=79)||(mid>=86&&mid<=88)?mid:0;
}
static bool sa_pose_site(Word site,Word first,Word second){
    return (U(site,0)==first&&U(site,4)==second)||
        (U(site,0)==0xe51ff004&&U(site,4)&&!(U(site,4)&3));
}
/* At the bend limit a nearly horizontal leg cannot rise any farther
 * by flexion alone. Swing the whole leg towards the surface normal
 * without changing knee bend, foot orientation or the pelvis track. */
static void slope_clearance(Word a,Row *rows,float weight){
    float sn=sa_sin(H(a,0xfec)),cs=sa_sin(H(a,0xfec)+16384);
    float x=F(a,0x1080),z=F(a,0x1088);
    LegVector normal={x*cs-z*sn,F(a,0x1084),x*sn+z*cs};
    float mag=leg_dot(normal,normal);
    if(!(mag>.96f&&mag<1.04f))return;
    normal=leg_add((LegVector){0},normal,1.f/positive_root(mag));
    Vec hip=rows[0].value,pos=rows[1].value;
    LegVector origin=leg_add((LegVector){pos.v[0],pos.v[1],pos.v[2]},leg_down(hip),18.6f);
    float hx=hip.v[0],hy=hip.v[1],hz=hip.v[2],hw=hip.v[3];
    LegVector right={1.f-2.f*(hy*hy+hz*hz),2.f*(hx*hy+hz*hw),2.f*(hx*hz-hy*hw)};
    for(unsigned i=14;i<=17;i+=3){
        Vec thigh=compose(hip,rows[i].value),shin=compose(thigh,rows[i+1].value);
        LegVector socket=leg_add(origin,right,i==14?10.f:-10.f);
        LegVector reach=leg_add(leg_add((LegVector){0},leg_down(thigh),40.f),leg_down(shin),36.f);
        float len=positive_root(leg_dot(reach,reach));
        if(!(len>20.f&&len<77.f))continue;
        LegVector u=leg_add((LegVector){0},reach,1.f/len);
        float gap=8.f*normal.y-leg_dot(leg_add(socket,reach,1),normal);
        if(!(gap>0))continue;
        float dot=leg_dot(u,normal);
        float turn=gap/(len*(1.05f-dot*dot));
        LegVector v=leg_add(u,normal,weight*(turn>.24f?.24f:turn)*smooth(gap/2.f));
        v=leg_add((LegVector){0},v,1.f/positive_root(leg_dot(v,v)));
        Vec tilt=leg_turn(u,v);
        rows[i].value=compose(undo_turn(hip),compose(tilt,thigh));
        rows[i+2].value=compose(undo_turn(compose(tilt,shin)),compose(shin,rows[i+2].value));
    }
}
static Word slope_pose(Call native,Word a,Word b,Word c,Word d){
    unsigned mid=slope_motion(a);
    if(!mid||U(a,0x490)!=19||!U(a,0x5e0))return native(a,b,c,d);
    unsigned m=H(a,0x4b4);
    if(m>=0x600)return native(a,b,c,d);
    Word res=U(a,0xf04+4*(m>>8)),bank=res?U(res,0x64):0;
    Word hdr=bank&&H(bank,6)>(m&255)?U(bank,8+4*(m&255)):0;
    if(!hdr||!U(hdr,0))return native(a,b,c,d);
    Word table=U(hdr,0),count=U(hdr,4);
    if(count<20||count>64)return native(a,b,c,d);
    float f=F(a,0x514);
    if(!(f>=0&&f<U(hdr,8)))return native(a,b,c,d);
    float weight=smooth((.9997f-F(a,0x1084))/.008f);
    bool roll=mid==10||mid==25||mid==1028;
    if(roll)weight*=1.f-smooth((f-7.f)/5.f)+smooth((f-29.f)/9.f);
    if(!(weight>0))return native(a,b,c,d);
    Word cache=U(a,0x5e0);
    struct WalkCursor *ptr[6]={0},saved[6];
    unsigned found=0;
    for(unsigned j=0;j<19;j++){
        struct WalkCursor *p=(struct WalkCursor *)(uintptr_t)(cache+j*0x34);
        if(p->row<table||p->row>=table+count*36||(p->row-table)%36)continue;
        unsigned k=B(p->row,3)-14;
        if(k>=6||B(p->row,1))continue;
        if(ptr[k])return native(a,b,c,d);
        ptr[k]=p;found++;
    }
    if(found!=6)return native(a,b,c,d);
    Row rows[20]={0};
    static const uint8_t tracks[]={0,1,14,15,16,17,18,19};
    for(unsigned j=0;j<sizeof tracks;j++){
        unsigned i=tracks[j];
        Word row=i<2?0:ptr[i-14]->row;
        if(i<2)for(unsigned k=0;k<count;k++){
            Word q=table+k*36;
            if((U(q,0)>>8)==i){row=q;break;}
        }
        if(!row)return native(a,b,c,d);
        struct WalkValue v=walk_at(row,f);
        float norm=0;
        for(unsigned k=0;k<4;k++){
            if(!(v.axis[k]>-250.f&&v.axis[k]<250.f))return native(a,b,c,d);
            norm+=v.axis[k]*v.axis[k];
        }
        if(i!=1&&!(norm>.9f&&norm<1.1f))return native(a,b,c,d);
        rows[i].value=(Vec){{v.axis[0],v.axis[1],v.axis[2],v.axis[3]}};
        rows[i].type=i==1?1:2;
    }
    /* GU blends the last stride and the new roll after sampling these
       rows. This straightens the support knee most around F5-8. Add
       clearance in the solver only. The pelvis cursor is never replaced. */
    if(roll)rows[1].value.v[1]-=8.f*(1.f-smooth((f-7.f)/5.f))*weight;
    float extra=0;
    if(mid==8||mid==24||mid==1030||mid==1080){
        extra=mid==8&&H(a,0x2506)==2?14.f:mid==1080?12.f:5.f;
        extra*=(1.f-smooth((f-14.f)/6.f))*weight;
        rows[1].value.v[1]-=extra;
    }
    support_feet(a,rows,weight,true);
    /* On a steep cross-slope the uphill ankle can still intersect the
     * ground after the shared solver reaches its 34-unit cap. Carry only
     * the residual error from the true pelvis. Limit the second pass to
     * half of the normal correction range on the steepest slopes. */
    if((mid==1080||mid==24||mid==17||mid>=1281)&&F(a,0x1084)<.88f){
        rows[1].value.v[1]+=extra;
        float steep=weight*smooth((.88f-F(a,0x1084))/.08f);
        support_feet(a,rows,.5f*steep,true);
        slope_clearance(a,rows,steep);
    }
    for(unsigned i=0;i<6;i++){
        saved[i]=*ptr[i];
        ptr[i]->row=(Word)(uintptr_t)&rows[14+i];
    }
    Word result=native(a,b,c,d);
    for(unsigned i=0;i<6;i++)*ptr[i]=saved[i];
    return result;
}
static Word slope_a(Word a,Word b,Word c,Word d){return slope_pose(sa_pose_a,a,b,c,d);}
static Word slope_b(Word a,Word b,Word c,Word d){return slope_pose(sa_pose_b,a,b,c,d);}
static void install_sa_slope(void){
    Word one=base+0x955c84,two=base+0x956aa0;
    if(sa_pose_a||!sample_walk||!sa_pose_site(one,0xe92d4ff0,0xe28db01c)||!sa_pose_site(two,0xe92d4ff0,0xe28db01c))return;
    forge_hook_create((void*)one,(void*)slope_a,(void**)&sa_pose_a);
    if(sa_pose_a)forge_hook_create((void*)two,(void*)slope_b,(void**)&sa_pose_b);
}

#undef B
