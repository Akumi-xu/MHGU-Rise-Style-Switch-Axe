/* Use GU's six original list nodes. Only the style row is appended.
 * Equipment data and the LS/CB tag bytes are never owned by this menu. */
enum { MENU_PAD=0x188c670,PRESSED=0x6bfc,ACCEPT=PAD_A,SETTINGS=PAD_X,
       STOCK_STYLES=6,EXTRA_STYLE_NODE=0x4e,GUILD_NODE=7,BOOK_ROW_COUNT=6 };
enum BookMenuView {BOOK_CLOSED,BOOK_PAGE,BOOK_SETUP,BOOK_SKILL_LIST,BOOK_PICKER};
static enum BookMenuView book_view;
static bool installed,pending_choice,book_art_hidden,book_art_window_visible,
    book_art_list_visible,book_detail_pages_visible;
static Word style_box;
static unsigned rise_row,edit_book;
static const unsigned book_nodes[]={7,8,9,10,0x46,0x47};
static Call native_open,native_description,native_tick;
static const RiseWeapon *menu_weapon;
#define style_name RISE_TEXT("崛起风格","Rise Style")
static bool selected_style(void){
    return menu_weapon && (settings(menu_weapon->kind)&ENABLE);
}
static bool select_style(bool enabled){
    unsigned kind=menu_weapon->kind,flags=settings(kind);
    unsigned wanted=enabled?flags|ENABLE:flags&~ENABLE;
    return flags==wanted||save_settings(kind,wanted);
}
static void set_text(Word ui, Word node, Word part, const char *text)
{
    call(0x56ea08, ui, node, part, (Word)(uintptr_t)text);
}

static unsigned rise_style_node(void)
{
    return EXTRA_STYLE_NODE + rise_row - STOCK_STYLES;
}

static void label_current(Word menu)
{
    bool guild = FIELD(Word, menu, 104) == 0;
    bool selected = selected_style();
    call(0x56e530, menu, rise_style_node(), 1, guild && selected);
    if (!guild || !selected) return;
    if (rise_row > STOCK_STYLES && selected)
        call(0x56e530, menu, EXTRA_STYLE_NODE, 1, 0);
    call(0x56e530, menu, GUILD_NODE, 1, 0);
    set_text(menu, 0x55, 1, style_name);
}

static void refresh_list(Word box, bool restore_selection)
{
    Word menu = FIELD(Word, box, 4);
    Word list = FIELD(Word, menu, 88);
    Word cursor = box + 12;
    uint8_t row = FIELD(uint8_t, cursor, 13);
    call(0x54edec, cursor, rise_row + 1, 1, 0);
    if (rise_row > STOCK_STYLES) call(0x54ee34, cursor, rise_row + 1, 3, 0);
    bool selected = FIELD(Word, menu, 104) == 0 && selected_style();
    if (restore_selection && selected)
        row = rise_row;
    else if (restore_selection && row == rise_row)
        row = 0;  /* The chained World menu maps its extra row to Guild. */
    FIELD(uint8_t, cursor, 13) = row;
    call(0x5c5500, list, rise_row + 1, 0, 0);
    set_text(menu, rise_style_node(), 2, style_name);
    label_current(menu);
    /* SDK has already drawn its own details. GU has only six style records. */
    if (rise_row == STOCK_STYLES || row != STOCK_STYLES)
        call(0x548e24, box, 0, 0, 0);
}

static void book_menu_prompt(Word box, const char *text)
{
    Word root = FIELD(Word, base, 0x1838bd8);
    Word gui = root ? FIELD(Word, root, 0) : 0;
    Word screen = gui ? call(0x55d2b4, gui, 0, 0, 0) : 0;
    Word help = screen ? call(0x65cb3c, screen, 4, 0, 0) : 0;
    if (!help) return;
    FIELD(uint16_t, help, 0x5a) = 0;
    call(0x54a7b0, box, 0, 0, 0);
    if (text) {
        Call draw = (Call)(uintptr_t)FIELD(Word, FIELD(Word, help, 0), 0x64);
        draw(help, (Word)(uintptr_t)text, 0, 0);
    }
}

static bool has_book_value_column(Word menu)
{
    Word layout = FIELD(Word, menu, 0x24);
    Word rows = layout ? FIELD(Word, layout, 0xf8) : 0;
    Word row = rows ? FIELD(Word, rows, book_nodes[0] * sizeof(Word)) : 0;
    Word root = row ? FIELD(Word, row, 0xdc) : 0;
    Word scene = root ? FIELD(Word, root, 0x9c) : 0;
    return scene && FIELD(uint16_t, scene, 4) == 4;
}

