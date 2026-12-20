"""Exercise the compiled skill rules and GU hit scopes against synthetic actors."""
from pathlib import Path
import sys
from test_power import probe
DRIVER=r"""
#include "rise.h"
#include "ground.inc"
void forge_log(int lv,const char *text,...){}
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
#define CLOSE(a,b) ((a)-(b)<.0001f&&(b)-(a)<.0001f)
typedef Word (*HunterHitPacket)(Word,Word,Word,Word,Word,Word);
static RiseContext ctx;
static RiseWeapon w={.kind=8},*active=&w;
enum {EQUIP_RECORD=0x13c4};
static bool combat_active(Word a){return a==ctx.actor;}
static Word redirection_hit_packet(HunterHitPacket fn,Word m,Word atk,Word a,Word d,Word e,Word f){
    return fn(m,atk,a,d,e,f);
}
#include "mail_packet.inc"
static Word packet(Word m,Word atk,Word a,Word d,Word e,Word f){
    Word eq=U(a,EQUIP_RECORD);
    EXPECT(H(eq,0x34a)==(ctx.page?450:350));
    for(unsigned i=0;i<5;i++)EXPECT((int16_t)H(eq,0x34c+i*2)==(int)i-(ctx.page?50:0));
    return 0;
}
static Word dummy(Word a){return 1;}
unsigned test(unsigned unused){
    Word a=0x40000,e=0x50000;
    for(unsigned n=0;n<1024;n++){
        unsigned f=(n<<16)|0xacf7;
        unsigned total=0;
        for(unsigned i=0;i<5;i++){
            total+=((n>>(2*i))&3)!=0;
            EXPECT((sa_change(f,i,0)&65535)==0xacf7);
        }
        EXPECT(sa_valid(f)==(total<=3&&!(n&8)));
    }
    EXPECT(!rapid_node(4041)&&!rapid_node(4080)&&rapid_node(4044)&&rapid_node(4109));
    combat.options=775u<<16;
    EXPECT(duration_ticks(2700)==5400&&duration_ticks(3600)==7200);
    EXPECT(gauge_delta(4109,5)==10&&gauge_delta(4080,5)==5);
    U(a,EQUIP_RECORD)=e;
    H(e,0x320)=200;H(e,0x34a)=450;
    for(unsigned i=0;i<5;i++)H(e,0x34c+2*i)=i;
    ctx.actor=a;ctx.options=combat.options;
    for(unsigned j=0;j<2;j++){
        ctx.page=combat.page=j;
        EXPECT(CLOSE(sa_factor(a,true),(j?1.2f:1.41f)));
        EXPECT(!mail_packet(packet,1,1,a,0,0,0));
        EXPECT(H(e,0x34a)==450);
        for(unsigned i=0;i<5;i++)EXPECT(H(e,0x34c+i*2)==i);
    }
    perks.owner=a;BYTE(a,0x2749)=1;combat.options=240u<<16;
    EXPECT(sa_wind_speed(a)==1);
    start_wind();
    for(unsigned j=0;j<=20;j++){
        EXPECT(sa_wind_speed(a)==(j<10?1.1f:j<20?1.2f:1.4f));
        wind_hit();
    }
    BYTE(a,0x2749)=0;wind_tick(a,1);
    EXPECT(!perks.wind&&sa_wind_speed(a)==1);
    native_invulnerable=dummy;
    H(a,0x2506)=1;H(a,0x250a)=6;F(a,0x2b40)=6;
    BYTE(e,0x10)=1;U(a,0x2778)=100;U(a,0x2774)=94;
    EXPECT(sa_inv_check(a,e,0)&&!perks.rolled);
    base=0x90000-0x2ad288;
    U(0x90000,0)=0xe12fff1e;
    EXPECT(sa_inv_check(a,e,base+0x16b574)&&perks.rolled);
    Word seed=perks.random;
    hone(a);EXPECT(perks.random==seed);
    return 0;
}
"""
PROFILES=r"""
#include "rise.h"
#include "forge.h"
static Word base;
#include "profile.inc"
void *memset(void *p,int c,unsigned n){
    for(unsigned i=0;i<n;i++)((volatile uint8_t*)p)[i]=c;
    return p;
}
static struct Profiles disk[2];
static unsigned sizes[2];
void forge_log(int lv,const char *msg,...){}
bool forge_fs_mountSaveData(void){return true;}
void forge_fs_unmountSaveData(void){}
void *fopen(const char *p,const char *m){return disk+(p==paths[1]);}
int fclose(void *p){return 0;}
Word fread(void *p,Word size,Word n,void *f){
    unsigned length=sizes[(struct Profiles*)f-disk];
    for(unsigned i=0;i<length;i++)((uint8_t*)p)[i]=((uint8_t*)f)[i];
    return length;
}
Word fwrite(const void *p,Word size,Word n,void *f){
    sizes[(struct Profiles*)f-disk]=n;
    for(unsigned i=0;i<n;i++)((uint8_t*)f)[i]=((uint8_t*)p)[i];
    return n;
}
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
static void restart(void){loaded=false;prefs.serial=0;}
unsigned test(unsigned unused){
    base=0x40000-0x188c76c;
    FIELD(Word,base,0x188c76c)=0x50000;
    disk[0].magic=RISE_ABI;disk[0].serial=2;sizes[0]=56;
    disk[0].choice[0][8]=0x7f;disk[0].sa_options[0]=0xe1;
    disk[0].choice[1][8]=7;disk[0].choice[2][8]=6;
    CHECK(settings(8)==0xe177);
    CHECK(save_settings(8,0x707e177));restart();CHECK(settings(8)==0x707e177);
    CHECK(!save_settings(8,0x347e177));
    CHECK(!save_settings(8,0x807e177));
    FIELD(Word,0x50000,64)=1;
    CHECK(settings(8)==7&&save_settings(8,0x300007));
    FIELD(Word,0x50000,64)=2;
    restart();CHECK(settings(8)==6);
    FIELD(Word,0x50000,64)=0;
    CHECK(settings(8)==0x707e177);
    FIELD(Word,0x50000,64)=1;
    CHECK(settings(8)==0x300007);
    sizes[0]=61;restart();CHECK(settings(8)==7);
    return 0;
}
"""
if __name__=="__main__":
    probe(Path(sys.argv[1]).resolve(),PROFILES,"probe_profiles",1)
    print("ARM legacy 56-byte migration, 3 characters, preserved options, limit, rotating reload and partial write fallback passed")
    probe(Path(sys.argv[1]).resolve(),DRIVER,"probe_talents",1)
    print("ARM 1024 skill masks, morph, timers, gauge, Mail on both scrolls and restore, Wind 0/10/20 and sheath, dodge latch passed")
