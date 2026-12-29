#include "sa_runtime.inc"
EXPORT unsigned init(void){
    forge_onInit();
    forge_onUpdate(0.f);
    if(!registry[8])return 0;
    forge_onUpdate(0.f);
    return native_floor && native_axe_input && arts_ready;
}
EXPORT void update(void){forge_onUpdate(0.f);}
EXPORT void render(void){forge_onImGuiFreeRender();}
EXPORT void sa_editor(void){forge_onImGuiRender();}

/* The shared pad reader has already handled native shoulder swaps. */
bool sa_split_draw(void){return (ctx.options&SPLIT)!=0;}

/* Use update_walk's actual style, pad and sprint mapping. */
bool sa_plain_run(Word a,bool sprint){
    if(!combat_active(a)||scroll_menu_open()||forge_graphics_isMenuOpen())return false;
    Word pad=gameplay_pad();
    if(!pad)return false;
    Word held=FIELD(Word,pad,PAD_HELD),keys=held|FIELD(Word,pad,PAD_PRESSED);
    Word trigger=(ctx.options&SPLIT)||!native_swapped()?PAD_R:PAD_ZR;
    return !(keys&(0xfff0u&~trigger))&&!!(held&trigger)==sprint;
}