/* The native Arts preview overlaps an eighth style row. Keep its original
 * visibility across style navigation, scrolls and the nested picker. */
static void book_art_panel(Word menu, bool hide)
{
    if (hide && !book_art_hidden) {
        Word layout = FIELD(Word, menu, 0x24);
        book_art_window_visible = call(0x545600, layout, 12, 0, 0);
        book_art_list_visible = call(0x545600, layout, 13, 0, 0);
        book_art_hidden = true;
    }
    if (!book_art_hidden) return;
    call(0x56e528, menu, 12, !hide && book_art_window_visible, 0);
    call(0x56e528, menu, 13, !hide && book_art_list_visible, 0);
    book_art_hidden = hide;
}


/* Keep the native six-row overview and two-column values used by the
 * other Rise weapons. A picker previews a choice without changing saves. */
enum {
    BOOK_ZLX=SA_SWITCH_COUNT, BOOK_ZLA, BOOK_SETTINGS,
    BOOK_SPLIT=BOOK_ROW_COUNT, BOOK_HINTS, BOOK_ICON, BOOK_SKILLS, BOOK_END
};
_Static_assert(BOOK_SETTINGS+1==BOOK_ROW_COUNT && BOOK_END-BOOK_SPLIT<=BOOK_ROW_COUNT,
               "Native style list has six nodes");
