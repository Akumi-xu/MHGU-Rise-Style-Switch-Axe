/* Rise LS world_art_books.inc semantics, with CB-compatible chained
 * entry points. Hide only this local quest equipment query. Never edit
 * equipment IDs, SP bits, My Sets or a different hunter's slots. */
typedef Word (*ArtQuery)(Word,unsigned);
typedef void (*ArtBind)(Word);
typedef Word (*ArtGain)(Word,int);
static ArtQuery stock_art_id,stock_art_sp;
static ArtBind stock_art_bind;
static ArtGain stock_art_gain;
static Word art_owner,art_record;
static bool arts_ready;
static bool sa_art_owner(Word a){
    return arts_ready&&a&&coop_selected()&&a==art_owner&&a==ctx.actor&&active&&active->kind==8&&
        FIELD(Word,a,0)==base+active->vtable&&!FIELD(Word,a,0x13c8)&&
        art_record&&FIELD(Word,a,EQUIP_RECORD)==art_record&&
        FIELD(uint8_t,art_record,WEAPON_KIND)==8&&!FIELD(uint8_t,art_record,NATIVE_STYLE);
}
static bool hidden_art(Word query,unsigned slot){
    return slot<3&&query==art_record+4&&sa_art_owner(art_owner);
}
static Word quest_art_id(Word query,unsigned slot){
    return hidden_art(query,slot)?0:stock_art_id(query,slot);
}
static Word quest_art_sp(Word query,unsigned slot){
    return hidden_art(query,slot)?0:stock_art_sp(query,slot);
}
static Word quest_art_gain(Word a,int points){
    return sa_art_owner(a)?0:stock_art_gain(a,points);
}
static void quest_art_bind(Word a){
    /* GU skips empty slots during bind, so explicitly release any old
     * live actions and clear their charge, capacity and SP state. */
    if(sa_art_owner(a)){
        for(unsigned i=0;i<3;i++){
            call(0x285fd4,a,0,i,0);
            FIELD(uint16_t,a,0x2758+2*i)=0;
            FIELD(uint16_t,a,0x275e + 2*i)=0;
            FIELD(uint8_t,a,0x2768+i)=0;
        }
    }
    stock_art_bind(a);
}
static void sync_quest_arts(Word a){
    if(!arts_ready||!a)return;
    Word record=FIELD(Word,a,EQUIP_RECORD);
    if(a==art_owner&&record==art_record)return;
    art_owner=a;
    art_record=record;
    quest_art_bind(a);
    forge_log(1,"[rise-sa] quest arts hidden");
}
static void release_quest_arts(Word live){
    /* Never access a retired actor after a stage or equipment swap. */
    bool restore=live&&live==art_owner&&FIELD(Word,live,EQUIP_RECORD)==art_record&&
        FIELD(Word,live,0)==base+active->vtable&&FIELD(int16_t,live,0x13d6)>0;
    art_owner=art_record=0;
    if(restore)stock_art_bind(live);
}
static void install_quest_arts(void){
    const struct { Word site,first,second; void *hook,**next; } hooks[]={
        {0xe79c8,0xe1a02000,0xe3a00000,(void*)quest_art_id,(void**)&stock_art_id},
        {0xe7a6c,0xe1a02000,0xe3a00000,(void*)quest_art_sp,(void**)&stock_art_sp},
        {0x2878a0,0xe92d4ff0,0xe24dd004,(void*)quest_art_bind,(void**)&stock_art_bind},
        {0x2a2720,0xe92d47f0,0xed2d8b04,(void*)quest_art_gain,(void**)&stock_art_gain}
    };
    if(!morph_weapon_entry(0x285fd4,0xe92d4830,0xe0805102))return;
    for(unsigned i=0;i<ARRAY_SIZE(hooks);i++)
        if(!morph_weapon_entry(hooks[i].site,hooks[i].first,hooks[i].second))return;
    for(unsigned i=0;i<ARRAY_SIZE(hooks);i++){
        forge_hook_create((void*)(base+hooks[i].site),hooks[i].hook,hooks[i].next);
        if(!*hooks[i].next)return;
    }
    arts_ready=true;
}
