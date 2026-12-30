/* Draw the Sunbreak state from a gameplay snapshot. The native HUD callbacks
 * request this meter only if GU would have drawn hud11_s_axe in this frame. */
struct SaMeterRect {float x,y,w,h;Word color;};
struct SaMeterLayer {float x,y,w,h,u,v,u2,v2;Word color;};
#include "sa_meter.h"
static Word sa_meter_ready,sa_meter_requested;
static bool sa_meter_visible(void){
    return __atomic_load_n(&sa_meter_requested,__ATOMIC_ACQUIRE);
}
struct MeterCanvas {void *draw; TextureRef atlas;float x,y,k;};
static void sa_sprite(const struct MeterCanvas *c,const struct SaMeterLayer *l,Word tint,float amount){
    if(!(amount>0.f))return;
    if(amount>1.f)amount=1.f;
    Vec2 a={c->x+l->x*c->k,c->y+l->y*c->k};
    Vec2 b={a.x+l->w*c->k*amount,a.y+l->h*c->k};
    ImDrawList_AddImage(c->draw,c->atlas,a,b,(Vec2){l->u,l->v},
        (Vec2){l->u+(l->u2-l->u)*amount,l->v2},tint);
}
static void sa_bar(const struct MeterCanvas *c,const struct SaMeterRect *r,Word tint,float amount){
    if(!(amount>0.f))return;
    Vec2 a={c->x+r->x*c->k,c->y+r->y*c->k};
    ImDrawList_AddRectFilled(c->draw,a,(Vec2){a.x+r->w*c->k*amount,a.y+r->h*c->k},tint,0.f,0);
}
static void sa_draw_meter(void *draw,const Viewport *view){
    __atomic_store_n(&sa_meter_ready,scroll_texture!=0,__ATOMIC_RELEASE);
    if(!scroll_texture||!__atomic_exchange_n(&sa_meter_requested,0,__ATOMIC_ACQ_REL))return;
    struct SaHud h=sa_hud;
    if(!h.live||!h.limit||h.sword>100)return;
    /* Keep GU's sharpness and name clear. Use the same safe 16:9 area as
     * the clock on wide screens and scale both axes equally. */
    float scale=view->size.y/540.f;
    if(view->size.x<960.f*scale)scale=view->size.x/960.f;
    float left=view->pos.x+(view->size.x-960.f*scale)*.5f;
    struct MeterCanvas c={draw,ImTextureData_GetTexRef(scroll_texture),
        left+82.f*scale,view->pos.y+48.f*scale,.62f*scale};
    unsigned active=h.high>0.f;
    float level=active?1.f:(float)h.charge/h.limit;
    if(level>1.f)level=1.f;
    sa_sprite(&c,&sa_base,sa_base.color,1);
    if(level>0.f){
        float edge=(sa_rim.x+level*sa_rim.w-sa_mask.x)/sa_mask.w;
        if(h.assist>0.f)sa_sprite(&c,&sa_gold,0xffffffffu,edge);
        else sa_sprite(&c,&sa_mask,sa_rim.color,edge);
    }
    /* Full sword silhouette is visible in both stances in the MR recording. */
    sa_sprite(&c,&sa_blade,sa_blade.color,1);
    sa_sprite(&c,&sa_axe,sa_axe.color,1);
    sa_bar(&c,&sa_bed,sa_bed.color,1);
    Word tint=h.sword>35?sa_fuel.color:sa_low[0];
    if(h.free_sword>0.f)tint=sa_flash[(unsigned)(400.f-h.free_sword)%ARRAY_SIZE(sa_flash)];
    sa_bar(&c,&sa_fuel,tint,.01f*h.sword);
    sa_sprite(&c,&sa_left,sa_left.color,1);
    sa_sprite(&c,&sa_center,sa_center.color,1);
    sa_sprite(&c,&sa_right,sa_right.color,1);
    sa_sprite(&c,&sa_point,sa_point.color,1);
    if(h.assist>0.f)
        sa_sprite(&c,&sa_arrows,sa_buff[(unsigned)(7200.f-h.assist)%ARRAY_SIZE(sa_buff)],1);
    if(active){
        Word glow=h.high<=300.f?sa_warn[(unsigned)(300.f-h.high)%ARRAY_SIZE(sa_warn)]:
                               sa_amp[(unsigned)(5400.f-h.high)%ARRAY_SIZE(sa_amp)];
        sa_sprite(&c,&sa_halo,glow,1);
    }
#ifdef SA_PROBE
    static unsigned before=0xffffffff;
    unsigned state=(active|(h.assist>0.f?2:0)|(h.free_sword>0.f?4:0)|
                   (h.sword<=35?8:0)|(active&&h.high<=300.f?16:0));
    if(before!=state){
        forge_log(1,"[meter] state=%u sword=%u charge=%u limit=%u high=%u assist=%u free=%u",
            state,h.sword,h.charge,h.limit,(unsigned)h.high,(unsigned)h.assist,(unsigned)h.free_sword);
        before=state;
    }
#endif
}
