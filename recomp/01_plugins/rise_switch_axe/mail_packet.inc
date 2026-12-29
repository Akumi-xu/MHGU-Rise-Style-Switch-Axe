/* Both GU hit builders read equip+34a and stats 16h..1ah (179208,
 * 1792d8, 176568, 176634). Scope the debit to this local hit only. */
static Word mail_packet(HunterHitPacket native,Word manager,Word attack,Word actor,Word d,Word e,Word f){
    static bool nested;
    static const int defense[]={0,50,75,100},resist[]={0,10,25,50};
    unsigned lv=sa_level(ctx.options,SA_MAIL);
    if(!lv||nested||!attack||!combat_active(actor)||active->kind!=8)
        return redirection_hit_packet(native,manager,attack,actor,d,e,f);
    Word equip=FIELD(Word,actor,EQUIP_RECORD);
    unsigned count=ctx.page?5:1,offset=ctx.page?0x34c:0x34a;
    int16_t saved[5];
    nested=true;
    for(unsigned i=0;i<count;i++){
        saved[i]=FIELD(int16_t,equip,offset+2*i);
        int value=saved[i]-(count==1?defense[lv]:resist[lv]);
        FIELD(int16_t,equip,offset+2*i)=count==1&&value<0?0:value;
    }
    Word result=redirection_hit_packet(native,manager,attack,actor,d,e,f);
    for(unsigned i=0;i<count;i++)FIELD(int16_t,equip,offset+2*i)=saved[i];
    nested=false;
    return result;
}
