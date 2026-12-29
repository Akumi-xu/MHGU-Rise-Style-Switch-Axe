/* Like Rise LS, translate the local hunter's shoulders only for the duration
 * of the native reader. Never edit Recomp actions or the global pad sample. */
enum {HUNTER_JOY=0x6b9c,HUNTER_R=0x40,HUNTER_ZR=0x800,HUNTER_WEAPON_R=0x8000,JOY_L=0x400,BUTTON_Y=0x10};
struct HunterJoy { Word held, previous, pressed, released; };
static Call native_axe_input;
static Word input_actor, last_mapped;
static bool dash_sheathe;

/* Consumed once by forge_onUpdate, including in native control mode. */
static Word sampled_actor;
static Word axe_input(Word actor, Word b, Word c, Word d)
{
    if(actor==ctx.actor&&active)sampled_actor=actor;
    Word pad = FIELD(Word, base, PAD_SINGLETON);
    Word physical = gameplay_pad();
    if (!pad || !physical || !combat_active(actor) || scroll_menu_open() || forge_graphics_isMenuOpen()) {
        if (input_actor == actor) input_actor = 0;
        return native_axe_input(actor, b, c, d);
    }

    struct HunterJoy *joy = (struct HunterJoy *)(uintptr_t)(pad + HUNTER_JOY);
    const struct HunterJoy raw = *joy;
    bool split=(ctx.options&SPLIT)!=0;
    bool drawn=FIELD(uint8_t,actor,DRAWN)&1;
    /* Preserve native sprint and draw chords while the weapon is stowed. */
    if(!split&&!drawn){
        input_actor=0;
        return native_axe_input(actor,b,c,d);
    }
    static bool last_split;
    if (input_actor != actor || split!=last_split) {
        last_split=split;
        input_actor = actor;
        last_mapped = 0;
        dash_sheathe = false;
    }
    Word buttons=FIELD(Word,physical,PAD_HELD), presses=FIELD(Word,physical,PAD_PRESSED);
    Word dash=native_swapped()?HUNTER_ZR:HUNTER_R;
    Word weapon=weapon_pad(ctx.options);
    Word shoulders=HUNTER_R|HUNTER_ZR|HUNTER_WEAPON_R;
    bool busy=(raw.held&JOY_L)||(buttons&(PAD_L|PAD_ZL));
    unsigned n=FIELD(uint16_t,actor,ACTION_NO);
    bool sheathing=FIELD(uint16_t,actor,ACTION_GROUP)==1&&(n==2||n==3||n==161);
    if (!split||!drawn||busy||sheathing||!(buttons&PAD_R)||(buttons&PAD_ZR)) dash_sheathe=false;
    else if(presses&PAD_R) dash_sheathe=true;
    Word mapped=raw.held&~shoulders, edge=raw.pressed&~shoulders;
    if(!drawn&&(buttons&PAD_R)){
        mapped|=dash;
        if(presses&PAD_R)edge|=dash;
    }
    if(drawn&&!busy&&(buttons&weapon)){
        mapped|=dash|HUNTER_WEAPON_R;
        if(presses&weapon)edge|=dash|HUNTER_WEAPON_R;
    }
    if(dash_sheathe&&!(buttons&(PAD_X|PAD_A|PAD_B))){
        mapped|=BUTTON_Y;
        if(!(last_mapped&BUTTON_Y))edge|=BUTTON_Y;
    }
    Word managed=shoulders|BUTTON_Y;
    Word prior=(raw.previous&~managed)|last_mapped;
    last_mapped=mapped&managed;
    joy->held=mapped;
    joy->previous=prior;
    joy->pressed=edge;
    joy->released=(raw.released&~managed)|(prior&~mapped&managed);
    Word result=native_axe_input(actor,b,c,d);
    *joy=raw;
    if(split&&!drawn&&!busy&&(presses&PAD_ZR)&&scroll_idle(actor)&&!FIELD(uint8_t,actor,PHYSICS_MODE))
        request_action(actor,16,sa_ground_draw_action(actor));
    return result;
}

/* Custom attacks consume physical edges outside the native reader. */
static Word combat_keys(Word a,Word pad,unsigned offset){
    Word keys=FIELD(Word,pad,offset);
    if(!(ctx.options&SPLIT))return keys&(~(PAD_R|PAD_ZR)|weapon_pad(ctx.options));
    if(!(keys&PAD_R))return keys;
    Word held=FIELD(Word,pad,PAD_HELD);
    if((FIELD(uint8_t,a,DRAWN)&1)&&!(held&(PAD_L|PAD_ZL|PAD_ZR|PAD_X|PAD_A|PAD_B))&&
       (offset==PAD_PRESSED||dash_sheathe))keys|=PAD_Y;
    return keys&~PAD_R;
}

static void install_axe_input(void)
{
    Word address = base + 0x2a79cc;
    Word first = FIELD(Word, address, 0), second = FIELD(Word, address, 4);
    bool original = first == 0xe92d4ff0 && second == 0xe24dd014;
    bool chained = first == 0xe51ff004 && second && !(second & 3) &&
        FIELD(Word, address, 8) == 0xe1a04000 && FIELD(Word, address, 12) == 0xe59f05f0;
    if (original || chained)
        forge_hook_create((void *)(uintptr_t)address, (void *)axe_input, (void **)&native_axe_input);
    forge_log(native_axe_input ? 1 : 3, "[rise-sa] scroll controls %s",
        native_axe_input ? "ready" : "hook unavailable");
}
