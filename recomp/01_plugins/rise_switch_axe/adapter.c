#include "rise.h"
#include "slots.h"


/* Guild training 30233. The base asks us to recognize native action starts
 * after checking for a common travel carrier. */
#include "ground.inc"
unsigned sa_ground_draw_action(Word actor){
    return can_morph(gauge(actor))?1u:35u;
}
static const RiseSwitchWeapon adapter={.combat={.weapon={
    .abi=RISE_ABI,.size=sizeof(RiseSwitchWeapon),.kind=8,.vtable=0x174d838,.carrier=2,
    .zh="斩斧",.en="Switch Axe",.clips=clips,.count=sizeof clips/sizeof *clips,
    .air_draw=air_draw,.event=ground_event,
},.owns=owns_ground,.ground=ground_update},.pair={
    {{"突进攻击","Forward attack"},
     {{"突进斩","Forward Slash"},{"突进直斩","Forward Overhead Slash"}},
     {{"持斧推摇杆并按 X，向前快速突进。","Axe: Tilt the stick and press X to lunge."},
      {"持斧推摇杆并按 X，向前踏步纵斩。","Axe: Tilt the stick and press X for an overhead strike."}}},
    {{"挥舞后变形","Wild Swing follow-up"},
     {{"横扫斩","Wide Sweep"},{"二连变形斩","2-Staged Morph Slash"}},
     {{"挥舞中按 R 发动横扫斩。再按 R 变为剑形态。","Press R during Wild Swing to sweep. Press R again to morph to Sword."},
      {"挥舞中按 R 变为剑形态。再按 R 变回斧形态。","Press R during Wild Swing to morph to Sword. Press R again to return to Axe."}}}
}};
const RiseWeapon *sa_weapon(Word main_base){
    base=main_base;
    return &adapter.combat.weapon;
}
