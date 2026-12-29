static Word gameplay_pad(void)
{
    Word pad = FIELD(Word, base, PAD_SINGLETON);
    if (!pad) return 0;
    unsigned slot = FIELD(Word, pad, 0x6b60);
    return slot < 9 ? pad + slot * 0xb50 : 0;
}

static bool art_modifier_held(void)
{
    Word pad = gameplay_pad();
    return pad && (FIELD(Word, pad, PAD_HELD) & PAD_ZL);
}

static bool contains_motion_set(Word actor, const unsigned *slots, unsigned count)
{
    Word resource = FIELD(Word, actor, 0xf04 + 20);
    Word bank = resource ? FIELD(Word, resource, 0x64) : 0;
    if (!bank) return false;
    unsigned capacity = FIELD(uint16_t, bank, 6);
    for (unsigned i = 0; i < count; ++i)
        if (slots[i] >= capacity || !FIELD(Word, bank, 8 + 4 * slots[i])) return false;
    return true;
}

static bool is_action(Word actor, unsigned group, unsigned action)
{
    return FIELD(uint16_t, actor, ACTION_GROUP) == group && FIELD(uint16_t, actor, ACTION_NO) == action;
}

static uint16_t input_heading(Word actor)
{
    if (FIELD(uint16_t, actor, STICK_MAGNITUDE) < 50)
        return FIELD(uint16_t, actor, HEADING);
    Word previous = FIELD(Word, actor, ADVANCE_TARGET_HEADING);
    call(0x27f678, actor, 0, 0, 0);
    uint16_t target = FIELD(uint16_t, actor, ADVANCE_TARGET_HEADING);
    FIELD(Word, actor, ADVANCE_TARGET_HEADING) = previous;
    return target;
}

static void face_heading(Word actor, uint16_t heading)
{
    FIELD(uint16_t, actor, HEADING) = heading;
    FIELD(uint16_t, actor, ADVANCE_TARGET_HEADING) = heading;
}

static void set_main_motion_rate(Word actor, float rate)
{
    FIELD(float, actor, MAIN_MOTION_RATE) = rate;
    FIELD(float, actor, PLAYER_MOTION_RATE) = rate;
}

static void stop_air_motion(Word actor)
{
    FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
    FIELD(uint8_t, actor, JUMP_FLAG) = 0;
    for (unsigned i = 0; i < 3; ++i) FIELD(float, actor, VELOCITY + 4 * i) = 0.f;
    FIELD(float, actor, GRAVITY) = 0.f;
}

static bool hopper_grounded(Word actor)
{
    return FIELD(float, actor, POSITION_Y) <= FIELD(float, actor, FLOOR_Y) + 1.f &&
        FIELD(float, actor, VELOCITY + 4) <= 0.f;
}

static float hopper_sine(uint16_t heading)
{
    int angle = (int16_t)heading;
    if (angle > 16384) angle = 32768 - angle;
    if (angle < -16384) angle = -32768 - angle;
    float x = (float)angle * (3.14159265f / 32768.f);
    float x2 = x * x;
    return x * (1.f + x2 * (-1.f / 6.f + x2 * (1.f / 120.f - x2 / 5040.f)));
}

static void hopper_impulse_toward(Word actor, uint16_t heading, float up, float forward, float gravity)
{
    FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
    FIELD(uint8_t, actor, JUMP_FLAG) = 1;
    FIELD(float, actor, VELOCITY) = hopper_sine(heading) * forward;
    FIELD(float, actor, VELOCITY + 4) = up;
    FIELD(float, actor, VELOCITY + 8) = hopper_sine(heading + 16384u) * forward;
    FIELD(float, actor, GRAVITY) = gravity;
}

static void hopper_impulse(Word actor, float up, float forward, float gravity)
{
    hopper_impulse_toward(actor, FIELD(uint16_t, actor, HEADING), up, forward, gravity);
}

static float field_atan(float ratio)
{
    /* Reduce atan to |x| <= sqrt(2)-1 before evaluating its series. */
    float magnitude = ratio < 0.f ? -ratio : ratio;
    bool outside = magnitude > 1.f;
    float x = outside ? 1.f / magnitude : magnitude;
    float offset = 0.f;
    if (x > .414213562f) {
        x = (x - 1.f) / (x + 1.f);
        offset = .785398163f;
    }
    float sq = x * x;
    float angle = offset + x * (1.f + sq * (-1.f / 3.f + sq * (.2f + sq * (-1.f / 7.f + sq / 9.f))));
    if (outside) angle = 1.570796327f - angle;
    return ratio < 0.f ? -angle : angle;
}

static bool scroll_menu_open(void)
{
    Word ref = FIELD(Word, base, 0x1838bd8);
    Word manager = ref ? FIELD(Word, ref, 0) : 0;
    Word menu = manager ? FIELD(Word, manager, 0x154) : 0;
    return menu && FIELD(Word, menu, 0) == base + 0x177aeb8 && FIELD(Word, menu, 0x48) != (Word)-1;
}

