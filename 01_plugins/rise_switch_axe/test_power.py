"""Execute the actual ARM gauge/charge code with a fake GU actor and contacts."""
import os
import shutil
import subprocess
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_SP, UC_ARM_REG_LR,
    UC_ARM_REG_C1_C0_2, UC_ARM_REG_FPEXC, UC_ARM_REG_PC)
from ground_data import HERE

DRIVER = r"""
#include "rise.h"
#include "ground.inc"
void sa_signal(unsigned e,Word a,unsigned i,float f,const float *p){}
void forge_log(int level,const char *msg,...){(void)level;(void)msg;}
#define EXPECT(x) do{if(!(x))return __LINE__;}while(0)
unsigned test(unsigned bottle){
    Word a=0x40000,m=0x50000,e=0x60000,manager=0x70000;
    base=0x80000u-0x1851fe0u;
    U(base,0x1851fe0)=manager;
    U(manager,0x1c)=m;
    U(m,0x17b0)=300;
    U(a,0x13c4)=e;
    H(e,0x356)=bottle;
    H(a,0x3054)=1;
    U(a,0x30cc)=0x90000;
    U(a,0x30d0)=m;
    power_event(RISE_ENTER,a);
    const unsigned sizes[]={15000,7000,10000,5000,7000,5000};
    EXPECT(power_state.limit==sizes[bottle]);
    combat.assist=3600;
    remember_hit(a,0,26,4122);
    resolve_hits(a);
    EXPECT(power_state.charge==0);
    BYTE(a,0x30d4)=1;
    BYTE(m,0x1054)=1;
    resolve_hits(a);
    EXPECT(power_state.charge==0);
    BYTE(m,0x1054)=0;
    resolve_hits(a);resolve_hits(a);
    EXPECT(power_state.charge==650);
    U(a,0x332c)=30;
    for(unsigned i=0;i<299;i++)tick_power(a,1);
    EXPECT(U(a,0x332c)==30&&power_state.charge==650);
    tick_power(a,1);
    EXPECT(U(a,0x332c)==35&&power_state.charge==150);
    BYTE(a,0x2749)=U(a,0x3328)=1;
    for(unsigned i=0;i<300;i++)tick_power(a,1);
    EXPECT(U(a,0x332c)==35&&!power_state.charge);
    F(a,0x30b8)=F(a,0x30b4)=1;
    scale_hit(a,impacts+51,true);
    EXPECT(F(a,0x30b8)>1.1499f&&F(a,0x30b8)<1.1501f);
    EXPECT(combat.assist==3000);
    power_state.charge=sizes[bottle]-650;
    ++H(a,0x3054);remember_hit(a,0,26,4122);resolve_hits(a);
    EXPECT(power_state.high==2700&&!power_state.charge);
    power_event(RISE_AREA,a);
    for(unsigned i=0;i<2699;i++)tick_power(a,1);
    EXPECT(power_state.high==1&&combat.assist==301);
    tick_power(a,1);EXPECT(power_state.high==0);
    for(unsigned i=0;i<300;i++)tick_power(a,1);
    EXPECT(!combat.assist);
    adjust_gauge(a,-50);EXPECT(!U(a,0x332c));
    adjust_gauge(a,40);EXPECT(U(a,0x332c)==40);
    U(a,0x3340)=1;adjust_gauge(a,-4);EXPECT(U(a,0x332c)==40);
    power_event(RISE_EXIT,0);EXPECT(!sa_hud.live);
    return 0;
}
"""

def probe(run,driver,name,count):
    if run.parent!=HERE.parents[1]/'02_build/latest/runs' or not (run/'.mhgu-task').exists():
        raise ValueError(run)
    src=run/(name+'.c')
    src.write_text(driver,'ascii')
    elf=run/(name+'.elf')
    cc=os.environ.get('ARM_CC') or shutil.which('arm-none-eabi-gcc')
    subprocess.run([cc,'-std=c11','-mcpu=cortex-a57','-marm','-mfpu=vfpv3-d16','-mfloat-abi=softfp',
                    '-O2','-ffunction-sections','-fdata-sections','-ffreestanding','-nostdlib','-I',HERE,
                    '-I',run,'-I',HERE.parent/'rise_common','-I',HERE.parent/'rise_charge_blade',
                    '-Wl,--gc-sections,-e,test,-Ttext=0x10000',src,'-o',elf],check=True)
    with elf.open('rb') as f:
        obj=ELFFile(f)
        for phial in range(count):
            vm=Uc(UC_ARCH_ARM,UC_MODE_ARM)
            vm.mem_map(0,0x100000)
            vm.reg_write(UC_ARM_REG_C1_C0_2,0xf00000)
            vm.reg_write(UC_ARM_REG_FPEXC,0x40000000)
            for seg in obj.iter_segments():
                if seg.header.p_type=='PT_LOAD':vm.mem_write(seg.header.p_vaddr,seg.data())
            vm.reg_write(UC_ARM_REG_R0,phial)
            vm.reg_write(UC_ARM_REG_SP,0xf0000)
            vm.reg_write(UC_ARM_REG_LR,0xf8000)
            vm.emu_start(obj.header.e_entry,0xf8000,count=3000000)
            assert vm.reg_read(UC_ARM_REG_PC)==0xf8000
            result=vm.reg_read(UC_ARM_REG_R0)
            assert result==0,(phial,'driver line',result)
def test(run):
    probe(run,DRIVER,'probe_power',6)
    print('ARM gauges: six phials, real vs missing/duplicate/stale contacts, recovery, decay, multipliers, timers and reset passed')

if __name__=='__main__':
    test(Path(sys.argv[1]).resolve())
