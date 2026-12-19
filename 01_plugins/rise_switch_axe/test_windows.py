"""Exercise the compiled ARM command selector at original FSM gate boundaries.

This is a simulation of input selection only. See trial.py for actual gameplay.
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,
    UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_C1_C0_2,UC_ARM_REG_FPEXC)
from ground_data import HERE,load

DRIVER = """
#include <stdint.h>
#include <stdbool.h>
#include "branch.inc"
unsigned test(unsigned id,unsigned key,unsigned frames,unsigned options){
    struct Gauge g={options&255,(options>>8)&1};
    struct Intent intent={0,key&255,(key>>8)&255};
    float f=frames*.25f;
    const struct Gate *w=choose_gate(state_by_id(id),intent,g,(options>>9)&3,f);
    return (w?(unsigned)(w-gates)+1:0)|(in_window(gates+(options>>16),f)?65536:0)|
           (can_reserve(state_by_id(id),intent.key,f)?131072:0);
}
"""


def runner(run):
    if run.parent!=HERE.parents[1]/'02_build/latest/runs' or not (run/'.mhgu-task').exists():
        raise ValueError(run)
    src=run/'probe_windows.c'
    src.write_text(DRIVER,'ascii')
    elf=run/'probe_windows.elf'
    cc=os.environ.get('ARM_CC') or shutil.which('arm-none-eabi-gcc')
    subprocess.run([cc,'-std=c11','-mcpu=cortex-a57','-marm','-mfpu=vfpv3-d16','-mfloat-abi=softfp',
                    '-O2','-ffreestanding','-nostdlib','-I',HERE,'-I',run,'-Wl,-e,test,-Ttext=0x10000',
                    src,'-o',elf],check=True)
    vm=Uc(UC_ARCH_ARM,UC_MODE_ARM)
    vm.mem_map(0,0x100000)
    vm.reg_write(UC_ARM_REG_C1_C0_2,0xf00000)
    vm.reg_write(UC_ARM_REG_FPEXC,0x40000000)
    with elf.open('rb') as f:
        obj=ELFFile(f)
        entry=obj.header.e_entry
        for seg in obj.iter_segments():
            if seg.header.p_type=='PT_LOAD':
                vm.mem_write(seg.header.p_vaddr,seg.data())
    def call(node,key,dir,f,gauge,riot,variant,index):
        vm.reg_write(UC_ARM_REG_R0,node)
        vm.reg_write(UC_ARM_REG_R1,key|(dir<<8))
        vm.reg_write(UC_ARM_REG_R2,int(f*4))
        vm.reg_write(UC_ARM_REG_R3,gauge|(riot<<8)|(variant<<9)|(index<<16))
        vm.reg_write(UC_ARM_REG_SP,0xf0000)
        vm.reg_write(UC_ARM_REG_LR,0xf8000)
        vm.emu_start(entry,0xf8000,count=2500)
        return vm.reg_read(UC_ARM_REG_R0)
    return call


def test(run):
    call=runner(run)
    source={(int(r['前节点']),int(r['顺序'])):r for r in load('地面派生全表') if r['关系']=='state'}
    specs=load('地面窗口')
    checked=0
    reached=set()
    for i,row in enumerate(specs):
        id=int(row['节点'])
        raw=source[int(row['指令节点']),int(row['顺序'])]
        cmd=int(raw['Cmd'])
        start,end,pre=[int(float(raw[k])) for k in ('开始','截止','预输入')]
        end=max(end,0)
        assert raw['引用']==row['引用'] and cmd==int(row['Cmd'])
        key,direction={71:(1,2),61:(2,1),62:(2,2),139:(2,1),143:(2,0),81:(1,2),117:(8,1),118:(8,2)}.get(cmd,(cmd,0))
        condition=int(raw['武器条件'] or 0)
        g=35 if condition==4 else 36
        variant={9:0,6:2}.get(condition,int(raw['替换条件'] or 0))
        frames={start,max(0,start-pre)}
        # The two post-Swap Evade exits share F70. The older one is
        # inclusive, and the later one becomes selectable just after it.
        shared=(id in (2937,2938,2940) and cmd==8 or id in (4476,4477,4478,4479) and cmd==2) and start==70
        if shared:
            assert int(specs[i-1]['截止'])==start and specs[i-1]['Cmd']==row['Cmd']
            frames.add(start+.25)
        if start>pre:
            frames.add(start-pre-.25)
        if end:
            frames.update([end,end+.25])
        for f in sorted(frames):
            result=call(id,key,direction,f,g,0,variant,i)
            expected=start-pre<=f and (not end or f<=end)
            assert bool(result&65536)==expected,(row,f,result)
            selected=(result&65535)-1
            if selected==i:
                reached.add(i)
            if expected and (f==start or shared and f==start+.25):
                assert selected==(i-1 if shared and f==start else i),(id,cmd,f,selected,i,row)
            if not expected:
                assert selected!=i,(row,f)
            checked+=1
        # Correct gauge, direction and scroll must be paired with each command.
        cases=[]
        if condition==4:
            cases.extend([(direction,36,0,variant),(direction,35,1,variant)])
        if condition==3:
            cases.append((direction,35,0,variant))
        if condition==2:
            cases.append((direction,0,0,variant))
        if cmd in (61,62,71,139,143,81,117,118):
            cases.append((0 if direction else 1,g,0,variant))
        if int(row['选项'])>=0:
            cases.append((direction,g,0,variant^(2 if condition in (6,9) else 1)))
        for direction2,g2,riot,v2 in cases:
            assert (call(id,key,direction2,start,g2,riot,v2,i)&65535)!=i+1,(row,direction2,g2,v2)
            checked+=1
    assert len(reached)==len(specs)
    # The same MOT 315 has three source states. Only 4098 can carry X.
    # A late X/R on 106 is eligible for carryover to the next half-cycle.
    reserve_cases=0
    for node,until in [(4088,24),(4098,46),(4100,None),(4212,None),
                       (4089,-1),(4090,-1),(4097,-1),(4099,-1)]:
        for f in [0,12,24,24.25,46,46.25,64,78]:
            for key in (1,2,8,24):
                expected=until==-1 and key in (2,8) or until is not None and key==2 and f<=until
                assert bool(call(node,key,0,f,55,0,0,0)&131072)==expected,(node,key,f)
                reserve_cases+=1
    print(f'ARM selector: {len(reached)}/{len(specs)} gates reached, {checked} window and condition cases passed, {reserve_cases} reserve cases passed')


if __name__=='__main__':
    test(Path(sys.argv[1]).resolve())
