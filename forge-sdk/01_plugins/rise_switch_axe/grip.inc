/* PLW describes the weapon root under a wrist. The WPG animation in
 * mechanics.inc starts one level below this transform. */
struct GripClip { uint16_t offset,count; };
struct GripPose { float v[7]; Word joint; }; /* centimetres, XYZW */
#include "sa_grip.h"
static Call placement_next;
static Word grip_owner;
static unsigned idle_slot;
/* Native idle still owns controls, stamina and locomotion. Keep the hand
 * only while the displayed loop is the one we substituted on this hunter. */
static unsigned idle_grip(Word a){
    if(a!=grip_owner||!idle_slot||H(a,0x4b4)!=0x500+idle_slot||!(BYTE(a,0x2749)&1))return 0;
    unsigned mid=U(a,0x3328)?17:1;
    Word res=U(a,0xf18);
    if(!combat.bank||!res||U(res,0x64)!=combat.bank)return 0;
    return U(combat.bank,8+4*idle_slot)==U(combat.bank,8+4*motions[mid].slot)?mid:0;
}
static struct {
    Word actor,model,previous,joint,kind,cache,local[8];
    struct GripPose last,from;
    unsigned mid,slot;
    float frame;
} grip;

/* GU changes the action before replacing the displayed motion. Keep
 * the outgoing hand and mechanism only while that exact clip is still
 * visible. Control and hit ownership end immediately. */
static bool grip_motion(Word a){
    if(owns_ground(a))return true;
    if(!a||a!=grip.actor||grip.model!=U(a,0x23a0)||!combat.node||
       combat.node->mid!=grip.mid||H(a,0x4b4)!=grip.slot||!(BYTE(a,0x2749)&1))return false;
    unsigned action=H(a,0x250a);
    switch(H(a,0x2506)){
    case 1:return !action||action==2||action==3||action==161; /* idle or sheathe */
    case 2:return !action; /* walk */
    case 4:return !action||action==1||action==14; /* ledge */
    default:return false;
    }
}

static float grip_sqrt(float v){
    float x;
    __asm__("vsqrt.f32 %0, %1" : "=t"(x) : "t"(v));
    return x;
}
static void grip_mix(struct GripPose *a,const struct GripPose *b,float t){
    float dot=0.f,n=0.f;
    for(unsigned i=3;i<7;i++)dot+=a->v[i]*b->v[i];
    for(unsigned i=0;i<7;i++){
        float y=i>=3&&dot<0.f?-b->v[i]:b->v[i];
        a->v[i]+=t*(y-a->v[i]);
        if(i>=3)n+=a->v[i]*a->v[i];
    }
    float inv=1.f/grip_sqrt(n);
    for(unsigned i=3;i<7;i++)a->v[i]*=inv;
}
static bool grip_at(unsigned mid,float f,struct GripPose *out){
    if(mid>=sizeof grip_clips/sizeof *grip_clips)return false;
    const struct GripClip *clip=grip_clips+mid;
    if(!clip->count||!(f>=0.f))return false;
    if(f>clip->count-1.f)f=clip->count-1.f;
    unsigned i=(unsigned)f;
    const uint16_t *p=grip_index+clip->offset+i;
    *out=grip_poses[*p];
    if(!out->joint)return false;
    /* Two hands have unrelated coordinate systems. Switch at the hold key
     * itself, where the authored wrists already meet in world space. */
    if(f>i&&i+1<clip->count&&p[0]!=p[1]&&grip_poses[p[1]].joint==out->joint)
        grip_mix(out,grip_poses+p[1],f-i);
    return true;
}

/* On a branching cut the incoming clip may start on the opposite wrist.
 * Re-express the last rendered weapon basis in that wrist once. Never mix
 * two local poses from different parents, or store a palette pointer. */
