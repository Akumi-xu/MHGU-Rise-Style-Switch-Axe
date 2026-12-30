static const char *talent_name(unsigned i){
    static const char *const names[][2]={
        {"强化持续","Power Prolonger"},{"瓶变形强化","Phial Switch Boost"},
        {"刃鳞打磨","Bladescale Hone"},{"风绕","Wind Mantle"},{"业铠【修罗】","Mail of Hellfire"}};
    return names[i][english()];
}
static const char *talent_title(unsigned flags){
    static const char *const titles[][2]={
        {"斩斧技能 0/3","SA Skills 0/3"},{"斩斧技能 1/3","SA Skills 1/3"},
        {"斩斧技能 2/3","SA Skills 2/3"},{"斩斧技能 3/3","SA Skills 3/3"}};
    unsigned n=sa_count(flags);
    return titles[n>3?3:n][english()];
}
static const char *talent_value(unsigned i,unsigned lv){
    static const char *const levels[]={"","Lv1","Lv2","Lv3"};
    if(!lv)return RISE_TEXT("关闭","Off");
    return i==SA_PHIAL_BOOST?RISE_TEXT("开启","On"):levels[lv];
}
#define SA_FIXED RISE_TEXT("常驻 高速变形 Lv3  翔虫使 Lv3  合气 Lv2\n红蓝书共用，五项中最多选三项。","Rapid Morph 3 / Wirebug Whisperer 3\nRedirection 2. Pick up to 3 more.")
#define SA_FULL RISE_TEXT("已选满 3 项，请先关闭一项。","3 skills active. Turn one off first.")
static const char *talent_help(unsigned i,unsigned lv){
    static const char *const detail[][4][2]={
        {{"延长高出力和斧强化的持续时间。","Extend Amped State and Axe Boost."},
         {"高出力和斧强化时间延长 30%。","Amped State and Axe Boost last 30% longer."},
         {"高出力和斧强化时间延长 60%。","Amped State and Axe Boost last 60% longer."},
         {"高出力和斧强化时间翻倍。","Double Amped State and Axe Boost time."}},
        {{"提升变形攻击的瓶效果和剑槽回复。","Improve morph phials and gauge recovery."},
         {"变形斩强化瓶效果，变回斧时\n提高剑槽回复。","Boost morph phials and recover more\ngauge when morphing to axe."}},
        {{"精准回避攻击时有机会回复斩味。","Dodge through an attack for sharpness."},
         {"精准回避时有 50% 概率回复 10 点斩味。","50% chance to restore 10 sharpness."},
         {"精准回避时有 75% 概率回复 10 点斩味。","75% chance to restore 10 sharpness."},
         {"精准回避时回复 10 点斩味。","Restore 10 sharpness on a timed dodge."}},
        {{"发动铁虫丝技后加快翔虫回复。\n连续命中增强效果，收刀解除。","Silkbinds speed up recovery. Hit to\nbuild up. Sheathing ends the effect."},
         {"虫技后翔虫回复加快 5/10/20%。\n命中 10/20 次提升，收刀解除。","Silkbind recovery +5/10/20%.\nBuild at 10/20 hits. Ends on sheathe."},
         {"虫技后翔虫回复加快 7/15/30%。\n命中 10/20 次提升，收刀解除。","Silkbind recovery +7/15/30%.\nBuild at 10/20 hits. Ends on sheathe."},
         {"虫技后翔虫回复加快 10/20/40%。\n命中 10/20 次提升，收刀解除。","Silkbind recovery +10/20/40%.\nBuild at 10/20 hits. Ends on sheathe."}},
        {{"红书以防御换攻击，蓝书以耐性换属性。","Red trades defense for attack.\nBlue trades resists for element."},
         {"红书 攻击 +15  防御 -50\n蓝书 属性 +5%  全耐性 -10","Red ATK +15 DEF -50\nBlue Element +5% Resists -10"},
         {"红书 攻击 +25  防御 -75\n蓝书 属性 +10%  全耐性 -25","Red ATK +25 DEF -75\nBlue Element +10% Resists -25"},
         {"红书 攻击 +35  防御 -100\n蓝书 属性 +20%  全耐性 -50","Red ATK +35 DEF -100\nBlue Element +20% Resists -50"}}};
    return detail[i][lv][english()];
}
