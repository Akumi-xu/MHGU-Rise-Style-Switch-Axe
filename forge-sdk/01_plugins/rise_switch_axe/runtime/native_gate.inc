/* Local GU weapon starter runs before the imported animation callback.
 * Filter the sword-only visual channel here; damage, generic contact,
 * other actors and other actions still go through the original path. */
static Call blade_next;
static bool field_valid(void);
#ifdef SA_EFX_TRACE
static Call pel_next;
static Word sa_audit_pel(Word a,Word bank,Word group,Word id){
    if(a&&a==av.actor&&ctx.actor==a&&bank&&bank==FIELD(Word,a,0x3304)){
        forge_log(1,"[sa-pel] owned group=%u id=%u act=%u/%u mot=%u f=%u",group,id,
            FIELD(uint16_t,a,0x2506),FIELD(uint16_t,a,0x250a),av.mid,(unsigned)av.f);
    }
    return pel_next(a,bank,group,id);
}
#endif
static Word sa_owned_sword_visual(Word a,Word kind,Word c,Word d){
    if(!kind&&a&&a==av.actor&&field_valid()&&FIELD(uint16_t,a,0x2506)==16){
        unsigned action=FIELD(uint16_t,a,0x250a);
        if(action==5||action==38||action==19||action==20||action==41){
#ifdef SA_EFX_TRACE
            forge_log(1,"[sa-pel] blocked sword act=16/%u clip=%u",action,FIELD(uint16_t,a,0x4b4));
#endif
            return 0;
        }
    }
    return blade_next(a,kind,c,d);
}
static void install_sa_visual_gate(void){
#ifdef SA_EFX_TRACE
    if(cb_renderer(0x282548,0xe92d4010,0xe24dd008,0xe59d4014,0xe58d4004))
        forge_hook_create((void*)(base+0x282548),(void*)sa_audit_pel,(void**)&pel_next);
#endif
    if(cb_renderer(0x11a72bc,0xe92d4c70,0xe28db010,0xe24dd0f8,0xe7c3d01f))
        forge_hook_create((void*)(base+0x11a72bc),(void*)sa_owned_sword_visual,(void**)&blade_next);
    if(!blade_next)forge_log(2,"[rise-sa] native sword visual gate unavailable");
#ifdef SA_EFX_TRACE
    forge_log(1,"[sa-pel] audit pel=%u blade=%u",!!pel_next,!!blade_next);
#endif
}
