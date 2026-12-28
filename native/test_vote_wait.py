import sys,struct
from pathlib import Path
sys.path.insert(0,'../cups/testlibs')
from unicorn import *
from unicorn.ppc_const import *
from elftools.elf.elffile import ELFFile
for folder,base in [(Path('HideNSeek/src/bin'),0x808dd400),(Path('qol-native/bin'),0x817d0000)]:
 u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
 u.mem_map(0x80000000,0x1a00000)
 u.mem_write(base,(folder/'HideNSeekP.bin').read_bytes())
 with open(folder/'HideNSeekP.o','rb') as f:
  sym={x.name:x['st_value'] for x in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
 def reg(i,v):u.reg_write(UC_PPC_REG_0+i,v&0xffffffff)
 def get(i):return u.reg_read(UC_PPC_REG_0+i)
 def word(a,v):u.mem_write(a,struct.pack('>I',v))
 def run(key,*args):
  for i,val in enumerate(args):reg(3+i,val)
  u.reg_write(UC_PPC_REG_LR,0x80001000)
  u.emu_start(sym[key],0x80001000,count=30000)
  assert u.reg_read(UC_PPC_REG_PC)==0x80001000
  return get(3)
 def hook(u,a,n,d):
  if a==0x801aad74:reg(3,now)
  elif a==0x8015e2bc:word(get(4)+52,96);reg(3,1)
  elif a==0x8015e834:u.mem_write(get(4),struct.pack('>24I',*status));reg(3,96)
  elif a==0x80005f34:u.mem_write(get(3),bytes(u.mem_read(get(4),get(5))))
 for a in [0x801aad74,0x8015e2bc,0x8015e568,0x8015e834,0x80005f34,0x8065a34c,0x806441e8]:
  word(a,0x4e800020);u.hook_add(UC_HOOK_CODE,hook,begin=a,end=a)
 reg(1,0x81008000)
 packet=0x81140008
 status=[10,20,2]+[0]*18+[0x484e5303,42,0xffffffff^42]
 word(sym['lastSkinCookie'],10);word(sym['lastSkinCookie']+4,20);word(sym['lastSkinSlot'],2)
 now=0xf0000000
 for timeout in (True,False):
  word(sym['desktopWaiting'],42)
  run('skinPlayerData',packet-8,23,23,16,0,1)
  for index in (0,1,2,21,22,23):
   status[index]^=1
   now+=20000000
   run('votePageTick',0x81160000)
   run('exportVote',0x81144000,packet,56)
   assert u.mem_read(packet+22,1)==b'C'
   status[index]^=1
  now+=20000000
  if timeout:now+=12*60750000
  else:run('votePageTick',0x81160000)
  run('exportVote',0x81144000,packet,56)
  assert u.mem_read(packet+22,1)==bytes([16])
 word(sym['desktopWaiting'],0)
 run('skinPlayerData',packet-8,23,23,255,0,1)
 assert u.mem_read(packet+22,1)==bytes([255])
 print(folder,'vote completion, stale status, timeout and no monitor passed')
