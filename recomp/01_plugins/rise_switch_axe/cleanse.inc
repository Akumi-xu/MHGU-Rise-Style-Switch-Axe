/* The native 1:6 initializer calls GU's roll reduction before binding
 * MOT 28. Only an in-flight local W08 replacement can defer that one
 * call. No timing or magnitude is inferred from the aliased GU clip.
 * GU keeps its own actor, skill, elapsed timer and blast-stage checks. */
static Call native_reduction,native_environment;

static Word escape_reduction(Word a,Word kind,Word c,Word d){
    struct EscapeRequest *q=binding_escape;
    if(q&&a&&a==q->actor&&q->evade&&q->evade->reduce_frame&&!kind&&
       U(a,0)==base+0x174d838&&
       !BYTE(a,5)&&H(a,0x2506)==1&&H(a,0x250a)==6&&
       (BYTE(a,0x2749)&1)&&!BYTE(a,0x2505)){
        q->deferred=true;
        return 0;
    }
    return native_reduction(a,kind,c,d);
}

/* GU 1:13 / 1:14 exclude W08 from the shallow-water instant clear
 * (mask 0x4308). Six authored Steps use the 1:6 motion carrier. Delegate
 * only their water query to the same W08 fallback as a native side hop.
 * All other actions and the independent query 0 keep the complete chain. */
static Word escape_environment(Word a,Word water,Word c,Word d){
    if(water==1&&a&&a==combat.actor&&combat.group==1&&combat.action==6&&
       U(a,0)==base+0x174d838&&owns_ground(a)&&(BYTE(a,0x2749)&1)&&
       !BYTE(a,0x2505)&&(U(a,0x1068)&0x800006)){
        const struct Escape *e=escape_by_id(combat.node->id);
        if(e&&e->gu_kind==1){
            Word fallback=U(U(a,0),0x5b0);
            if(fallback==base+0x2697c8)return ((Call)(uintptr_t)fallback)(a,water,c,d);
        }
    }
    return native_environment(a,water,c,d);
}

static void install_escape_environment(void){
    if(native_environment)return;
    Word site=base+0x2f5f68;
    if(U(base,0x2a4b6c)==0xeb0144fd&&U(site,0)==0xe92d4830&&
       U(site,4)==0xe1a05000&&U(site,8)==0xe3020506&&U(site,12)==0xe1a04001)
        forge_hook_create((void*)site,(void*)escape_environment,(void**)&native_environment);
    if(!native_environment)forge_log(2,"[rise-sa] unsupported water query, GU kept");
}

static void install_escape_reduction(void){
    install_escape_environment();
    if(native_reduction)return;
    Word site=base+0x2a645c;
    if(U(base,0x2cfdc0)==0xebff59a5&&
       U(site,0)==0xe92d4830&&U(site,4)==0xed2d8b02&&
       U(site,8)==0xe1a05001&&U(site,12)==0xe1a04000)
        forge_hook_create((void*)site,(void*)escape_reduction,(void**)&native_reduction);
    if(!native_reduction)forge_log(2,"[rise-sa] unsupported escape reduction, GU kept");
}

/* The value is installed only after both the native debit and the clip
 * bind succeeded. Clearing it before the call covers hitstop, fractional
 * ticks and callbacks re-entering on the same observed motion frame. */
static void reduce_escape_at(Word a,float frame){
    const struct Escape *e=combat.reduce;
    if(!e)return;
    if(!owns_ground(a)||combat.node->id!=e->id||combat.group!=1||combat.action!=6||
       !(BYTE(a,0x2749)&1)||BYTE(a,0x2505)){
        combat.reduce=0;
        return;
    }
    if(frame>=e->reduce_frame){
        combat.reduce=0;
        invoke(0x2a645c,a,e->gu_kind,0,0);
    }
}
