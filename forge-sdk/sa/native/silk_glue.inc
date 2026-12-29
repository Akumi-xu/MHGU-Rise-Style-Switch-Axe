static bool wire_path_matches(Word object, const char *path)
{
    const char *stored = (const char *)(uintptr_t)(object + 8);
    for (unsigned i = 0; i < 64; ++i) {
        char c = stored[i] == '\\' ? '/' : stored[i];
        if (c != path[i]) return false;
        if (!c) return true;
    }
    return false;
}

static bool wirebug_child_matches(Word effect, Word resource)
{
    return resource && effect && FIELD(Word, effect, 0) == base + 0x17317dc &&
        FIELD(Word, effect, 0xf4) == resource;
}

static Word wirebug_child(Word proof, Word resource)
{
    /* The PEL instance is uMHEffectCore and owns a uMHProofEffect child. */
    if (!proof || FIELD(Word, proof, 0) != base + 0x1731578) return 0;
    Word effect = FIELD(Word, proof, 0x150);
    return wirebug_child_matches(effect, resource) ? effect : 0;
}

static bool cb_renderer(Word offset, Word first, Word second, Word third, Word fourth)
{
    return morph_weapon_entry(offset, first, second) &&
        FIELD(Word, base, offset+8) == third && FIELD(Word, base, offset+12) == fourth;
}

static Word pin_joint_matrix(Word target, uint16_t joint)
{
    Word entry = joint == 0xff ? 0x54 : 0xd0;
    Call joint_matrix = (Call)(uintptr_t)FIELD(Word, FIELD(Word, target, 0), entry);
    return joint_matrix(target, joint == 0xff ? (Word)-1 : joint, 0, 0);
}

/* Consumers supply wire_path_matches, Word, FIELD, base, call and forge_log.
 * PEL handles belong to the current GU manager. Never reuse across a reload. */
enum RiseWireIndex {
#define RISE_WIRE(id, path, uid, count) SW_##id,
#include "rise_shared_wire.h"
#undef RISE_WIRE
    SW_COUNT
};
enum {
#define RISE_WIRE(id, path, uid, count) SW_UID_##id = uid, SW_N_##id = count,
#include "rise_shared_wire.h"
#undef RISE_WIRE
};
static const char *const shared_wire_paths[] = {
#define RISE_WIRE(id, path, uid, count) path,
#include "rise_shared_wire.h"
#undef RISE_WIRE
};
static Word shared_archive, shared_manager, shared_handle, shared_effect[SW_COUNT];
static bool shared_failed;

static bool load_shared_wire(void)
{
    Word manager = FIELD(Word, base, 0x18509e8);
    if (!manager || shared_failed || FIELD(Word, base, 0x188a0d4) != manager ||
        FIELD(Word, manager, 0) != base + 0x1731534) return false;
    if (shared_handle && shared_manager == manager) return true;
    if (!shared_archive) {
        Word resources = FIELD(Word, base, 0x2126a64);
        if (!resources) return false;
        typedef Word (*Load)(Word, Word, const char *, unsigned);
        Load load = (Load)(uintptr_t)FIELD(Word, FIELD(Word, resources, 0), 0x30);
        shared_archive = load(resources, base + 0x2124df0, "arc/forge/rise_base_wire", 1);
        if (!shared_archive) goto failed;
    }
    unsigned flags = FIELD(uint8_t, shared_archive, 0x50);
    if (flags & 0x50) goto failed;
    if (!(flags & 1)) return false;
    Word objects = FIELD(Word, shared_archive, 0x64), pel = 0;
    unsigned count = FIELD(Word, shared_archive, 0x68);
    if (!objects || !count) return false;
    for (unsigned i=0; i<count; ++i) {
        Word object = FIELD(Word, objects, 4*i);
        if (!object) return false;
        unsigned state = FIELD(uint8_t, object, 0x50);
        if (state & 0x50) goto failed;
        if (!(state & 1)) return false;
        if (FIELD(Word, object, 0) == base + 0x175261c &&
            wire_path_matches(object,"effect/pel/pl/rise_base_wire")) pel=object;
        for (unsigned j=0; j<SW_COUNT; ++j)
            if (wire_path_matches(object,shared_wire_paths[j])) shared_effect[j]=object;
    }
    if (!pel) goto failed;
    for (unsigned j=0; j<SW_COUNT; ++j)
        if (!shared_effect[j]) goto failed;
    shared_handle=call(0x3268d8, manager, pel, 0, 0);
    if (!shared_handle || FIELD(Word,shared_handle,4)>=FIELD(Word,manager,0x5c)) goto failed;
    shared_manager=manager;
    forge_log(1, "[rise-base] shared bank ready (%u effects)", SW_COUNT);
    return true;
failed:
    shared_failed=true;
    shared_handle=0;
    forge_log(2, "[rise-base] failed to bind arc/forge/rise_base_wire");
    return false;
}