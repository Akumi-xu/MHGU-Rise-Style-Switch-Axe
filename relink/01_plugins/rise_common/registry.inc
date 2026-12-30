/* Only verified GU 1.4.0 weapon adapters may patch these vtable slots.
 * LS (7) and CB (14) remain independent. All other entries fail closed. */
static const RiseWeapon *registry[KINDS];
static bool sealed;
const RiseWeapon *sa_weapon(Word main_base);
static Word allow_action(Word,Word,Word,Word);
static Word update_carrier(Word,Word,Word,Word);
static Word update_ledge(Word,Word,Word,Word);
static Word update_evade(Word,Word,Word,Word);
Word __attribute__((pcs("aapcs-vfp"))) sa_evade_bind(Word,Word,Word,Word,float,float,float);
static Word update_walk(Word,Word,Word,Word);
static Patch hooks[KINDS][6];
static unsigned validate(const RiseWeapon *w){
    if(!w||w->abi!=RISE_ABI||(w->size!=sizeof *w && !rise_ground(w)))return RISE_BAD_ABI;
    if(w->kind!=8||w->vtable!=0x174d838||w->carrier!=2)return RISE_BAD_WEAPON;
    if(registry[w->kind])return RISE_DUPLICATE;
    if(sealed)return RISE_LATE;
    if(!w->clips||w->count!=51||!w->zh||!w->en)return RISE_BAD_WEAPON;
    for(unsigned i=0;i<w->count;i++){
        const RiseClip *c=w->clips+i;
        unsigned s=c->slot;
        if(!c->frames||(i&&s<=c[-1].slot)||
           !(s==27||s==28||(s>=295&&s<=342&&s!=310)||s==430||s==431))return RISE_BAD_WEAPON;
    }
    for(unsigned page=0;page<2;page++)for(unsigned key=0;key<2;key++){
        const RiseArt *a=w->art[page][key];
        if(a&&(!a->zh||!a->en||!a->start||!a->cost||a->cost>3||!a->cooldown||a->cooldown>36000))return RISE_BAD_WEAPON;
    }
    if(w->size==sizeof(RiseSwitchWeapon)){
        const RiseSwitchWeapon *sw=(const RiseSwitchWeapon*)w;
        for(unsigned r=0;r<2;r++)for(unsigned lang=0;lang<2;lang++){
            const RiseSkillPair *p=&sw->pair[r];
            if(!p->label[lang])return RISE_BAD_WEAPON;
            for(unsigned option=0;option<2;option++)
                if(!p->choice[option][lang]||!p->help[option][lang])return RISE_BAD_WEAPON;
        }
    }
    return RISE_OK;
}
static unsigned rise_base_register_v1(const RiseWeapon *w){
    unsigned status=validate(w);
    if(status||!base)return status?status:RISE_UNSUPPORTED;
    static const Word slots[]={0x2f8,0x320,0x33c,0x318,0xc4,0x31c},
                      expected[]={0x2ab670,0x2b8178,0x2c8110,0x2cbfcc,0x2a1d8c,0x2e5810};
    static const Word replacement[]={(Word)allow_action,(Word)update_carrier,(Word)update_ledge,
                                     (Word)update_evade,(Word)sa_evade_bind,(Word)update_walk};
    Word vt=base+w->vtable;
    for(unsigned i=0;i<ARRAY_SIZE(slots);i++)if(FIELD(Word,vt,slots[i])!=base+expected[i]){
        forge_log(2,"[rise-sa] incompatible w08 entry %x: %x",slots[i],FIELD(Word,vt,slots[i])-base);
        return RISE_UNSUPPORTED;
    }
    Patch *patch=hooks[w->kind];
    for(unsigned i=0;i<ARRAY_SIZE(slots);i++){
        Word addr=vt+slots[i];
        patch[i]=forge_patch_create((void*)addr,&replacement[i],4,0);
        if(patch[i].address)forge_patch_enable(&patch[i]);
        if(FIELD(Word,addr,0)!=(Word)replacement[i]){
            for(unsigned k=0;k<=i;k++)if(patch[k].address)forge_patch_disable(&patch[k]);
            return RISE_UNSUPPORTED;
        }
    }
    registry[w->kind]=w;
    forge_log(1,"[rise-base] registered w%02u, %u clips",w->kind,w->count);
    return RISE_OK;
}
static const RiseWeapon *registered(Word record){
    unsigned kind=record?FIELD(uint8_t,record,WEAPON_KIND):KINDS;
    return kind<KINDS?registry[kind]:0;
}
static bool bank_matches(const RiseWeapon *w,Word bank){
    if(!bank||FIELD(uint16_t,bank,6)<432)return false;
    static const unsigned aliases[]={0,8,10};
    for(unsigned i=0;i<ARRAY_SIZE(aliases);i++){
        Word existing=FIELD(Word,bank,8+4*aliases[i]);
        if(!existing)continue;
        bool ours=false;
        for(unsigned j=0;j<w->count;j++)
            if(FIELD(Word,bank,8+4*w->clips[j].slot)==existing){ours=true;break;}
        if(!ours)return false;
    }
    for(unsigned i=0;i<w->count;i++){
        const RiseClip *clip=w->clips+i;
        Word p=FIELD(Word,bank,8+4*clip->slot);
        if(!p||FIELD(Word,p,8)!=clip->frames)return false;
    }
    return true;
}
