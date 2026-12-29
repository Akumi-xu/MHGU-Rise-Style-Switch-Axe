typedef Word (*Call)(Word, Word, Word, Word);
typedef struct { void *target, *detour, *original, *context; void **cell; bool has_context; } Hook;
extern Word forge_mem_getMainTextAddr(void);
extern Hook forge_hook_create(void *, void *, void **);
extern void forge_log(int, const char *, ...);
extern bool forge_fs_mountSaveData(void);
extern void forge_fs_unmountSaveData(void);
extern bool forge_graphics_isMenuOpen(void);
extern void *fopen(const char *, const char *);
extern Word fread(void *, Word, Word, void *);
extern Word fwrite(const void *, Word, Word, void *);
extern int fclose(void *);

#define EXPORT __attribute__((visibility("default")))
#define FIELD(type, object, offset) (*(type *)(uintptr_t)((object) + (offset)))
typedef Word (__attribute__((pcs("aapcs-vfp"))) *PlayMotion)(
    Word, Word, Word, Word, float, float, float);
typedef struct {
    void *address;
    Word length;
    const void *data, *original;
    bool enabled;
} Patch;
extern Patch forge_patch_create(void *, const void *, Word, Word);
extern void forge_patch_enable(Patch *);
extern void forge_patch_disable(Patch *);
