/* Shared scroll, guide and gauges. Each plugin owns its texture and character settings. */
typedef struct { Word id, flags; Vec2 pos, size; } Viewport;
extern const Viewport *igGetMainViewport(void);
extern void *igGetFont(void);
extern void *igGetForegroundDrawList_Nil(void);
extern void ImDrawList_AddRectFilled(void *, Vec2, Vec2, Word, float, Word);
extern void ImDrawList_AddText_FontPtr(void *, void *, float, Vec2, Word, const char *, const char *, float, const void *);
#ifdef RISE_LS_ITEMS
extern const char *ml_ls_book_label(unsigned page,unsigned row);
static unsigned ls_wire_hud=0xffffff;
#endif
static unsigned scroll_hud;
#include "std_scroll_tiles.h"
enum ScrollGuide { GUIDE_HIDDEN, GUIDE_WEAPON, GUIDE_SILKBIND, GUIDE_FIELD };
static struct {
    Word actor;
    float entrance, remaining;
    enum ScrollGuide guide;
    bool modifier, book;
    bool button_hints;
#ifndef RISE_LS_ITEMS
    const char *morph_command;
#endif
} scroll_hud_view;
typedef struct { void *data; uint64_t id; } TextureRef;
extern void *ImTextureData_ImTextureData(void);
extern void ImTextureData_Create(void *, int, int, int);
extern unsigned char *ImTextureData_GetPixels(void *);
extern void ImTextureData_destroy(void *);
extern void igRegisterUserTexture(void *);
extern TextureRef ImTextureData_GetTexRef(void *);
extern void ImDrawList_AddImage(void *, TextureRef, Vec2, Vec2, Vec2, Vec2, Word);
#ifdef RISE_LS_ITEMS
#include "gu_item_icons.inc"
#endif
static void *scroll_texture;
static const char *guide_names[3];
static bool guide_ready[3];
extern Vec2 ImFont_CalcTextSizeA(void *, float, float, float, const char *, const char *, const char **);

static void draw_pad_chord(void *draw, void *font, TextureRef texture, const unsigned *glyphs,
    unsigned count, float cx, float cy, float size, Word color)
{
    float gap = size * .56f;
    float left = cx - (count * size + (count - 1) * gap) * .5f;
    for (unsigned i = 0; i < count; ++i) {
        const float *uv = scroll_uv[5 + glyphs[i]];
        ImDrawList_AddImage(draw, texture, (Vec2){left, cy-size*.5f}, (Vec2){left+size, cy+size*.5f},
            (Vec2){uv[0], uv[1]}, (Vec2){uv[2], uv[3]}, color);
        if (i + 1 < count)
            ImDrawList_AddText_FontPtr(draw, font, size * .8f, (Vec2){left+size, cy-size*.4f},
                color, "+", 0, 0.f, 0);
        left += size + gap;
    }
}

struct ScrollText { const char *fly; float width, prefix, advance; };

static struct ScrollText measure_scroll_text(void *font, const char *text, float size)
{
    const char *glyph = text;
    while (*glyph && !((unsigned char)glyph[0]==0xe7 && (unsigned char)glyph[1]==0xbf &&
                       (unsigned char)glyph[2]==0x94)) ++glyph; /* 翔, U+7FD4 */
    if (!*glyph)
        return (struct ScrollText){.width=ImFont_CalcTextSizeA(font,size,4096.f,0.f,text,0,0).x};
    float prefix = ImFont_CalcTextSizeA(font,size,4096.f,0.f,text,glyph,0).x;
    float advance = ImFont_CalcTextSizeA(font,size,4096.f,0.f,RISE_TEXT("飞","M"),0,0).x;
    float tail = ImFont_CalcTextSizeA(font,size,4096.f,0.f,glyph+3,0,0).x;
    return (struct ScrollText){glyph, prefix+advance+tail, prefix, advance};
}

static const Vec2 scroll_text_passes[] = {
    {-1.f,0.f}, {1.f,0.f}, {0.f,-1.f}, {0.f,1.f}, {0.f,0.f},
};

static void draw_scroll_text(void *draw, void *font, const char *text, struct ScrollText metrics,
    Vec2 centre, float size, Word color)
{
    Vec2 origin = {centre.x-metrics.width*.5f,centre.y-size*.5f};
    for (unsigned i=0;i<sizeof(scroll_text_passes)/sizeof(*scroll_text_passes);++i) {
        Word tint = i>=4 ? color : (color & 0xff000000)|0x101010;
        Vec2 p={origin.x+scroll_text_passes[i].x,origin.y+scroll_text_passes[i].y};
        if (metrics.fly) {
            ImDrawList_AddText_FontPtr(draw,font,size,p,tint,text,metrics.fly,0.f,0);
            float x=p.x+metrics.prefix,y=centre.y-metrics.advance*.5f+scroll_text_passes[i].y;
            const float *uv=scroll_uv[10];
            ImDrawList_AddImage(draw,ImTextureData_GetTexRef(scroll_texture),(Vec2){x,y},
                (Vec2){x+metrics.advance,y+metrics.advance},(Vec2){uv[0],uv[1]},(Vec2){uv[2],uv[3]},tint);
            p.x=x+metrics.advance;
            ImDrawList_AddText_FontPtr(draw,font,size,p,tint,metrics.fly+3,0,0.f,0);
            continue;
        }
        ImDrawList_AddText_FontPtr(draw,font,size,p,tint,text,0,0.f,0);
    }
}

