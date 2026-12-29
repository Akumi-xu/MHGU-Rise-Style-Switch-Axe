/* GU pl_wp08 MSS 0x165: 0/1 short efforts, 2/3 accents. Keep
 * silence in the roll. IDs are resolved on the hunter's own voice bank. */
static struct {
    unsigned seed;
    float gap,repeat[4];
    bool consumed;
} effort;

static void effort_tick(float step){
    if(!(step>0.f))return;
    if(effort.gap>0.f)effort.gap-=step;
    for(unsigned i=0;i<4;i++)if(effort.repeat[i]>0.f)effort.repeat[i]-=step;
}
static void effort_play(Word a,unsigned mid,unsigned at,unsigned first,unsigned second){
    if(effort.gap>0.f||(int16_t)FIELD(uint16_t,a,0x13d6)<=0)return;
    Word bank=FIELD(Word,a,0x1290),manager=FIELD(Word,base,0x1896f5c);
    if(!manager||!bank||FIELD(Word,bank,0)!=base+0x1794210||
       (FIELD(uint8_t,bank,0x50)&0x51)!=1)return;
    if(!effort.seed)effort.seed=a^bank^mid;
    effort.seed=1664525u*effort.seed+1013904223u;
    unsigned roll=effort.seed>>29;
    if(roll>=first+second)return;
    unsigned id=(at?0u:2u)+(roll>=first);
    /* Skip rather than forcing an alternating sequence. */
    if(effort.repeat[id]>0.f||id>=FIELD(Word,bank,0x68))return;
    typedef void (*Speak)(Word,unsigned,Word,unsigned,Word,Word,int);
    ((Speak)(uintptr_t)(base+0x4eea18))(manager,FIELD(uint8_t,a,0x111a)?13:12,bank,id,a,a,-1);
    effort.gap=at?78.f:96.f;
    effort.repeat[id]=at?240.f:300.f;
    forge_log(1,"[rise-sa] hunter mot=%u cue=%u voice=%u",mid,at,id);
}
static void effort_motion(Word a,unsigned mid,float before,float now){
    if(effort.consumed)return;
    unsigned frame,one=2,two=2;
    bool accent=false;
    switch(mid){
    case 101:frame=48;one=3;break;
    case 102:case 124:frame=36;one=two=1;break;
    case 103:frame=23;break;
    case 104:frame=24;break;
    case 111:frame=32;one=3;break;
    case 112:frame=30;one=1;break;
    case 113:frame=12;two=1;break;
    case 114:frame=60;break;
    case 115:frame=92;one=1;two=4;break;
    case 116:frame=68;break;
    case 122:frame=66;break;
    case 152:frame=76;break;
    case 153:frame=54;break;
    case 176:frame=50;break;
    case 180:frame=25;break;
    case 157:case 166:frame=132;accent=true;break;
    case 168:frame=40;accent=true;break;
    case 175:frame=65;accent=true;break;
    case 185:frame=8;accent=true;break;
    case 151:frame=56;accent=true;break;
    default:return;
    }
    if(before<frame&&now>=frame){
        effort.consumed=true;
        effort_play(a,mid,accent?0:frame,accent?5:one,accent?3:two);
    }
}
