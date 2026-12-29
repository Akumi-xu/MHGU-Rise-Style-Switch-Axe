
    if (scroll_hud_view.actor != actor) {
        scroll_hud_view.actor = actor;
        scroll_hud_view.entrance = 0.f;
        scroll_hud_view.remaining = 0.f;
        scroll_hud_view.modifier = false;
    }
    scroll_hud_view.book = false;
    scroll_hud_view.guide = GUIDE_HIDDEN;
    if (!actor) return;
    bool modifier = art_modifier_held();

    scroll_hud_view.modifier = modifier;
    if (menu) {
        scroll_hud_view.remaining = 0.f;
        return;
    }
    if (step > 0.f && scroll_hud_view.entrance < SCROLL_FADE_FRAMES) {
        scroll_hud_view.entrance += step;
        if (scroll_hud_view.entrance > SCROLL_FADE_FRAMES)
            scroll_hud_view.entrance = SCROLL_FADE_FRAMES;
    }

    scroll_hud_view.book = flags & BOOK;
    scroll_hud_view.button_hints = (flags & HINT) != 0;
    bool drawn = FIELD(uint8_t, actor, DRAWN) & 1;
    if (!(flags & HINT)) return;
    if (!drawn && !modifier) return;