static void draw_hint_back(void *draw, Vec2 centre, float width, float height, float scale)
{
    const float half_w = width * .5f + 9.f * scale;
    const float half_h = height * .5f + 4.f * scale;
    const Word alpha = (Word)(176.f * scroll_hud_view.entrance / SCROLL_FADE_FRAMES) << 24;
    /* Use the sampled charcoal tone with a locally drawn plate. */
    ImDrawList_AddRectFilled(draw, (Vec2){centre.x-half_w, centre.y-half_h},
        (Vec2){centre.x+half_w, centre.y+half_h}, alpha | 0x212121, 4.f*scale, 0);
}

static void draw_scroll_guide(void *draw, void *font, TextureRef texture, float cx, float cy, float scale)
{
    static const unsigned buttons[][2] = {{1}, {1,2}, {2}};
    const char *const *weapon_commands = base_commands;
    if (scroll_hud_view.guide == GUIDE_HIDDEN) return;
    Word alpha = (Word)(255.f * scroll_hud_view.entrance / SCROLL_FADE_FRAMES) << 24;
    float name_size = scale > 13.f/27.f ? 27.f*scale : 13.f;
    float command_size = scale > 12.f/21.f ? 21.f*scale : 12.f;
    for (unsigned i = 0; i < 3; ++i) {
        if (scroll_hud_view.guide == GUIDE_WEAPON && !weapon_commands[i]) continue;
        Word color = alpha | (guide_ready[i] ? 0xffffff : 0xb0b0b0);
        Vec2 chord = {cx + scroll_guide_pos[i][0].x*scale, cy + scroll_guide_pos[i][0].y*scale};
        Vec2 name = {cx + scroll_guide_pos[i][1].x*scale, cy + scroll_guide_pos[i][1].y*scale};
        float name_size_for_column=name_size, command_size_for_column=command_size;
        bool weapon = scroll_hud_view.guide == GUIDE_WEAPON;
        struct ScrollText command_text = weapon ? measure_scroll_text(font, weapon_commands[i], command_size) :
            (struct ScrollText){.width=(i == 1 ? 82.f : 32.f) * scale};
        struct ScrollText name_text = measure_scroll_text(font, guide_names[i], name_size);
        const float available=(scroll_guide_pos[2][1].x-scroll_guide_pos[0][1].x-20.f)*scale;
        if(available>0.f && name_text.width>available){
            name_size_for_column*=available/name_text.width;
            name_text=measure_scroll_text(font,guide_names[i],name_size_for_column);
        }
        if(weapon && available>0.f && command_text.width>available){
            command_size_for_column*=available/command_text.width;
            command_text=measure_scroll_text(font,weapon_commands[i],command_size_for_column);
        }
        draw_hint_back(draw, chord, command_text.width, weapon ? command_size_for_column : 32.f*scale, scale);
        draw_hint_back(draw, name, name_text.width, name_size_for_column, scale);
        if (weapon)
            draw_scroll_text(draw, font, weapon_commands[i], command_text, chord, command_size_for_column, color);
        else
            draw_pad_chord(draw, font, texture, buttons[i], i == 1 ? 2 : 1, chord.x, chord.y, 32.f*scale, color);
        draw_scroll_text(draw, font, guide_names[i], name_text, name, name_size_for_column, color);
    }
}

extern void ImDrawList_AddCircleFilled(void *, Vec2, float, Word, int);
extern void ImDrawList_AddTriangleFilled(void *, Vec2, Vec2, Vec2, Word);
extern void ImDrawList_AddConcavePolyFilled(void *, const Vec2 *, int, Word);

static float hud_wire_fill(unsigned i)
{
#ifdef RISE_LS_ITEMS
    return ((ls_wire_hud >> (8*i)) & 255) / 255.f;
#else
    if (book_session.remaining[i] <= 0.f) return 1.f;
    if (book_session.remaining[i] >= book_session.duration[i]) return 0.f;
    return 1.f - book_session.remaining[i] / book_session.duration[i];
#endif
}

