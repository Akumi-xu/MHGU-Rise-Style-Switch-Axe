typedef struct {float x,y;} Vec2;
static const char *base_commands[3];
#include "gauge.inc"
#include "../rise_switch_axe/talent_menu.inc"
#include "../rise_switch_axe/menu_skills.inc"

static void update_hud(Word actor,float step,unsigned flags,bool menu){
    scroll_hud=actor&&!menu?ctx.page+1:0;
    if(scroll_hud_first_frame)scroll_hud_first_frame=false;
    else if(actor&&scroll_hud_age<11.f)scroll_hud_age+=step;
#include "guide_state.inc"
    Word a=actor;
    bool mod=modifier;
    struct SaAirGuide air={0};
    unsigned guide=drawn?sa_air_guide(a,mod,english(),free_count(),&air):SA_GUIDE_BASE;
    if(guide==SA_GUIDE_COMMANDS){
        for(unsigned i=0;i<3;i++){
            base_commands[i]=(weapon_pad(flags)==PAD_ZR)&&air.keys[i]&&air.keys[i][0]=='R'&&!air.keys[i][1]?"ZR":air.keys[i];
            guide_names[i]=air.names[i];
            guide_ready[i]=air.ready[i];
            if(air.keys[i])scroll_hud_view.guide=GUIDE_WEAPON;
        }
        if(scroll_hud_view.guide!=GUIDE_HIDDEN)return;
    }
    if(!mod){
        base_commands[0]=RISE_TEXT("移动中 X","Move + X");
        base_commands[1]=RISE_TEXT("X+A 后 X","X+A, then X");
        base_commands[2]=weapon_pad(flags)==PAD_ZR?RISE_TEXT("挥舞中 ZR","Swing: ZR"):RISE_TEXT("挥舞中 R","Swing: R");
        for(unsigned i=0;i<SA_SWITCH_COUNT;i++){
            const RiseSkillPair *pair=sa_switch_pair(active,i);
            if(!pair)return;
            guide_names[i]=pair->choice[sa_switch_value(flags,ctx.page,i)][english()];
            guide_ready[i]=true;
        }
        scroll_hud_view.guide=GUIDE_WEAPON;
        return;
    }
    guide_names[1]=RISE_TEXT("迅速切换","Switch Skill Swap");
    guide_ready[1]=(scroll_idle(a)||wire_landing_wire_window(a))&&!FIELD(uint8_t,a,PHYSICS_MODE);
    if(drawn){
        for(unsigned i=0;i<2;i++){
            const RiseArt *skill=sa_art(flags,ctx.page,i);
            guide_names[i*2]=sa_art_title(skill);
            guide_ready[i*2]=skill&&free_count()>=skill->cost;
        }
        if(guide==SA_GUIDE_WIRE)
            for(unsigned i=0;i<3;i++)guide_ready[i]=air.ready[i];
        scroll_hud_view.guide=GUIDE_SILKBIND;
    }else{
        guide_names[0]=RISE_TEXT("疾翔（上方）","Wiredash (Up)");
        guide_names[2]=RISE_TEXT("疾翔（前方）","Wiredash (Forward)");
        guide_ready[0]=guide_ready[2]=free_count()>0;
        scroll_hud_view.guide=GUIDE_FIELD;
    }
}

