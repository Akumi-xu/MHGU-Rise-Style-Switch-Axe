/* Same native scalar as Rise CB. Filter both by owner and attack serial.
 * A queued phial gets Mail once, never a second Rapid Morph multiplier. */
typedef float (__attribute__((pcs("aapcs-vfp"))) *SaRaw)(Word);
static SaRaw original_raw;
static float sa_factor(Word a,bool morph){
    static const unsigned bonus[]={0,15,25,35};
    float factor=morph?1.2f:1.f;
    if(!combat.page&&talent(SA_MAIL)){
        Word equip=U(a,0x13c4);
        int raw=equip?(int16_t)H(equip,0x320):0;
        if(raw>0)factor*=1.f+(float)bonus[talent(SA_MAIL)]/raw;
    }
    return factor;
}
static float __attribute__((pcs("aapcs-vfp"))) talent_raw(Word hit){
    float scale=original_raw(hit);
    Word a=perks.owner;
    if(!a||(hit!=a+0x3020&&hit!=a+0x3020+SA_EXTRA))return scale;
    unsigned lane=hit!=a+0x3020;
    const struct SaContact *c=power_state.hit+lane;
    if(!c->live||H(hit,0x34)!=c->id)return scale;
    return scale*sa_factor(a,!lane&&rapid_node(c->node));
}
static void install_talents(void){
    Word p=base+0x169548;
    if(!original_raw&&((U(p,0)==0xe92d4830&&U(p,4)==0xe1a04000)||
        (U(p,0)==0xe51ff004&&U(p,4)&&!(U(p,4)&3)&&U(p,8)==0xeeb70a00&&U(p,12)==0xe5d40010)))
        forge_hook_create((void*)p,(void*)talent_raw,(void**)&original_raw);
    p=base+0x2a680c;
    if(!native_invulnerable&&U(p,0)==0xe1a01000&&U(p,4)==0xe302074a&&
       U(base,0x16b3d4)==0xe12fff31&&U(base,0x16b570)==0xe12fff31)
        forge_hook_create((void*)p,(void*)sa_inv_hook,(void**)&native_invulnerable);
    forge_log(1,"[rise-sa] talents raw=%u dodge=%u flags=%u",!!original_raw,!!native_invulnerable,combat.options>>16);
}
