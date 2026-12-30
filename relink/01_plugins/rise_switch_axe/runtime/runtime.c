#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__ANDROID__) && defined(CB_RUNTIME_ONLY)
#define _GNU_SOURCE 1
#include <dlfcn.h>
#else
#error Unsupported Runtime Mod target
#endif
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include "mod_native.h"
#ifdef CB_RUNTIME_ONLY
typedef RmGuestFrame Cpu;
#endif
static const RmHostApi *host;

#include "platform.h"
#include "re_effects.inc"
#include "logic.h"
#include "memory.inc"
static uint32_t base_arm;
static RmGuestCallbackAddFn bind_fn;
static RmCallArmFn arm;
static uint32_t bind_guest(RmGuestCallbackFn fn,void *user,uint32_t original) {
    RmGuestCallback cb={sizeof cb,1,original,fn,user};
    uint32_t entry=0;
    return bind_fn(host,&cb,&entry)?0:entry;
}
/* The original call already holds the incoming arguments. For reviewed
 * shared hooks, passing r0-r3 back would publish ARM scratch registers
 * (including private stack addresses) to the next weapon. Keep the old
 * forwarding contract for all other callbacks and stacked parameters. */
enum { KEEP_CALL_ARGS=-1, FORWARD_REGISTERS=-2 };
static int edited_register(uint32_t offset) {
    switch(offset){
    case 0x024e54: /* camera */
    case 0x0e79c8: /* art id */
    case 0x0e7a6c: /* art SP */
    case 0x169548: /* attack scale */
    case 0x17260c: /* attack shapes */
    case 0x2878a0: /* bind quest arts */
    case 0x282548: /* weapon effect request, including the original stack */
    case 0x2a645c: /* unmodified native ailment call, including other weapons */
    case 0x2f5f68: /* preserve both environmental queries on pass-through */
    case 0x11a72bc: /* native sword channel */
    case 0x2ee508: /* hunter damage */
    case 0x2f4ee0: /* light flinch query: result only */
    case 0x2f147c: /* knockback query: result only */
    case 0xa4e7b4: /* HUD polygon */
        return KEEP_CALL_ARGS;
    case 0x2a2720: return 1; /* art points */
    case 0x2f0c9c: return 1; /* signed HP delta, including armor reductions */
    case 0x6394b8: return 2; /* temporary equipment menu row */
    default: return FORWARD_REGISTERS;
    }
}
typedef struct {uint32_t target,entry,next; int handle,edit;} Binding;
static Binding hooks[256];
static unsigned used;
typedef struct Chain {Binding *b; RmCallHandle *call; int called; struct Chain *parent;} Chain;
static _Thread_local Chain *active;
static void around_arm(RmCallHandle *call,const RmHostApi *api,void *user) {
    Chain frame={user,call,0,active};
    active=&frame;
    RmArmEntry spec={sizeof spec,1,frame.b->entry};
    if(arm(api,call,&spec)&&!frame.called) api->call_next(api,call);
    active=frame.parent;
}
static int next_arm(const RmHostApi *api,void *user,Cpu *c) {
    Chain *f=active;
    if(!f || f->b!=user || f->called)return RM_GUEST_ORIGINAL;
    f->called=1;
    int edit=f->b->edit;
    if(edit==FORWARD_REGISTERS){
        for(int j=0;j<4;j++)
            if(api->call_set_arg(api,f->call,j,c->r[j]))return RM_GUEST_ORIGINAL;
    }else if(edit>=0){
        uint32_t value;
        if(api->call_arg(api,f->call,edit,&value))return RM_GUEST_ORIGINAL;
        if(value!=c->r[edit]&&api->call_set_arg(api,f->call,edit,c->r[edit]))return RM_GUEST_ORIGINAL;
    }
    // Forward the extra AAPCS stack words only for these known signatures.
    unsigned words=f->b->target==0x378b00||f->b->target==0x375ff4?2:0;
    for(unsigned j=0;j<words;j++)
        if(api->call_set_arg(api,f->call,j+4,LD32(c->sp+4*j)))return RM_GUEST_ORIGINAL;
    if(api->call_next(api,f->call))return RM_GUEST_ORIGINAL;
    api->call_result(api,f->call,&c->r[0]);
    return RM_GUEST_RETURN;
}