static bool rebase_grip(Word a,Word model,Word joint,struct GripPose *out){
    Call get=(Call)(uintptr_t)U(U(a,0),0xd0);
    Word wrist=get(a,joint,0,0);
    if(!wrist)return false;
    float m[3][3];
    for(unsigned i=0;i<3;i++){
        float len=0.f,x=0.f;
        for(unsigned k=0;k<3;k++){
            float w=F(wrist,16*i+4*k);
            len+=w*w;
            x+=w*(F(model,0xe0+4*k)-F(wrist,48+4*k));
        }
        if(!(len>.0001f))return false;
        out->v[i]=x/len;
        for(unsigned j=0;j<3;j++){
            float dot=0.f,n=0.f;
            for(unsigned k=0;k<3;k++){
                float axis=F(model,0xb0+16*j+4*k);
                n+=axis*axis;
                dot+=axis*F(wrist,16*i+4*k);
            }
            if(!(n>.0001f))return false;
            m[i][j]=dot/grip_sqrt(len*n);
        }
    }
    float trace=m[0][0]+m[1][1]+m[2][2];
    unsigned i=3;
    float best=1.f+trace;
    for(unsigned j=0;j<3;j++){
        float w=1.f+2.f*m[j][j]-trace;
        if(w>best){i=j;best=w;}
    }
    if(!(best>.001f))return false;
    float *q=out->v+3;
    q[i]=.5f*grip_sqrt(best);
    float s=.25f/q[i];
    if(i==3){
        for(unsigned j=0;j<3;j++)q[j]=(m[(j+2)%3][(j+1)%3]-m[(j+1)%3][(j+2)%3])*s;
    }else{
        unsigned j=(i+1)%3,k=(i+2)%3;
        q[j]=(m[j][i]+m[i][j])*s;
        q[k]=(m[k][i]+m[i][k])*s;
        q[3]=(m[k][j]-m[j][k])*s;
    }
    out->joint=joint;
    return true;
}
static void grip_attach(Word model,Word actor,Word joint){
    Call attach=(Call)(uintptr_t)U(U(model,0),0x48);
    attach(model,actor,joint,0);
}
/* Ask both GU equipment passes for sheathed idle. Event 2 supplies the
 * back parent and folded scale while motion 65 selects the closed rig.
 * Restore the actual hunter inputs before leaving each synchronous call. */
static Word folded_query(Call next,Word model,Word a,Word c,Word d){
    uint16_t clip=H(a,0x4b4);
    Word frame=U(a,0x500),mask=U(a,0x14dc),event=U(a,0x14ec);
    H(a,0x4b4)=65;
    F(a,0x500)=0.f;
    U(a,0x14dc)=1;
    U(a,0x14ec)=2;
    Word result=next(model,a,c,d);
    U(a,0x14ec)=event;
    U(a,0x14dc)=mask;
    U(a,0x500)=frame;
    H(a,0x4b4)=clip;
    return result;
}
/* The stock attack starter exists for one render before take_over.
 * Do not jump out to the GU wrist offset and back on that single frame. */
