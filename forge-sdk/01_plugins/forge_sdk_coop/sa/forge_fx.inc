/* Forge has no Relink scene service. Forward actual blade and detonation
 * events to the local weapon PEL, without creating any damaging shells. */
#include "runtime/scene_protocol.h"
#include "w08_fx.inc"
#define SAX_NEXT() ((void)0)
#define sax_reset(bind) ((void)0)
static bool sax_push(unsigned kind,unsigned id,float offset,float end,const float *at){
    (void)offset;(void)end;
    if(kind==SAX_BURST && at){
        w08_emit(id==6?511:510,at);
        return true;
    }
    if(kind==SAX_SLASH && av.sword){
        w08_sword(false);
        return true;
    }
    return false;
}