static uint32_t bind_arm(uint32_t target,uint32_t entry) {
    if(used>=256) return 0;
    Binding *b=hooks+used;
    b->target=target;b->entry=entry;
    b->edit=edited_register(target-host->game_base(host));
    char msg[192];
    if(host->hook_add_addr(host,target,RM_HOOK_AROUND,0,around_arm,b,0,&b->handle)){
        snprintf(msg,sizeof msg,"hook %x failed: %.130s",target,host->last_error(host));
        host->log(host,3,msg);return 0;
    }
    b->next=bind_guest(next_arm,b,target);
    if(!b->next){host->hook_remove(host,b->handle);return 0;}
    used++;return b->next;
}
static char path[96];
static void *filedata;
static int filelen;
static int writing;
static int open_cfg(const char *name,const char *mode) {
    if(strncmp(name,"savedata:/",10))return 0;
    const char *file=name+10;
    if(strcmp(file,"rise_common_a.bin") && strcmp(file,"rise_common_b.bin"))return 0;
    snprintf(path,sizeof path,"save_0/%s",name+10);
    writing=mode[0]=='w';
    if(writing)return 1;
    return host->save_exists(host,path) && host->save_read(host,path,&filedata,&filelen,1048576)==0;
}
static int ready,failed,patches[128];
static unsigned npatch;
static int menu_open;
static uint32_t ui_service(unsigned op,Cpu *c);
static int service(const RmHostApi *api,void *user,Cpu *c){
    uint32_t a=c->r[0],b=c->r[1],d=c->r[2],e=c->r[3],ret=0;
    unsigned op=(unsigned)(uintptr_t)user;
    char str[512],mode[512];
    switch(op){
    case svc_sa_scene:ret=sax_scene_service(api,a,b,d);break;
    case svc_cb_mem_getMainTextAddr: ret=0x200000;break;
    case svc_memcpy:copy_mem(a,b,d,0);ret=a;break;
    case svc_memset:copy_mem(a,b,d,1);ret=a;break;
    case svc_cb_log:{
        /* Only substitute known integer words. Never pass a guest format
         * string or guest pointer as a native printf argument. */
        const char *p=guest_str(b,str);
        char line[768]; unsigned at=0,i=2;
        while(*p && at+32<sizeof line){
            if(*p!='%'){line[at++]=*p++;continue;}
            ++p;
            if(*p=='%'){line[at++]='%';++p;continue;}
            while(*p&&strchr("0123456789.",*p))++p;
            if(!*p||!strchr("uxdis",*p)||i>=24)break;
            uint32_t v=i<4?c->r[i]:LD32(c->sp+4*(i-4));i++;
            if(*p=='s'){
                const char *s=guest_str(v,mode);
                while(*s&&at+1<sizeof line)line[at++]=*s++;
            }else if(*p=='d'||*p=='i')at+=snprintf(line+at,32,"%d",(int)v);
            else at+=snprintf(line+at,32,*p=='x'?"%x":"%u",v);
            ++p;
        }
        line[at]=0;host->log(host,a,line);break;
    }
    case svc_cb_fs_mountSaveData: ret=1;break;
    case svc_cb_fs_unmountSaveData:break;
    case svc_cb_graphics_isMenuOpen:ret=menu_open;break;
    case svc_fopen:ret=open_cfg(guest_str(a,str),guest_str(b,mode));break;
    case svc_fread:
        if(filedata && b==1 && filelen>0){
            unsigned n=d<(unsigned)filelen?d:(unsigned)filelen;
            if(!transfer(a,filedata,n,1))ret=n;
        }
        break;
    case svc_fwrite:if(writing && b==1 && d<=1048576){
        void *buf=malloc(d);
        if(buf&&!transfer(a,buf,d,0)&&!host->save_write(host,path,buf,d))ret=d;
        free(buf);
    }break;
    case svc_fclose:if(filedata)host->asset_free(filedata);filedata=NULL;writing=0;break;
    case svc_cb_hook_create:
        copy_mem(a,0,24,1); uint32_t next=bind_arm(b,d);if(!next)failed=1;ST32(e,next); ret=a;break;
    case svc_cb_patch_create:
        copy_mem(a,0,20,1);
        if(e==4){ST32(a,b);ST32(a+4,4);ST32(a+8,LD32(d));}
        ret=a;break;
    case svc_cb_patch_enable:{
        int h;uint32_t ptr=LD32(a+8);
        if(npatch<128 && !host->patch_add(host,LD32(a),&ptr,4,"SA vtable",&h)){
            if(!ready)patches[npatch++]=h;
            ST32(a+12,h);ST32(a+16,1);
        }else {failed=1;host->log(host,3,host->last_error(host));}
        break;
    }
    case svc_cb_patch_disable:if(LD32(a+16)){host->patch_remove(host,LD32(a+12));ST32(a+16,0);}break;
    default:ret=ui_service(op,c);break;
    }
    c->r[0]=ret;return RM_GUEST_RETURN;
}
static void frame_arm(const RmHostApi *api,void *user,const char *name,double dt){
    static int started;
    if(!started){
        started=1;

        uint32_t ok=0;
        if(api->guest_exec(api,base_arm+ENTRY_init,NULL,0,&ok)||!ok||failed){

            while(used)api->hook_remove(api,hooks[--used].handle);
            while(npatch)api->patch_remove(api,patches[--npatch]);
            char err[192];snprintf(err,sizeof err,"Rise SA init failed ok=%u failed=%d: %.110s",ok,failed,api->last_error(api));
            api->log(api,3,err);
            return;
        }
        ready=1;
        char info[96];snprintf(info,sizeof info,"Rise SA initialized hooks=%u patches=%u",used,npatch);
        api->log(api,1,info);
    }
    if(ready && api->guest_exec(api,base_arm+ENTRY_update,NULL,0,NULL))api->log(api,3,api->last_error(api));
}
#include "hud.inc"
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if(!api||api->version!=17||api->size!=992)return -1;
    bind_fn=(RmGuestCallbackAddFn)cb_export(api,"rm_native_guest_callback_add");
    arm=(RmCallArmFn)cb_export(api,"rm_native_call_arm");
    RmHudAddFn add=(RmHudAddFn)cb_export(api,"rm_native_hud_add");
    if(!arm||!bind_fn||!add)return -1;
    uint32_t signature;
    if(api->guest_read_u32(api,0x194d838+0x2f8,&signature)||signature!=0x4ab670)return -1;
    host=api;
    base_arm=api->guest_alloc(api,sizeof image);
    if(!base_arm)return -1;
    for(unsigned i=0;i<sizeof reloc/sizeof reloc[0];i++){
        uint32_t word;
        memcpy(&word,image+reloc[i],4);
        word+=base_arm;
        memcpy(image+reloc[i],&word,4);
    }
    for(unsigned i=0;i<svc_count;i++){
        uint32_t ptr=bind_guest(service,(void *)(uintptr_t)i,0);
        if(!ptr)return -1;
        memcpy(image+imports[i],&ptr,4);
    }
    for(unsigned i=0;i<sizeof image;i+=4096){
        unsigned n=sizeof image-i;
        if(api->guest_write_bytes(api,base_arm+i,image+i,n>4096?4096:n))return -1;
    }
    int h;
    if(setup_hud(api,add))return -1;
    int rc=api->event_add(api,"host.frame",0,frame_arm,NULL,&h);
    if(!rc)sax_load(api);
    return rc;
}
RM_NATIVE_EXPORT void rmod_shutdown(void){
    if(!host)return;
    sax_free(host);
    if(filedata)host->asset_free(filedata);
    for(unsigned i=1;i<=nt;i++)if(tex[i].handle)host->ui_texture_destroy(tex[i].handle);
    if(viewport)host->guest_free(host,viewport);
    // The host removes its managed vtable patches and releases guest storage
    // at shutdown. Never recycle executable memory under a live detour.
    host=NULL;
}