static unsigned pick_row;
static bool book_art_row(unsigned option){
    return option==BOOK_ZLX||option==BOOK_ZLA;
}
static unsigned book_count(enum BookMenuView view){
    if(view==BOOK_SKILL_LIST)return SA_TALENTS;
    if(view==BOOK_PICKER&&pick_row>=BOOK_END)return pick_row==BOOK_END+SA_PHIAL_BOOST?2:4;
    if(view==BOOK_PICKER)return book_art_row(pick_row)?sa_art_count(pick_row-BOOK_ZLX):2;
    return view==BOOK_SETUP?BOOK_END-BOOK_SPLIT:BOOK_ROW_COUNT;
}
static unsigned book_option(enum BookMenuView view,unsigned row){
    if(view==BOOK_SKILL_LIST)return BOOK_END+row;
    return view==BOOK_PICKER?pick_row:view==BOOK_SETUP?BOOK_SPLIT+row:row;
}
static bool book_editable(unsigned option){
    if(option>=BOOK_END)return option<BOOK_END+SA_TALENTS;
    return sa_switch_pair(menu_weapon,option)||book_art_row(option)||
           (option>=BOOK_SPLIT&&option<=BOOK_ICON);
}
static unsigned book_choice(unsigned option){
    unsigned flags=settings(menu_weapon->kind);
    if(option>=BOOK_END)return sa_level(flags,option-BOOK_END);
    if(sa_switch_pair(menu_weapon,option))return sa_switch_value(flags,edit_book,option);
    if(book_art_row(option))return sa_art_choice(flags,edit_book,option-BOOK_ZLX);
    if(option==BOOK_SPLIT)return !!(flags&SPLIT);
    if(option>=BOOK_HINTS&&option<=BOOK_ICON)return (flags>>(option-BOOK_HINTS+1))&1u;
    return 0;
}
static bool book_skill_full(unsigned option){
    return option>=BOOK_END&&!book_choice(option)&&sa_count(settings(menu_weapon->kind))>=3;
}
static bool book_set(unsigned option,unsigned choice){
    if(!book_editable(option))return false;
    if(option>=BOOK_END){
        unsigned skill=option-BOOK_END;
        if(choice>(skill==SA_PHIAL_BOOST?1u:3u))return false;
        if(book_choice(option)==choice)return true;
        return save_settings(menu_weapon->kind,sa_change(settings(menu_weapon->kind),skill,choice));
    }
    if(choice>=(book_art_row(option)?sa_art_count(option-BOOK_ZLX):2))return false;
    if(book_choice(option)==choice)return true;
    unsigned flags=settings(menu_weapon->kind);
    if(book_art_row(option))flags=sa_with_art(flags,edit_book,option-BOOK_ZLX,choice);
    else if(option==BOOK_SPLIT)flags^=SPLIT;
    else{
        unsigned bit=option<SA_SWITCH_COUNT ? sa_switch_bit(edit_book,option) : option-BOOK_HINTS+1;
        flags^=1u<<bit;
    }
    return save_settings(menu_weapon->kind,flags);
}
static const char *book_label(unsigned option){
    static const char *const names[BOOK_END][2]={
        [SA_FORWARD]={"突进攻击","Opener"},
        [SA_FINISH]={"解放终结","Finisher"},
        [SA_SWING]={"挥舞后变形","Wild Swing"},
        [BOOK_ZLX]={"铁虫丝技 ZL+X","Silkbind ZL+X"},
        [BOOK_ZLA]={"铁虫丝技 ZL+A","Silkbind ZL+A"},
        [BOOK_SETTINGS]={"斩斧设置","SA Settings"},
        [BOOK_HINTS]={"显示按键提示","Button Hints"},
        [BOOK_ICON]={"显示疾替之书","Scroll Icon"},
        [BOOK_SPLIT]={"冲刺与武器键","Dash / Weapon"},
        [BOOK_SKILLS]={"斩斧技能","Switch Axe Skills"}
    };
    if(option>=BOOK_END)return talent_name(option-BOOK_END);
    return names[option][english()];
}
static const char *book_text(unsigned option,unsigned choice,bool short_text){
    const RiseSkillPair *pair=sa_switch_pair(menu_weapon,option);
    if(pair){
        /* Allow the native value column enough room for English labels. */
        static const char *const summary[SA_SWITCH_COUNT][2]={
            {"Forward Slash","Overhead Slash"},
            {"Regular","Compressed"},
            {"Wide Sweep","2-Staged Morph"}
        };
        if(short_text&&english())return summary[option][choice];
        return pair->choice[choice][english()];
    }
    if(option==BOOK_SPLIT)return choice?RISE_TEXT("分离模式","Split"):RISE_TEXT("原生模式","Native");
    if(option>=BOOK_HINTS&&option<=BOOK_ICON)
        return choice?RISE_TEXT("开启","On"):RISE_TEXT("关闭","Off");
    if(book_art_row(option)){
        if(short_text&&english()){
            static const char *const summary[]={"Gambit","Soaring Blade","Wire Step","Switch Charger","Burst Counter"};
            return summary[(option==BOOK_ZLA?3u:0u)+choice];
        }
        return sa_art_title(sa_picker_art(edit_book,option-BOOK_ZLX,choice));
    }
    if(option>=BOOK_END)return talent_value(option-BOOK_END,choice);
    return 0;
}
static const char *book_help(unsigned option,unsigned choice){
    const RiseSkillPair *pair=sa_switch_pair(menu_weapon,option);
    if(pair&&option==SA_SWING&&(weapon_pad(settings(8))==PAD_ZR))
        return choice?RISE_TEXT("挥舞中按 ZR 变为剑形态。再按 ZR 变回斧形态。","Press ZR during Wild Swing to morph to Sword. Press ZR again to return to Axe."):
            RISE_TEXT("挥舞中按 ZR 发动横扫斩。再按 ZR 变为剑形态。","Press ZR during Wild Swing to sweep. Press ZR again to morph to Sword.");
    if(pair)return pair->help[choice][english()];
    if(book_art_row(option))return sa_art_help(edit_book,option-BOOK_ZLX,choice);
    if(option>=BOOK_END)return talent_help(option-BOOK_END,choice);
    switch(option){
        case BOOK_SETTINGS:return RISE_TEXT("设置两书共用的按键提示、\n操作模式、书页显示和斩斧技能。",
            "Set controls, hints, scroll icon and skills.");
        case BOOK_HINTS:return RISE_TEXT("两书共用。持武时显示替换技。\n按住 ZL 显示虫技或疾翔与迅速切换。",
            "Both scrolls. Show Switch Skills. Hold ZL\nfor Silkbinds, Wiredash and Scroll Swap.");
        case BOOK_ICON:return RISE_TEXT("两书共用。显示当前书页。\n隐藏后仍能迅速切换。",
            "Both scrolls. Show the active scroll.\nHidden scrolls can still be swapped.");
        case BOOK_SPLIT:return choice?RISE_TEXT("R 冲刺或收刀，ZR 拔剑、变形或反击。\n红蓝书共用。",
            "R to dash or sheathe. ZR to draw Sword,\nmorph or counter. Both scrolls."):
            RISE_TEXT("沿用原生冲刺与武器操作。红蓝书共用。","Use native controls on both scrolls.");
        default:return SA_FIXED;
    }
}
static Word describe(Word down,Word kind,Word row,Word page){
    if(!installed||!style_box||down!=FIELD(Word,style_box,8)||kind||
       (book_view==BOOK_CLOSED&&row!=rise_row))return native_description(down,kind,row,page);
    Word result=native_description(down,kind,0,page);
    if(book_view==BOOK_CLOSED){
        set_text(down,2,2,style_name);
        set_text(down,3,2,selected_style()?
            RISE_TEXT("按 A 设置替换技。","Press A to choose Switch Skills."):
            RISE_TEXT("装备崛起风格后可设置朱之书和苍之书的替换技。","Equip Rise Style to edit both scrolls."));
    }else{
        if(row>=book_count(book_view))row=0;
        unsigned option=book_option(book_view,row);
        if(option>=BOOK_END+SA_TALENTS)return result;
        unsigned choice=book_view==BOOK_PICKER?row:book_choice(option);
        const char *title=book_editable(option)?book_text(option,choice,false):book_label(option);
        set_text(down,2,2,title);
        set_text(down,3,2,book_help(option,choice));
        call(0x56e528,down,6,0,0);
    }
    return result;
}
static void show_book_menu(Word box,enum BookMenuView view,unsigned row){
    Word menu=FIELD(Word,box,4),down=FIELD(Word,box,8);
    if(book_view==BOOK_CLOSED)
        book_detail_pages_visible=call(0x545600,FIELD(Word,down,0x24),6,0,0);
    book_art_panel(menu,true);
    call(0x56e528,down,6,0,0);
    bool values=has_book_value_column(menu);
    if(values&&book_view!=view)
        for(unsigned i=0;i<BOOK_ROW_COUNT;i++)call(0x56e530,menu,book_nodes[i],3,0);
    book_view=view;
    unsigned count=book_count(view);
    call(0x54edec,box+12,count,1,0);
    FIELD(uint8_t,box,25)=row;
    call(0x5c5500,FIELD(Word,menu,88),count,0,0);
    const char *title=edit_book?RISE_TEXT("蓝书替换技","Blue Scroll"):RISE_TEXT("红书替换技","Red Scroll");
    const char *prompt=RISE_TEXT("L/R 切换书页  X 斩斧设置  A 选择  B 返回","L/R Scroll   X Setup   A Edit   B Back");
    if(view==BOOK_SKILL_LIST){
        title=talent_title(settings(menu_weapon->kind));
        prompt=RISE_TEXT("A 选择  B 返回","A Select   B Back");
    }else if(view==BOOK_SETUP){
        title=book_label(BOOK_SETTINGS);
        prompt=RISE_TEXT("A 选择  B 返回","A Select   B Back");
    }else if(view==BOOK_PICKER){
        title=book_label(pick_row);
        prompt=book_skill_full(pick_row)?SA_FULL:RISE_TEXT("A 确定  B 返回","A Confirm   B Back");
    }
    set_text(menu,5,3,title);
    for(unsigned i=0;i<count;i++){
        unsigned option=book_option(view,i),current=book_choice(option);
        const char *text=option==BOOK_SKILLS?talent_title(settings(menu_weapon->kind)):book_label(option);
        const char *value=book_text(option,current,true);
        bool marked=false;
        if(view==BOOK_PICKER){
            text=book_text(option,i,false);
            marked=i==current;
        }else if(!values){
            /* Old stock GUI or a conflicting replacement. Do not address
             * a non-existent fourth widget. Keep selections visible. */
            if(option<BOOK_SETTINGS&&value)text=value;
            if(view==BOOK_SETUP||view==BOOK_SKILL_LIST)marked=current!=0;
        }
        set_text(menu,book_nodes[i],2,text);
        call(0x56e530,menu,book_nodes[i],1,marked);
        if(values&&view!=BOOK_PICKER){
            call(0x56e530,menu,book_nodes[i],3,value!=0);
            if(value)set_text(menu,book_nodes[i],3,value);
        }
    }
    call(0x548e24,box,0,0,0);
    book_menu_prompt(box,prompt);
}
static void return_from_picker(Word box){
    if(pick_row>=BOOK_END)show_book_menu(box,BOOK_SKILL_LIST,pick_row-BOOK_END);
    else if(pick_row>=BOOK_SPLIT)show_book_menu(box,BOOK_SETUP,pick_row-BOOK_SPLIT);
    else show_book_menu(box,BOOK_PAGE,pick_row);
}