extern bool igCollapsingHeader_TreeNodeFlags(const char *,int);
extern bool igCheckbox(const char *,bool *);
extern void igTextUnformatted(const char *,const char *);
extern bool igBeginCombo(const char *,const char *,int);
extern void igEndCombo(void);
extern bool igSelectable_Bool(const char *,bool,int,Vec2);
static struct {const RiseWeapon *weapon;unsigned character,flags;bool pending,failed;} editor;
static void sync_editor(const RiseWeapon *w){
    if(w!=editor.weapon||character()!=editor.character){
        editor.weapon=w;
        editor.character=character();
        editor.pending=editor.failed=false;
    }
    if(!w||editor.character>=CHARACTERS)return;
    if(editor.pending){
        if(active&&(wiredash.actor||scroll_actor))return;
        editor.failed=!save_settings(w->kind,editor.flags);
        editor.pending=false;
    }
    editor.flags=settings(w->kind);
}
EXPORT void forge_onImGuiRender(void){
    if(!base||!sealed||!igCollapsingHeader_TreeNodeFlags(RISE_TEXT("崛起风格 · 斩斧设置","Rise Style - Switch Axe"),0))return;
    if(!editor.weapon||editor.character>=CHARACTERS||!loaded){
        igTextUnformatted(RISE_TEXT("请装备已接入的武器。","Equip a registered weapon first."),0);
        return;
    }
    igTextUnformatted(RISE_TEXT(editor.weapon->zh,editor.weapon->en),0);
    const char *labels[]={RISE_TEXT("启用崛起风格（公会）","Enable Rise Style (Guild)"),
        RISE_TEXT("显示按键提示","Button Hints"),RISE_TEXT("显示疾替之书","Switch Skill Scroll"),
        RISE_TEXT("分离模式（R 冲刺或收刀，ZR 武器）","Split (R dash/sheathe, ZR weapon)")};
    for(unsigned i=0;i<ARRAY_SIZE(labels);i++){
        unsigned mask=i==3?SPLIT:1u<<i;
        bool on=editor.flags&mask;
        if(igCheckbox(labels[i],&on)){
            editor.flags^=mask;
            editor.pending=true;
        }
    }
    if(sa_switch_pair(editor.weapon,0)){
        for(unsigned page=0;page<2;page++){
            igTextUnformatted(page?RISE_TEXT("蓝书替换技","Blue Scroll"):RISE_TEXT("红书替换技","Red Scroll"),0);
            for(unsigned slot=0;slot<SA_SWITCH_COUNT;slot++){
                const RiseSkillPair *p=sa_switch_pair(editor.weapon,slot);
                bool alternate=sa_switch_value(editor.flags,page,slot);
                igTextUnformatted(p->choice[alternate][english()],0);
                const char *toggle[2][SA_SWITCH_COUNT]={
                    {RISE_TEXT("替换突进##red","Alternate opener##red"),
                     RISE_TEXT("压缩解放终结##red","Compressed finisher##red"),
                     RISE_TEXT("替换挥舞派生##red","Alternate follow-up##red")},
                    {RISE_TEXT("替换突进##blue","Alternate opener##blue"),
                     RISE_TEXT("压缩解放终结##blue","Compressed finisher##blue"),
                     RISE_TEXT("替换挥舞派生##blue","Alternate follow-up##blue")}};
                if(igCheckbox(toggle[page][slot],&alternate)){
                    editor.flags^=1u<<sa_switch_bit(page,slot);
                    editor.pending=true;
                }
            }
            static const char *const keys[2][2]={{"ZL+X##red","ZL+A##red"},{"ZL+X##blue","ZL+A##blue"}};
            for(unsigned key=0;key<2;key++){
                const RiseArt *current=sa_art(editor.flags,page,key);
                if(!igBeginCombo(keys[page][key],sa_art_title(current),0))continue;
                for(unsigned i=0;i<sa_art_count(key);i++){
                    const RiseArt *art=sa_picker_art(page,key,i);
                    bool selected=i==sa_art_choice(editor.flags,page,key);
                    if(igSelectable_Bool(sa_art_title(art),selected,0,(Vec2){0,0})&&!selected){
                        editor.flags=sa_with_art(editor.flags,page,key,i);
                        editor.pending=true;
                    }
                }
                igEndCombo();
            }
        }
    }
    if(sa_switch_pair(editor.weapon,0)){
        igTextUnformatted(talent_title(editor.flags),0);
        igTextUnformatted(SA_FIXED,0);
        for(unsigned i=0;i<SA_TALENTS;i++){
            unsigned cur=sa_level(editor.flags,i);
            if(!igBeginCombo(talent_name(i),talent_value(i,cur),0))continue;
            if(!cur&&sa_count(editor.flags)>=3)igTextUnformatted(SA_FULL,0);
            else for(unsigned j=0;j<=(i==SA_PHIAL_BOOST?1u:3u);j++){
                if(igSelectable_Bool(talent_value(i,j),j==cur,0,(Vec2){0,0})&&j!=cur){
                    editor.flags=sa_change(editor.flags,i,j);
                    editor.pending=true;
                }
            }
            igEndCombo();
        }
    }
    if(editor.failed)igTextUnformatted(RISE_TEXT("设置保存失败，已恢复。","Save failed. Previous settings retained."),0);
}
