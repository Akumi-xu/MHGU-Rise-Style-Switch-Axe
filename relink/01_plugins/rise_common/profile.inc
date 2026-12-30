/* Settings are scoped by GU character and weapon. Neither the equipment tag
 * nor either existing Rise weapon's files are modified. */
enum { ENABLE=1, HINT=2, BOOK=4, SPLIT=1u<<26, CHARACTERS=3, KINDS=15 };
/* One byte per character. v0.4 left it zero, v0.5 used its low two bits
 * for finishers. The remaining six bits are relative Silkbind choices,
 * so either older save loads its original choices and the scroll defaults. */
struct Profiles {
    Word magic,serial;
    uint8_t choice[CHARACTERS][KINDS];
    uint8_t sa_options[CHARACTERS];
    uint16_t talents[CHARACTERS],marker;
};
_Static_assert(sizeof(struct Profiles)==64,"v1 prefix plus 8 bytes");
static struct Profiles prefs;
static bool loaded;
static const char *const paths[]={"savedata:/rise_common_a.bin","savedata:/rise_common_b.bin"};
static unsigned character(void){
    Word m=FIELD(Word,base,0x188c76c);
    return m?FIELD(Word,m,64):CHARACTERS;
}
static bool load_profiles(void){
    if(loaded)return true;
    if(character()>=CHARACTERS || !forge_fs_mountSaveData())return false;
    prefs.magic=RISE_ABI;
    for(unsigned c=0;c<CHARACTERS;c++)
        for(unsigned n=0;n<KINDS;n++)prefs.choice[c][n]=HINT|BOOK;
    for(unsigned i=0;i<2;i++){
        void *file=fopen(paths[i],"rb");
        if(!file)continue;
        struct Profiles p={0};
        unsigned len=fread(&p,1,sizeof p,file);
        fclose(file);
        if(len!=56&&(len!=sizeof p||p.marker!=0x5313))continue;
        for(unsigned j=0;j<CHARACTERS;j++)
            if(!sa_valid((unsigned)p.talents[j]<<16))p.talents[j]=0;
        if(p.magic==RISE_ABI&&p.serial>prefs.serial&&(p.serial&1)==i)prefs=p;
    }
    forge_fs_unmountSaveData();
    return loaded=true;
}
static unsigned settings(unsigned kind){
    unsigned c=character();
    if(kind>=KINDS||c>=CHARACTERS||!load_profiles())return 0;
    unsigned flags=prefs.choice[c][kind];
    if(kind==8)flags=(flags&~8u)|(unsigned)prefs.sa_options[c]<<8|(unsigned)prefs.talents[c]<<16;
    return flags;
}
static bool save_settings(unsigned kind,unsigned flags){
    unsigned c=character();
    if(kind==8&&!sa_valid(flags))return false;
    if(kind>=KINDS||c>=CHARACTERS||!load_profiles()||!forge_fs_mountSaveData())return false;
    struct Profiles next=prefs;
    next.choice[c][kind]=(uint8_t)flags;
    if(kind==8)next.sa_options[c]=(uint8_t)(flags>>8);
    if(kind==8)next.talents[c]=flags>>16;
    next.marker=0x5313;
    ++next.serial;
    void *file=fopen(paths[next.serial&1],"wb");
    bool ok=false;
    if(file){
        unsigned n=fwrite(&next,1,sizeof next,file);
        ok=fclose(file)==0 && n==sizeof next;
    }
    forge_fs_unmountSaveData();
    if(ok)prefs=next;
    forge_log(ok?1:3,"[rise-base] profile character %u weapon %u options %u saved %u",c,kind,flags,ok);
    return ok;
}