static void close_book_menu(Word box)
{
    Word menu = FIELD(Word, box, 4);
    if (book_view != BOOK_CLOSED && has_book_value_column(menu))
        for (unsigned i = 0; i < BOOK_ROW_COUNT; ++i) call(0x56e530, menu, book_nodes[i], 3, 0);
    book_view = BOOK_CLOSED;
    call(0x56e528, FIELD(Word, box, 8), 6, book_detail_pages_visible, 0);
    Word root = FIELD(Word, base, 0x1838bd4);
    Word messages = root ? FIELD(Word, root, 0) : 0;
    if (messages) {
        for (unsigned i = 0; i < BOOK_ROW_COUNT; ++i) {
            Word message = FIELD(Word, base, 0x16398f0 + 4 * i);
            call(0x56e808, menu, book_nodes[i], 2, call(0x55bc4c, messages, 1, message, 0));
        }
    }
    set_text(menu, 5, 3, RISE_TEXT("选择风格", "Select Style"));
    call(0x638c20, menu, FIELD(Word, menu, 100), FIELD(Word, menu, 104), 0);
    FIELD(uint8_t, box, 25) = rise_row;
    refresh_list(box, false);
    book_art_panel(menu, true);
    book_menu_prompt(box, 0);
}



static void update_book_menu(Word box,Word pressed){
    unsigned row=FIELD(uint8_t,box,25);
    if(pressed&PAD_B){
        if(book_view==BOOK_PICKER)return_from_picker(box);
        else if(book_view==BOOK_SKILL_LIST)show_book_menu(box,BOOK_SETUP,BOOK_SKILLS-BOOK_SPLIT);
        else if(book_view==BOOK_SETUP)show_book_menu(box,BOOK_PAGE,BOOK_SETTINGS);
        else close_book_menu(box);
        call(0x54f260,0,2,0,0);
    }else if(book_view==BOOK_PAGE&&(pressed&(PAD_L|PAD_R))){
        edit_book^=1;
        show_book_menu(box,BOOK_PAGE,row);
        call(0x54f260,0,0,0,0);
    }else if(book_view==BOOK_PAGE&&((pressed&SETTINGS)||((pressed&PAD_A)&&row==BOOK_SETTINGS))){
        show_book_menu(box,BOOK_SETUP,0);
        call(0x54f260,0,1,0,0);
    }else if(pressed&0x50){
        call(0x54ee98,box+12,pressed&0x50,0,0);
        call(0x548e24,box,0,0,0);
    }else if((pressed&PAD_A)&&row<book_count(book_view)){
        if(book_view==BOOK_PICKER){
            if(row&&book_skill_full(pick_row)){
                call(0x54f260,0,3,0,0);
                set_text(FIELD(Word,box,8),3,2,SA_FULL);
                return;
            }
            bool ok=book_set(pick_row,row);
            call(0x54f260,0,ok?6:3,0,0);
            if(ok)return_from_picker(box);
            else set_text(FIELD(Word,box,8),3,2,
                RISE_TEXT("设置保存失败，请重试。","Could not save settings. Please try again."));
        }else{
            unsigned option=book_option(book_view,row);
            if(option==BOOK_SKILLS){
                show_book_menu(box,BOOK_SKILL_LIST,0);
                call(0x54f260,0,1,0,0);
                return;
            }
            if(!book_editable(option)){
                call(0x54f260,0,3,0,0);
                return;
            }
            pick_row=option;
            show_book_menu(box,BOOK_PICKER,book_choice(option));
            call(0x54f260,0,1,0,0);
        }
    }
}

