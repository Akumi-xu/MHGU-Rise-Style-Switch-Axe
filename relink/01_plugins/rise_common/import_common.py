"""Only import the shared movement branches. GU and the weapon own ground follow-ups."""
from pathlib import Path
CB=Path(__file__).resolve().parents[1]/'rise_charge_blade'
SHARED=CB.parent/'rise_shared_wire'

def segment(name,start,stop=None):
    text=(CB/(name+'.inc')).read_text(encoding='utf8')
    a=text.index(start)
    return text[a:text.index(stop,a) if stop else None]

def functions(name,names):
    text=(CB/(name+'.inc')).read_text(encoding='utf8')
    import re
    out=''
    for fn in names.split():
        m,=re.finditer(r'^static [\w ]+ '+fn+r'\([^;\n]*\)\n\{',text,re.M)
        out+=text[m.start():text.index('\n}',m.end())+2]+'\n\n'
    return out

def generate(out):
    def emit(name,text):
        (out/name).write_text(text.replace('[rise-cb]', '[rise-base]'),encoding='utf8')
    emit('physics.inc',functions('counter','gameplay_pad art_modifier_held contains_motion_set is_action')+
         functions('advance','input_heading face_heading set_main_motion_rate')+
         functions('air','stop_air_motion')+
         functions('hopper','hopper_grounded hopper_sine hopper_impulse_toward hopper_impulse')+
         functions('field_slope','field_atan')+functions('swap','scroll_menu_open'))
    def travel(a,b=None):return segment('wiredash',a,b)
    src=travel('#include "wire_wait_data.h"','static bool wire_air_carries_back_mount(')
    src+=travel('static bool dash_airborne(','static bool leaving_wire_landing_for_gait(')
    src+=travel('static bool wire_uses_fast_landing(','static void leave_wire_landing(')
    # This branch is also shared by the standalone weapons. Keep this
    # plugin's log prefix distinct without editing their build inputs.
    src=src.replace('#include "../rise_shared_wire/wirefall_start.inc"',
                    (SHARED/'wirefall_start.inc').read_text(encoding='utf8'))
    # Ground/air casts own different Cmd 21 and 22 draw windows on SA.
    src+='#include "landing.inc"\n'+travel('static bool start_wire_dodge(', 'static bool update_wire_air_commands(')
    src+='#include "travel_air.inc"\n'+travel('static void update_wiredash(')
    # During SA wirefall R is a sprint input, including taps buffered before F30.
    # Keep X and the separate ZR draw, and leave ordinary wiredashes alone.
    flight='update_wirefall_flight(actor, frame, pressed, held);'
    if src.count(flight)!=1:raise ValueError('Wirefall dispatch changed')
    src=src.replace(flight,'update_wirefall_flight(actor, frame, pressed & ~PAD_R, held);')
    emit('travel.inc',src)
    hud,update=(SHARED/'scroll_hud.inc').read_text(encoding='utf8').split('static void update_scroll_hud(')
    # Preserve the common LS/CB actor, fade, visibility and release timer.
    # SA has its own flags and no radial input owner or CB counter state.
    prefix=update[update.index('{')+1:update.index('    const struct BookRow *labels')]
    prefix=prefix.removesuffix('#ifndef RISE_LS_ITEMS\n')
    for line in ('    if (!counter_ready) return;', '    if (book_session.actor != actor) return;'):
        block='#ifndef RISE_LS_ITEMS\n'+line+'\n#endif\n'
        if prefix.count(block)!=1:raise ValueError('Shared HUD readiness changed')
        prefix=prefix.replace(block,'')
    prefix=prefix.replace('scroll_menu_open() || forge_graphics_isMenuOpen() || radial_owns_input(actor)','menu')
    prefix=prefix.replace('    struct ScrollHudOptions options = scroll_hud_options(book_character());','')
    prefix=prefix.replace('options.visible','flags').replace('SCROLL_HUD_BOOK','BOOK').replace('SCROLL_HUD_SKILLS','HINT')
    # SA has one persistent hint toggle. Omit the shared countdown entirely.
    start=prefix.index('    if (!drawn || !(flags & HINT) || !options.dynamic_skills)')
    end=prefix.index('    if (!drawn && !modifier)',start)
    prefix=prefix[:start]+'    if (!(flags & HINT)) return;\n'+prefix[end:]
    prefix=prefix.replace('    bool changed = modifier != scroll_hud_view.modifier;', '')
    emit('guide_state.inc',prefix)
    # Inherit the complete LS/CB HUD layout, including the shared vertical offset.
    # Match LS: a queued second wirebug has no visible fill yet.
    fill='    return 1.f - book_session.remaining[i] / book_session.duration[i];'
    if hud.count(fill)!=1:raise ValueError('Shared wire fill changed')
    hud=hud.replace(fill,'    if (book_session.remaining[i] >= book_session.duration[i]) return 0.f;\n'+fill)
    hook='    draw_scroll_icon(draw, font, view);'
    if hud.count(hook)!=1:raise ValueError('SA meter anchor changed')
    hud=hud.replace('EXPORT void forge_onImGuiFreeRender', '#include "../rise_switch_axe/meter.inc"\nEXPORT void forge_onImGuiFreeRender')
    hud=hud.replace('if (!scroll_hud) return;', 'if (!scroll_hud && !sa_meter_visible()) return;')
    hud=hud.replace(hook,'    if (scroll_hud) draw_scroll_icon(draw, font, view);\n    sa_draw_meter(draw, view);')
    i=hud.index('#ifdef RISE_LS_ITEMS',hud.index('static void draw_scroll_guide('))
    # Aerial follow-ups sometimes have just one input. Leave the other
    # columns clear without changing the shared Charge Blade / Long Sword HUD.
    marker='        Word color = alpha | (guide_ready[i]'
    if hud.count(marker)!=1:raise ValueError('scroll column anchor changed')
    hud=hud.replace(marker,'        if (scroll_hud_view.guide == GUIDE_WEAPON && !weapon_commands[i]) continue;\n'+marker)
    emit('gauge.inc',hud[:i]+'    const char *const *weapon_commands = base_commands;\n'+hud[hud.index('    if (scroll_hud_view.guide == GUIDE_HIDDEN)',i):])
    # Import Redirection without CB's upswing capsule hook or expansion counter.
    def redir(start,end):return segment('redirection',start,end)
    redirect=redir('#include "redirection_recovery.h"', 'static Word (*original_hunter_capsule)')
    redirect+=functions('redirection','monster_attack_owner')
    redirect+=redir('static void redirection_recover_bug(', '    bool clash =')
    redirect+='    if (!attack || !scroll_bound(actor) || (scroll_pose >= SCROLL_EVADE_SWORD && !scroll_auto_evade) ||\n'
    redirect+='        scroll_redirection_area != FIELD(uint8_t, actor, ROLL_AREA))\n'
    redirect+=redir('        return native(manager, attack, actor, d, e, f);','        if (clash && monster)')
    redirect+='        if (scroll_bound(actor)) redirection_on_contact(actor, monster);\n'
    redirect+=redir('    }\n    return result;\n}\n\nstatic Word redirection_hit(', '    if (original_redirection_hit &&')+'}\n'
    if redirect.count('return redirection_hit_packet(')!=2:raise ValueError('hunter packet hooks changed')
    redirect=redirect.replace('static Word redirection_hit(', '#include "../rise_switch_axe/mail_packet.inc"\nstatic Word redirection_hit(')
    redirect=redirect.replace('return redirection_hit_packet(', 'return mail_packet(')
    # Drawn SA swaps run on the ground carrier, not scroll_actor.
    if redirect.count('scroll_bound(actor)')!=2:raise ValueError('Redirection gate changed')
    redirect=redirect.replace('scroll_bound(actor)','redirection_bound(actor)')
    success='    redirection_recover_bug(actor);'
    if redirect.count(success)!=1:raise ValueError('Redirection success changed')
    redirect=redirect.replace(success,success+'\n    sa_signal(AV_AIKI,actor,0,frame,0);')
    emit('redirect.inc',functions('airdash','hunter_evade_type hunter_contact_can_evade')+redirect)

    bank=(SHARED/'runtime.inc').read_text(encoding='utf8').replace('rise_shared_wire"', 'rise_base_wire"').replace('[rise-wire]', '[rise-base]')
    # C macros still use the generic X-macro table in the private run folder.
    emit('silk_glue.inc',functions('wire_fx','wire_path_matches wirebug_child_matches wirebug_child cb_renderer')+
         functions('pin','pin_joint_matrix')+bank)
