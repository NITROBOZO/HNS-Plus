"""Capture the PAL HNS installer's writes as fixed-address Kamek commands."""
from pathlib import Path
import sys,struct,shutil,xml.etree.ElementTree as ET
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'cups/testlibs'))
from unicorn import *
from unicorn.ppc_const import *
mod=root.parent.parent/'outputs/Dolphin-HNS-Test/Mods/HNS-Nintendo'
stage=root
stage.mkdir(parents=True,exist_ok=True)
native=root/'bin'
blob=(native/'HideNSeekP.bin').read_bytes()
base=0x817d0000
# Fixed-address callbacks are compiled without Kamek relocations.
from elftools.elf.elffile import ELFFile
with open(native/'HideNSeekP.o','rb') as f:
 symbols=ELFFile(f).get_section_by_name('.symtab')
 starts={x['st_value'] for x in symbols.iter_symbols() if x['st_info']['type']=='STT_FUNC' and not x.name.startswith('_rest') and base<=x['st_value']<base+len(blob)}
(stage/'callbacks.txt').write_text(''.join(f'{a:08x}\n' for a in sorted(starts)))
u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
u.mem_map(0x80000000,0x1a00000)
u.mem_write(base,blob)
u.mem_write(0x80005f34,bytes.fromhex('4e800020'))
u.reg_write(UC_PPC_REG_1,0x81500000)
u.reg_write(UC_PPC_REG_LR,0x80001000)
writes=set()
def observe(u,t,a,n,v,d):
 if 0x814f0000<=a<0x81500100:return
 writes.update(range(a,a+n))
def copy(u,a,n,d):
 dst,src,size=[u.reg_read(UC_PPC_REG_0+i) for i in [3,4,5]]
 u.mem_write(dst,bytes(u.mem_read(src,size)))
 observe(u,0,dst,size,0,0)
u.hook_add(UC_HOOK_MEM_WRITE,observe)
u.hook_add(UC_HOOK_CODE,copy,begin=0x80005f34,end=0x80005f34)
# Match the existing loader's already-installed path. Native WFC is linked
# into the module and must never invoke the downloaded PPC bootstrap.
u.mem_write(0x800ede84,bytes.fromhex('4800007c'))
u.emu_start(int.from_bytes(blob[:4],'big'),0x80001000,count=100000)
assert u.reg_read(UC_PPC_REG_PC)==0x80001000,hex(u.reg_read(UC_PPC_REG_PC))
commands=bytearray()
for a in sorted(writes.copy()):
 if a not in writes:continue
 n=next(n for n in (4,2,1) if a%n==0 and set(range(a,a+n))<=writes)
 writes.difference_update(range(a,a+n))
 v=int.from_bytes(u.mem_read(a,n),'big')
 op={4:32,2:33,1:34}[n]
 if n==4 and v>>26==18 and not v&2:
  dest=a+((v&0x3fffffc)^0x2000000)-0x2000000
  if base<=dest<base+len(blob):
   op=64+(v&1)
   v=dest-base
 if n==4 and base<=v<base+len(blob):
  op=1
  v-=base
 commands.extend(struct.pack('>III',op<<24|0xfffffe,a,v))
(stage/'Code.pul').write_bytes(struct.pack('>8I',0x4b616d65,0x6b000003,0,len(blob),0,0,32+len(blob)+len(commands),0)+blob+commands)