static bool idle_starter(Word a){
    if((grip.mid!=1&&grip.mid!=17)||!(BYTE(a,0x2749)&1)||
       H(a,0x2506)!=16||F(a,0x500)>=1.f)return false;
    switch(H(a,0x4b4)){
    case 1381:case 1382:case 1383:case 1384:case 1394:case 1397:
    case 1400:case 1402:case 1409:case 1420:case 1421:return true;
    default:return false;
    }
}
static Word placement(Word model,Word a,Word c,Word d){
    /* GU's role number varies by weapon. Match the live main object and
     * owner in both directions, including the first call after a cancel. */
    if(!a||(a!=combat.actor&&a!=grip.actor&&a!=grip_owner)||!model||model!=U(a,0x23a0)||U(model,0x30)!=a)
        return placement_next(model,a,c,d);
    bool same=a==grip.actor&&model==grip.model;
    /* The native sword draw selects the left wrist one update before
     * the imported motion begins. Retain the actual back transform here
     * and on the sheathed samples of the alternate axe draw. */
    bool owned=owns_ground(a);
    bool sword=a==grip_owner&&H(a,0x2506)==16&&H(a,0x250a)==40&&
               H(a,0x4b4)==1422&&F(a,0x500)<1.f;
    bool back=(sword||(owned&&combat.node->mid==319&&F(a,0x500)<2.f))&&
              U(model,0x13cc)==1;
    bool folded=(sa_back_motion(a)||hit_folded(a));
    unsigned idle=hit_grip(a);
    if(!idle)idle=idle_grip(a);
    if(!idle&&same&&!owned&&idle_starter(a))idle=grip.mid;
    if(!same&&!owned&&!back&&!folded&&!idle)return placement_next(model,a,c,d);
    struct GripPose pose;
    float f=F(a,0x500);
    unsigned mid=back?0:idle?idle:grip_motion(a)?combat.node->mid:0;
    bool active=back||(mid&&grip_at(mid,f,&pose));
    if(back){
        pose.joint=1;
        for(unsigned i=0;i<3;i++)pose.v[i]=F(model,0x40+4*i);
        for(unsigned i=0;i<4;i++)pose.v[3+i]=F(model,0x50+4*i);
    }
    if(same){
        Word current=U(model,0x13cc);
        for(unsigned i=0;i<8;i++)U(model,0x40+4*i)=grip.local[i];
        U(model,0x13c8)=grip.previous;
        U(model,0x13cc)=grip.joint;
        U(model,0x13d4)=grip.kind;
        U(model,0x1408)=grip.cache;
        if(!active&&current!=grip.joint&&grip.joint<255)grip_attach(model,a,grip.joint);
    }
    if(!active){
        grip.actor=grip.model=0;
        if(folded)return folded_query(placement_next,model,a,c,d);
        return placement_next(model,a,c,d);
    }
    float w=F(a,0x510);
    if(!same){
        grip.from.joint=0;
        /* A wire/ledge draw has no intervening ground draw pose. Start
         * in the actual back transform, expressed in the incoming hand. */
        if((mid==319||mid==137||mid==140||mid==129)&&U(model,0x13cc)==1&&w>0.f)
            rebase_grip(a,model,pose.joint,&grip.from);
    }
    else if(grip.mid!=mid||f<grip.frame){
        grip.from=grip.last;
        if(grip.last.joint!=pose.joint&&w>0.f&&!rebase_grip(a,model,pose.joint,&grip.from))
            grip.from.joint=0;
    }
    /* Compressed Finishing Discharge has a discontinuity between the
     * two authored sockets at F48. Keep the new parent and ease out the
     * previous world pose before the attack, including on a held frame. */
    if(same&&mid==151&&grip.mid==mid&&f>=48.f&&f<51.f){
        if(grip.last.joint==12&&pose.joint==8){
            grip.from.joint=0;
            rebase_grip(a,model,pose.joint,&grip.from);
        }
        w=(51.f-f)*.2f;
    }
    if(grip.from.joint==pose.joint&&w>0.f&&w<=1.f)grip_mix(&pose,&grip.from,w);
    else grip.from.joint=0;
    Word result=placement_next(model,a,c,d);
    grip.actor=a;grip.model=model;grip.mid=mid;grip.frame=f;grip.last=pose;
    grip.slot=H(a,0x4b4);
    grip.previous=U(model,0x13c8);grip.joint=U(model,0x13cc);
    grip.kind=U(model,0x13d4);grip.cache=U(model,0x1408);
    for(unsigned i=0;i<8;i++)grip.local[i]=U(model,0x40+4*i);
    /* Preserve the equipment's own scale and the WPG mechanical tracks. */
    for(unsigned i=0;i<3;i++)F(model,0x40+4*i)=pose.v[i];
    for(unsigned i=0;i<4;i++)F(model,0x50+4*i)=pose.v[3+i];
    U(model,0x13c8)=grip.joint;U(model,0x13cc)=pose.joint;
    U(model,0x13d4)=1;U(model,0x1408)=0;
    grip_attach(model,a,pose.joint);
    return result;
}