static void draw_wirebugs(void *draw, TextureRef texture, float cx, float cy, float scale)
{
    _Static_assert(sizeof(wire_centres) / sizeof(*wire_centres) == WIREBUG_COUNT, "wirebug HUD layout");
    for (unsigned i = 0; i < WIREBUG_COUNT; ++i) {
        float fill = hud_wire_fill(i);
        bool ready = fill >= 1.f;
        float x = cx + (wire_centres[i] - scroll_anchor.x) * scale;
        float y = cy + (wire_anchor_y - scroll_anchor.y) * scale;
        float half_w = (ready ? 25.f : 14.f)*scale;
        float half_h = (ready ? 21.f : 14.f)*scale;
        if (ready) y -= 4.f*scale;
        else {
            ImDrawList_AddCircleFilled(draw, (Vec2){x,y}, 13.f*scale, 0xc8202020, 24);
            float angle = 65536.f * fill;
            Vec2 prev = {x,y-12.5f*scale};
            for (unsigned j = 1; j <= 24; ++j) {
                uint16_t a = (unsigned)(angle*j/24.f);
                Vec2 next = {x + hopper_sine(a)*12.5f*scale, y - hopper_sine(a + 16384u)*12.5f*scale};
                ImDrawList_AddTriangleFilled(draw, (Vec2){x,y}, prev, next, 0xffb8f3b9);
                prev = next;
            }
        }
        const float *uv = scroll_uv[ready ? 8 : 9];
        ImDrawList_AddImage(draw, texture, (Vec2){x-half_w,y-half_h}, (Vec2){x+half_w,y+half_h},
            (Vec2){uv[0],uv[1]}, (Vec2){uv[2],uv[3]}, 0xffffffff);
    }
}

static void load_item_hud_texture(void)
{
    if (!scroll_texture) {
        scroll_texture = ImTextureData_ImTextureData();
        if (!scroll_texture) return;
        ImTextureData_Create(scroll_texture, 0, SCROLL_WIDTH, SCROLL_HEIGHT);
        unsigned char *pixels = ImTextureData_GetPixels(scroll_texture);
        if (!pixels) {
            ImTextureData_destroy(scroll_texture);
            scroll_texture = 0;
            return;
        }
        /* ImGui owns this RGBA buffer. Fill it once on texture creation. */
        for (unsigned i = 0; i < sizeof(scroll_indices) / sizeof(*scroll_indices); ++i) {
            const unsigned char *tile = scroll_tiles[scroll_indices[i]];
            for (unsigned k = 0; k < 32; ++k) pixels[32 * i + k] = tile[k];
        }
        igRegisterUserTexture(scroll_texture);
    }
}

static void draw_scroll_icon(void *draw, void *font, const Viewport *view)
{
    load_item_hud_texture();
    if (!scroll_texture) return;
    TextureRef texture = ImTextureData_GetTexRef(scroll_texture);
    float scale = view->size.y / 1080.f;
    float cx = view->pos.x + view->size.x * 0.5f + (scroll_anchor.x - 960.f) * scale;
    /* Keep the book, commands and Wirebugs together. At 1080p the lowest
     * ready icon ends at y=1063, leaving 17 pixels below the group. */
    float cy = view->pos.y + (scroll_anchor.y + 32.f) * scale;
    draw_wirebugs(draw, texture, cx, cy, scale);
    if (scroll_hud_view.book) {
        float opacity = scroll_hud_view.entrance / SCROLL_FADE_FRAMES;
        unsigned frame = scroll_hud_age < 11.f ? (unsigned)scroll_hud_age : 11;
        const struct ScrollLayer *layers = scroll_layers[scroll_hud == 2][frame];
        for (unsigned i = 0; i < 5; ++i) {
            Word alpha = (Word)(layers[i].alpha * opacity);
            if (!alpha || layers[i].size <= 0.f) continue;
            float half = layers[i].size * scale * 0.5f;
            const float *uv = scroll_uv[i];
            ImDrawList_AddImage(draw, texture, (Vec2){cx-half, cy-half}, (Vec2){cx+half, cy+half},
                (Vec2){uv[0], uv[1]}, (Vec2){uv[2], uv[3]}, 0xffffff | (alpha << 24));
        }
        static const unsigned modifier[] = {0}, chord[] = {1,2};
        bool wire = scroll_hud_view.modifier;
        Vec2 pos = wire ? scroll_chord_pos : scroll_modifier_pos;
        if (scroll_hud_view.button_hints) {
            Vec2 hint = {cx+pos.x*scale, cy+pos.y*scale};
            draw_hint_back(draw, hint, (wire ? 46.1f : 18.f)*scale, 18.f*scale, scale);
            draw_pad_chord(draw, font, texture, wire ? chord : modifier, wire ? 2 : 1, hint.x,
                           hint.y, 18.f*scale, 0xffffff | ((Word)(255.f*opacity) << 24));
        }
    }
    draw_scroll_guide(draw, font, texture, cx, cy, scale);
}

#ifdef RISE_LS_ITEMS
#include "radial_overlay.inc"
#endif
#if !defined(RISE_LS_ITEMS) && !defined(RISE_CB_METER)
#include "../rise_switch_axe/meter.inc"
EXPORT void forge_onImGuiFreeRender(void)
{
    if (!scroll_hud && !sa_meter_visible()) return;
    const Viewport *view = igGetMainViewport();
    void *draw = igGetForegroundDrawList_Nil();
    void *font = igGetFont();
    if (!view || !draw || !font || view->size.y < 100.f) return;
    if (scroll_hud) draw_scroll_icon(draw, font, view);
    sa_draw_meter(draw, view);
}
#endif

