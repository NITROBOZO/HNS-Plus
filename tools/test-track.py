from pathlib import Path
import sys,itertools,struct
from unicorn import *
from unicorn.ppc_const import *
from elftools.elf.elffile import ELFFile
for folder,base in [(Path('src/bin'),0x808dd400),(Path(sys.argv[1]),0x817d0000)]:
 blob=(folder/'HideNSeekP.bin').read_bytes()
 with open(folder/'HideNSeekP.o','rb') as f:
  sym={e.name:e['st_value'] for e in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
 u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
 u.mem_map(0x80000000,0x1a00000)
 u.mem_write(base,blob)
 def reg(n,v):u.reg_write(UC_PPC_REG_0+n,v)
 def get(n):return u.reg_read(UC_PPC_REG_0+n)
 def word(a,v):u.mem_write(a,struct.pack('>I',v))
 def run(n,stop=0x80001000):
  u.reg_write(UC_PPC_REG_LR,0x80001000)
  u.emu_start(sym[n],stop,count=30000)
  assert u.reg_read(UC_PPC_REG_PC)==stop,n
 reg(1,0x81008000)

 net,data,race=0x81100000,0x81200000,0x81300000
 for k,v in [('RKNetController',net),('Racedata',data),('Raceinfo',race),('ENPTCRC',123)]:word(sym[k],v)
 def stub(name,value):
  word(sym[name],0x38600000+value)
  word(sym[name]+4,0x4e800020)
 stub('DWC_GetServerAid',0)
 guest=False
 stub('DWC_IsServerMyself',1)
 stub('OSDisableInterrupts',1)
 stub('OSRestoreInterrupts',0)
 stub('DWC_CloseConnectionHard',0)
 calls=[]
 addr=sym['DWC_CloseConnectionHard']
 u.hook_add(UC_HOOK_CODE,lambda *_:calls.append(get(3)),begin=addr,end=addr)
 word(race+0x20,240)
 u.mem_write(data+0x24,bytes([6]))
 word(data+0x38+5*0xf0,4)
 u.mem_write(net+0x2920,bytes([0,1,2,3,4,6,255,255,255,255,255,255]))
 state=sym['HideNSeekData']+7+5*4
 def check(expected,aid=6,index=0,a=123,b=123,mask=64,sub=0,size=40,split=0x81400000,dc=0):
  calls.clear()
  u.mem_write(state,bytes(1))
  u.mem_write(net+0x2925,bytes([aid]))
  word(net+0x291c,sub)
  word(net+0x48+0x58*sub,mask)
  word(net+0x292c,dc)
  word(net+0x27a4+32*6,index)
  for bank,crc in enumerate((a,b)):
   p=0x81400000+bank*256
   word(net+0x150+48*bank+24,split+bank*256)
   word(p+8,p+32)
   word(p+32,p+64)
   word(p+40,size)
   word(p+64+24,crc)
  run('CheckTrackIdent')
  run('CheckTrackIdent')
  result=u.mem_read(state,1)[0]
  assert result==expected and calls==([6] if expected==2 and not guest else []),(result,expected,calls)
 check(1)
 check(1,index=1,sub=1,a=999)
 check(0,a=999)
 check(0,a=0,b=0)
 check(2,a=456,b=456)
 for bad in (12,255):check(0,aid=bad)
 for bad in (0,1,0x524d4368,0x817ffffc):check(0,split=bad)
 check(0,index=2)
 check(0,mask=0)
 check(0,dc=64)
 check(0,size=16)
 check(0,aid=0,mask=1)
 for i in range(1,12):
  u.mem_write(net+0x2925,bytes([i]))
  for bank in (0,1):
   word(net+0x150+48*bank+4*i,0x81400000+256*bank)
  check(1,aid=i,mask=1<<i)
 guest=True
 stub('DWC_IsServerMyself',0)
 u.ctl_remove_cache(sym['DWC_IsServerMyself'],sym['DWC_IsServerMyself']+8)
 check(2,a=456,b=456)
 print(folder,'sparse AIDs, bank switches, malformed packets, disconnects, host exclusion and single mismatch kick passed')
