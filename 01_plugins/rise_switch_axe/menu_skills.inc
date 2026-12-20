/* The order on the native page follows Sunbreak. Keep both v0.4 settings
 * in their original bit positions, even though the new finisher sits
 * between them. A zero-initialised finisher is regular on both scrolls. */
enum { SA_FORWARD, SA_FINISH, SA_SWING, SA_SWITCH_COUNT };
static const RiseSkillPair sa_finisher={
    {"解放终结","Finisher"},
    {{"属性解放终结","Finishing Discharge"},{"压缩解放终结","Compressed Finishing Discharge"}},
    {{"剑形态下按 X+A 发动属性解放突刺。\n继续输入 X，发动属性解放终结。",
      "In Sword Mode press X+A to thrust.\nKeep tapping X for the finisher."},
     {"剑形态下按 X+A 发动属性解放突刺。\n继续输入 X，发动压缩解放终结。",
      "In Sword Mode press X+A to thrust.\nKeep tapping X for a compressed burst."}}
};
static const RiseSkillPair *sa_switch_pair(const RiseWeapon *weapon,unsigned slot){
    if(!weapon||weapon->kind!=8||weapon->size!=sizeof(RiseSwitchWeapon)||slot>=SA_SWITCH_COUNT)
        return 0;
    if(slot==SA_FINISH)return &sa_finisher;
    return &((const RiseSwitchWeapon*)weapon)->pair[slot==SA_SWING];
}
static unsigned sa_switch_bit(unsigned page,unsigned slot){
    return slot==SA_FINISH ? 8+page : 4+2*page+(slot==SA_SWING);
}
static unsigned sa_switch_value(unsigned flags,unsigned page,unsigned slot){
    if(slot==SA_FINISH)return (flags>>sa_switch_bit(page,slot))&1u;
    return rise_choice(flags,page,slot==SA_SWING);
}

/* The picker always lists the same skills in the same order on both
 * scrolls. Only the representation in savedata is relative to the page. */
static unsigned sa_art_count(unsigned key){
    return key?2:3;
}
static unsigned sa_art_choice(unsigned flags,unsigned page,unsigned key){
    return sa_art_id(flags,page,key)-(key?3u:0u);
}
static unsigned sa_with_art(unsigned flags,unsigned page,unsigned key,unsigned choice){
    unsigned shift=10+3*page+2*key;
    unsigned start=sa_art_choice(0,page,key);
    unsigned raw=key?(choice^start):(choice+3-start)%3;
    return (flags&~((key?1u:3u)<<shift))|(raw<<shift);
}
static const RiseArt *sa_picker_art(unsigned page,unsigned key,unsigned choice){
    return sa_art(sa_with_art(0,page,key,choice),page,key);
}
static const char *sa_art_title(const RiseArt *art){
    return art?RISE_TEXT(art->zh,art->en):RISE_TEXT("未配置","Unassigned");
}
static const char *sa_art_help(unsigned page,unsigned key,unsigned choice){
    /* GU keeps the pointer. Keep both lines in static storage, including
     * the Wirebug count taken from the same descriptor as the HUD. */
#define SA_HELP(button,zh,en) { \
    {"持武 ZL+" button "  消耗 1 只翔虫\n" zh,"ZL+" button " (1 Wirebug)\n" en}, \
    {"持武 ZL+" button "  消耗 2 只翔虫\n" zh,"ZL+" button " (2 Wirebugs)\n" en}, \
    {"持武 ZL+" button "  消耗 3 只翔虫\n" zh,"ZL+" button " (3 Wirebugs)\n" en} }
    static const char *const help[][3][2]={
        SA_HELP("X","向前突进，同时连续挥斧。","Rush forward with a series of swings."),
        SA_HELP("X","腾空后按 X 发动突进斩。","Press X in midair to dive forward."),
        SA_HELP("X","配合摇杆向指定方向快速移步。","Tilt the stick to choose where to step."),
        SA_HELP("A","前移并回复剑槽，短时间内不消耗剑槽。","Refill and briefly stop gauge drain."),
        SA_HELP("A","进入架势，看准攻击按 R 反击。","Take a stance, then press R to counter."),
        SA_HELP("A","进入架势，看准攻击按 ZR 反击。","Take a stance, then press ZR to counter.")
    };
#undef SA_HELP
    const RiseArt *art=sa_picker_art(page,key,choice);
    if(!art||!art->cost||art->cost>3)return RISE_TEXT("未配置","Unassigned");
    unsigned row=(key?3u:0u)+choice;
    if(row==4&&(weapon_pad(settings(8))==PAD_ZR))row++;
    return help[row][art->cost-1][english()];
}
