// Guest draw commands use the softfp AAPCS. The native HUD uses screen pixels.
static const RmHudFrame *hud;
static uint32_t viewport;
static struct {int w,h,handle;uint32_t pixels;} tex[16];
static unsigned nt;
static float as_f(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static const char *span(uint32_t a,uint32_t end,char buf[512]){
    if(!a)return "";
    if(!end)return guest_str(a,buf);
    unsigned n=end>=a && end-a<512 ? end-a:0;
    if(transfer(a,buf,n,0))n=0;buf[n]=0;return buf;
}
static unsigned drawn;
#define U(n) ((n)<4?c->r[n]:LD32(c->sp+4*((n)-4)))
#define F(n) as_f(U(n))
#define COL(n) __builtin_bswap32(U(n))
static uint32_t ui_service(unsigned op,Cpu *c){
    uint32_t a=U(0),b=U(1),d=U(2),e=U(3);
    char buf[512];
    static unsigned group,option;
    switch(op){
    case svc_igCollapsingHeader_TreeNodeFlags:return 1;
    case svc_igBeginCombo:group=a;option=0;host->ui_text(host,guest_str(a,buf));return 1;
    case svc_igEndCombo:return 0;
    case svc_igSelectable_Bool:{
        char label[560];
        snprintf(label,sizeof label,"%s##sa%u_%u",guest_str(a,buf),group,option++);
        return host->ui_checkbox(host,label,b)!=0 && !b;
    }
    case svc_igTextUnformatted:host->ui_text(host,span(a,b,buf));return 0;
    case svc_igCheckbox:{
        int value=LD8(b)!=0,next=host->ui_checkbox(host,guest_str(a,buf),value);
        ST8(b,next!=0);return next!=value;
    }
    }
    if(!hud)return 0;
    switch(op){
    case svc_igGetMainViewport:return viewport;
    case svc_igGetForegroundDrawList_Nil:case svc_igGetFont:return 1;
    case svc_ImTextureData_ImTextureData:return nt<15?++nt:0;
    case svc_ImTextureData_Create:
        if(a<=nt&&d&&e&&d<=2048&&e<=2048){
            tex[a].w=d;tex[a].h=e;tex[a].pixels=host->guest_alloc(host,d*e*4);
        }break;
    case svc_ImTextureData_GetPixels:return a<=nt?tex[a].pixels:0;
    case svc_igRegisterUserTexture:
        if(a<=nt && tex[a].pixels){
            size_t n=tex[a].w*tex[a].h*4u;
            void *pixels=malloc(n);
            if(pixels&&!transfer(tex[a].pixels,pixels,n,0))
                tex[a].handle=host->ui_texture_raw(host,pixels,tex[a].w,tex[a].h);
            free(pixels);
            host->guest_free(host,tex[a].pixels);tex[a].pixels=0;
            host->log(host,tex[a].handle?1:3,tex[a].handle?"HUD atlas registered":"HUD atlas failed");
        }break;
    case svc_ImTextureData_destroy:
        if(a<=nt && tex[a].handle)host->ui_texture_destroy(tex[a].handle);
        if(a<=nt && tex[a].pixels)host->guest_free(host,tex[a].pixels);
        if(a==nt&&nt){memset(tex+a,0,sizeof *tex);nt--;}break;
    case svc_ImTextureData_GetTexRef:copy_mem(a,0,16,1);ST32(a,b);return a;
    case svc_ImDrawList_AddImage:
        if(d<=nt&&tex[d].handle){
            hud->image(tex[d].handle,F(6),F(7),F(8),F(9),F(10),F(11),F(12),F(13),COL(14));
            if(!drawn++)host->log(host,1,"HUD first atlas image");
        }break;
    case svc_ImDrawList_AddRectFilled:hud->rect(F(1),F(2),F(3),F(4),COL(5),F(6));break;
    case svc_ImDrawList_AddCircleFilled:hud->circle(F(1),F(2),F(3),COL(4));break;
    case svc_ImDrawList_AddTriangleFilled:hud->triangle(F(1),F(2),F(3),F(4),F(5),F(6),COL(7));break;
    case svc_ImDrawList_AddText_FontPtr:hud->text(F(3),F(4),F(2),COL(5),span(U(6),U(7),buf));break;
    case svc_ImFont_CalcTextSizeA:{
        float extent[2];hud->measure(F(2),span(U(5),U(6),buf),extent,extent+1);
        transfer(a,extent,8,1);return a;
    }
    }
    return 0;
}
static void draw_cb(const RmHostApi *api,void *user,const RmHudFrame *frame){
    if(!ready)return;
    menu_open=frame->menu_open;
    hud=frame;
    api->guest_write_bytes(api,viewport+16,&frame->width,8);
    if(api->guest_exec(api,base_arm+ENTRY_render,NULL,0,NULL)){
        static int once;if(!once++)api->log(api,3,api->last_error(api));
    }
    hud=NULL;
}
static int panel;
static void editor(const RmHostApi *api,void *user){
    if(ready)api->guest_exec(api,base_arm+ENTRY_sa_editor,NULL,0,NULL);
}
static void open_editor(const RmHostApi *api,void *user){
    if(panel)api->ui_panel_remove(api,panel);
    api->ui_panel_add(api,"Rise Switch Axe",editor,NULL,&panel);
}
static int setup_hud(const RmHostApi *api,RmHudAddFn add){
    RmHudSpec spec={sizeof spec,1,draw_cb,NULL};
    int h;
    viewport=api->guest_alloc(api,24);
    if(!viewport || !add || add(api,&spec,&h))return -1;
    return api->setting_action(api,"sa_settings","mods","Rise Switch Axe","Skills, scrolls and controls",open_editor,NULL)<1?-1:0;
}

