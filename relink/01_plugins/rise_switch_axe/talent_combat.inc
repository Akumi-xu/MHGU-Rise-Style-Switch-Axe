/* Sunbreak 014, PlayerFsm2ActionMotionSpdSkillFastTransformForSlashAxe.
 * A motion may also serve unrelated nodes. Match the authored state. */
static bool rapid_node(unsigned n){
    switch(n){
    case 299:case 4043:case 4044:case 4045:case 4046:case 4048:case 4055:case 4087:
    case 4109:case 4110:case 4112:case 4113:case 4114:case 4115:case 4122:case 4124:
    case 4130:case 4166:case 4170:case 4178:case 4179:case 4180:case 4181:case 4184:
    case 4206:case 4210:case 4225:case 4226:case 4326:case 4327:case 4410:case 4412:
    case 4437:case 4438:case 4439:case 4441:return true;
    default:return false;
    }
}
static unsigned talent(unsigned id){return sa_level(combat.options,id);}
static unsigned duration_ticks(unsigned normal){
    static const unsigned tenth[]={10,13,16,20};
    return normal*tenth[talent(SA_PROLONG)]/10;
}
static struct {
    Word owner,random;
    unsigned wind_hits;
    bool wind,rolled;
    float idle;
} perks;
static void start_wind(void){
    if(talent(SA_WIND)){
        perks.wind=true;
        perks.idle=0;
        forge_log(1,"[rise-sa] Wind Mantle Lv%u hits=%u",talent(SA_WIND),perks.wind_hits);
    }
}
static void wind_hit(void){
    if(!perks.wind)return;
    if(perks.wind_hits<20)++perks.wind_hits;
    perks.idle=0;
}
static void wind_tick(Word a,float step){
    if(!(BYTE(a,0x2749)&1)||!talent(SA_WIND)){
        perks.wind=false;
        perks.wind_hits=0;
    }else if(perks.wind&&(perks.idle+=step)>=900.f)perks.wind_hits=0;
}
float sa_wind_speed(Word a){
    static const float rate[][3]={{1,1,1},{1.05f,1.1f,1.2f},{1.07f,1.15f,1.3f},{1.1f,1.2f,1.4f}};
    if(!perks.wind||perks.owner!=a||!(BYTE(a,0x2749)&1))return 1.f;
    return rate[talent(SA_WIND)][(perks.wind_hits>=10)+(perks.wind_hits>=20)];
}
static void hone(Word a){
    unsigned lv=talent(SA_BLADESCALE);
    if(!lv||perks.rolled||a!=perks.owner)return;
    perks.rolled=true;
    perks.random=1664525u*perks.random+1013904223u;
    if((perks.random>>30)>lv)return;
    unsigned have=U(a,0x2774),cap=U(a,0x2778);
    if(have>=cap||cap>1024)return;
    unsigned add=cap-have<10?cap-have:10;
    invoke(0x2ad288,a,add,0,0);
    forge_log(1,"[rise-sa] Bladescale %u -> %u",have,U(a,0x2774));
}
/* GU checks invulnerability before a damage packet exists. Only the two
 * actual contact branches keep the attack in r5. Never change GU's verdict. */
static Word (*native_invulnerable)(Word);
static Word __attribute__((used,noinline)) sa_inv_check(Word a,Word attack,Word link){
    Word result=native_invulnerable(a);
    if(result&&a==perks.owner&&a&&attack&&(link==base+0x16b3d8||link==base+0x16b574)&&
       H(a,0x2506)==1&&H(a,0x250a)==6&&F(a,0x2b40)>0.f&&!(BYTE(a,0x274a)&1)&&
       (BYTE(attack,0x10)==1||BYTE(attack,0x6e)==1))hone(a);
    return result;
}
static void __attribute__((naked)) sa_inv_hook(void){
    __asm__ volatile("mov r1,r5\nmov r2,lr\nb sa_inv_check");
}
static unsigned gauge_delta(unsigned id,unsigned gain){
    return gain==5&&rapid_node(id)&&talent(SA_PHIAL_BOOST)?10:gain;
}
