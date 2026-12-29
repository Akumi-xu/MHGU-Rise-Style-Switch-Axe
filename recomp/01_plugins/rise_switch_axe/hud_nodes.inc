/* Filter only the local hud11_s_axe. An inline language prefix precedes the
 * path. No quest GUI ARC, per-language markers or global texture patches. */
typedef void (*SaGuiDraw)(Word,Word);
static SaGuiDraw sa_gui_poly,sa_gui_image;
static bool sa_hud_node(Word node){
    if(!node||!active||!sa_hud.live||!sa_gui_poly||!sa_gui_image||
       !__atomic_load_n(&sa_meter_ready,__ATOMIC_ACQUIRE))return false;
    Word owner=FIELD(Word,node,0x78);
    if(!owner||!FIELD(Word,owner,0x64)||FIELD(uint8_t,owner,12)!='G'||
       !wire_path_matches(owner+3,"/GUI/01_quest/hud/hud11_s_axe"))return false;
    __atomic_store_n(&sa_meter_requested,1,__ATOMIC_RELEASE);
    return true;
}
static void sa_polygon(Word node,Word context){
    if(!sa_hud_node(node))sa_gui_poly(node,context);
}
static void sa_image(Word node,Word context){
    if(!sa_hud_node(node))sa_gui_image(node,context);
}
static void install_sa_meter(void){
    if(morph_weapon_entry(0xa4e7b4,0xe92d4ff0,0xe24dd004))
        forge_hook_create((void*)(base+0xa4e7b4),(void*)sa_polygon,(void**)&sa_gui_poly);
    if(morph_weapon_entry(0xa4fc9c,0xe92d47f0,0xe24dd008))
        forge_hook_create((void*)(base+0xa4fc9c),(void*)sa_image,(void**)&sa_gui_image);
    if(!sa_gui_image||!sa_gui_poly)forge_log(2,"[rise-sa] meter incompatible, GU retained");
}