static Word open_menu(Word box, Word menu, Word down, Word flags)
{
    style_box = 0;
    book_art_hidden = false;
    Word result = native_open(box, menu, down, flags);
    menu_weapon=registered(player(PLAYER_RECORD));
    if (!installed || !menu_weapon || !menu || !down || FIELD(Word, box, 128) != 1 ||
        FIELD(Word, menu, 100) != menu_weapon->kind || !load_profiles()) return result;
    /* SDK configures its own rows inside native_open. Do not expand a
     * registered weapon's single row, or take over a full eight-row page.
     * Only SDK calls 54ee34 with page mode 3 after extending the list. The
     * older World menu leaves mode 0 and shares the seventh row with us. */
    unsigned total = FIELD(uint16_t, box, 32);
    if (total < STOCK_STYLES || total > 7) return result;
    rise_row = total == 7 && FIELD(Word, box, 40) == 3 ? 7 : STOCK_STYLES;
    style_box = box;
    edit_book = pick_row = 0;
    book_view = BOOK_CLOSED;
    pending_choice = false;
    refresh_list(box, true);
    book_art_panel(menu, rise_row > STOCK_STYLES || FIELD(uint8_t, box, 25) == rise_row);
    return result;
}

static void begin_confirmation(Word box, bool select_rise)
{
    pending_choice = select_rise;
    FIELD(uint8_t, box, 120) = 0;
    FIELD(Word, box, 128) = 2;
    call(0x54ecc0, box + 12, 0, 0, 0);
    call(0x54ecc0, box + 84, 0, 0, 0);
    call(0x54f260, 0, 1, 0, 0);
    call(0x54ecc0, box + 12, 1, 0, 0);
    call(0x54ecc0, box + 84, 1, 0, 0);
}

static Word tick_menu(Word box, Word b, Word c, Word d)
{
    if (!installed || box != style_box) return native_tick(box, b, c, d);
    unsigned state = FIELD(Word, box, 128);
    uint8_t row = FIELD(uint8_t, box, 25);
    Word menu = FIELD(Word, box, 4);
    if (state == 1) {
        Word pad = FIELD(Word, base, MENU_PAD);
        Word pressed = pad ? FIELD(Word, pad, PRESSED) : 0;
        bool selected = FIELD(Word, menu, 104) == 0 && selected_style();
        if (book_view != BOOK_CLOSED) {
            update_book_menu(box, pressed);
            return 1;
        }
        if ((pressed & (ACCEPT | SETTINGS)) && row == rise_row && selected) {
            show_book_menu(box, BOOK_PAGE, 0);
            call(0x54f260, 0, 1, 0, 0);
            return 1;
        }
        if ((pressed & ACCEPT) && (row == rise_row || (row == 0 && selected))) {
            begin_confirmation(box, row == rise_row);
            return 1;
        }
    }
    /* GU indexes a six-entry table while applying the choice. */
    if (state == 3 && row == rise_row) FIELD(uint8_t, box, 25) = 0;

    Word result = native_tick(box, b, c, d);
    unsigned next = FIELD(Word, box, 128);
    if (state == 3 && next == 4 && !select_style(pending_choice)) {
        pending_choice=false;
        call(0x54f260,0,3,0,0);
    }
    if (state == 4 && next == 5 && pending_choice && selected_style() &&
        FIELD(Word, menu, 100) == menu_weapon->kind) {
        /* Let GU finish applying Guild, then leave the Arts controller in
         * this same tick. A first selection opens the Red Scroll directly. */
        pending_choice = false;
        call(0x548f94, box, 1, 0, 0);
        edit_book = 0;
        show_book_menu(box, BOOK_PAGE, 0);
        return result;
    }
    if (next == 5 && next != state) {
        /* SDK-confirmed styles skip GU's apply phase. */
        if (state == 1 || state == 2) select_style(0);
        pending_choice = false;
        book_art_panel(menu, false);
        label_current(menu);
    }
    if (next == 1 && next != state) {
        pending_choice = false;
        refresh_list(box, false);
    }
    if (next == 1) {
        unsigned cursor = FIELD(uint8_t, box, 25);
        /* SDK navigation leaves the description of non-SDK extras untouched. */
        if (state == 1 && rise_row > STOCK_STYLES && cursor == rise_row && row != cursor)
            call(0x548e24, box, 0, 0, 0);
        book_art_panel(menu, rise_row > STOCK_STYLES || cursor == rise_row);
    }
    if (!next) {
        style_box = 0;
        book_view = BOOK_CLOSED;
        pending_choice = false;
    }
    return result;
}
static void install_menu(void){
    const struct { Word address,first,second; Call detour,*original; } menu_hooks[]={
        {0x6394b8,0xe92d48f0,0xe24dd008,describe,&native_description},
        {0x5490fc,0xe92d4ff0,0xe24dd004,tick_menu,&native_tick},
        {0x548b7c,0xe92d4ff0,0xe24dd014,open_menu,&native_open}
    };
    for(unsigned i=0;i<ARRAY_SIZE(menu_hooks);i++){
        if(!morph_weapon_entry(menu_hooks[i].address,menu_hooks[i].first,menu_hooks[i].second)){
            forge_log(2,"[rise-base] style menu incompatible, use the mod settings panel");
            return;
        }
    }
    for(unsigned i=0;i<ARRAY_SIZE(menu_hooks);i++){
        forge_hook_create((void*)(base+menu_hooks[i].address),(void*)menu_hooks[i].detour,(void**)menu_hooks[i].original);
        if(!*menu_hooks[i].original)return;
    }
    installed=true;
    forge_log(1,"[rise-base] style menu ready");
}
