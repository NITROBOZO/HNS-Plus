import sys,struct
from pathlib import Path
sys.path.insert(0,'../cups/testlibs')
from unicorn import *
from unicorn.ppc_const import *
from elftools.elf.elffile import ELFFile
for folder,base in [(Path("HideNSeek/wii/dolphin/standalone"),0x808dd400),(Path("HideNSeek/wii/out"),0x808dd400),(Path('HideNSeek/src/bin'),0x808dd400),(Path('qol-native/bin'),0x817d0000)]:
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
 u.mem_write(sym['HnsSkinSharing'],bytes([1]))
 if 'HnsAnimationNode' in sym:
  addr=0x81131000
  word(addr,0xffffffff)
  run('HnsAnimationNode',0,addr,0)
  assert u.mem_read(addr,4)==bytes(4)
  reg(4,addr);reg(5,addr+8);word(addr+12,0x1234)
  u.emu_start(sym['HnsAnimationNode'],0x80055594,count=20)
  assert u.reg_read(UC_PPC_REG_PC)==0x80055594 and get(8)==0x1234
  reg(1,0x81008000);word(addr,0x12)
  assert run('hnsMaterialCount',addr)==0
  mdl=addr+64
  word(addr,mdl);word(mdl,0x4d444c30);word(mdl+4,0x100);word(mdl+0x30,64)
  word(mdl+64,56);word(mdl+68,2)
  scene=addr+512;handle=scene+64
  word(handle,scene+128);word(handle+4,1)
  for model,h,target in [(0x12,handle,0x8056ab18),(mdl,0x13,0x8056ab18),(mdl,handle,0x8056aa40)]:
   word(scene+12,model);word(scene+16,h)
   reg(25,scene);reg(3,0x81002000)
   u.emu_start(sym['HnsSwapEntry'],target,count=3000)
   assert u.reg_read(UC_PPC_REG_PC)==target and get(1)==0x81008000 and get(3)==0x81002000
   if h==handle and model==mdl:assert get(5)==handle and get(4)==scene
  assert run('hnsMaterialCount',addr)==2
  word(mdl+68,3)
  assert not run('hnsMaterialCount',addr)
  for ptr,target in [(0,0x8056aafc),(mdl,0x8056aad8)]:
   reg(3,ptr)
   for off,op in enumerate([0x2c030000,0x41820044,0x4800001c]):word(0x8056aab0+off*4,op if off==0 else 0x60000000)
   word(0x8056aab8,0x41820044);word(0x8056aabc,0x4800001c)
   u.emu_start(0x8056aab0,target,count=5)
   assert u.reg_read(UC_PPC_REG_PC)==target
  print(folder,'missing and valid animation, material and TEV tests passed')
 calls=[];titles=[]
 def hook(u,a,n,d):
  if a==sym['SkinTitle']:titles.append((get(4),get(5)))
  elif a==0x801aad74:reg(3,now)
  elif a==0x8015e2bc:word(get(4)+52,96);reg(3,1)
  elif a==0x8015e834:u.mem_write(get(4),struct.pack('>24I',*status));reg(3,96)
  elif a==0x80005f34:u.mem_write(get(3),bytes(u.mem_read(get(4),get(5))))
  elif a==0x8065a34c:u.mem_write(get(3),bytes(u.mem_read(get(4),56)))
  elif a in (0x80661ce8,0x80662034):calls.append(a)
  elif a==0x8019b884:reg(3,32)
  elif a in (0x8019c800,0x8019ca80):reg(3,0)
 for a in [0x801aad74,0x8015e2bc,0x8015e568,0x8015e834,0x80005f34,0x8065a34c,0x806441e8,0x80661ce8,0x80662034,0x8019c800,0x8019b884,0x8019ca80,sym['SkinTitle']]:
  word(a,0x4e800020);u.hook_add(UC_HOOK_CODE,hook,begin=a,end=a)
 reg(1,0x81008000)
 handler=0x81140000
 net=0x81160000
 out=handler+2048
 word(0x809c20d8,net);word(0x809c2100,handler)
 word(handler+40,1234)
 u.mem_write(handler+61,b'\x01')
 u.mem_write(handler+24,b'\x00\x07')
 u.mem_write(handler+32,b'\xff\xff')
 u.mem_write(handler+30,b'\x10')
 def incoming(aid,state,round=1234):
  b=bytearray(u.mem_read(handler+8,56))
  b[16]=128+32*(state&1);b[24]=128+32*(state>>1)
  b[32:36]=struct.pack('>I',round)
  u.mem_write(out,bytes(b))
  run('HnsImport',out+128,out,56,aid)
  assert u.mem_read(out+144,2)==b'\0\x07' and u.mem_read(out+152,2)==b'\xff\xff'
 def outgoing():
  run('exportVote',out,handler+8,56)
  b=u.mem_read(out,56)
  assert b[22]==16
  return ((b[16]>>5)&1)|((b[24]>>4)&2)
 def decide():run('decideWhenReady',handler)
 def page():run('votePageTick',0x81180000)
 now=0xf0000000
 for timeout in (True,False):
  run('ResetCups');calls.clear();word(net+72,4095)
  for aid in range(1,12):incoming(aid,3)
  incoming(11,0);decide();assert not calls and outgoing()==3
  incoming(11,3);decide();assert not calls and outgoing()==1
  page()
  for aid in range(1,11):incoming(aid,2)
  incoming(11,2,1233);decide();assert not calls
  if timeout:
   now+=12*60750000-1
   decide();assert not calls
   now+=1
  else:incoming(11,2)
  decide();assert calls==[0x80661ce8,0x80662034],calls
 run('ResetCups')
 u.mem_write(net+89,b'\x01\0')
 if 'DesktopPending' in sym:
  for name,val in [('hasVoteMonitor',1),('lastSkinSlot',2),('lastChoice',0x11717),('voteToken',42),('lastSkinCookie',10)]:
   word(sym[name],val)
  word(sym['lastSkinCookie']+4,20)
  status=[10,20,2]+[0]*16+[42,0x534b0101,0x484e5303,42,~42&0xffffffff]
  page();assert outgoing()==3
  now+=20000000;status[20]=0x534b0102;status[22:]=[0,0xffffffff]
  page();assert outgoing()==0 and run('DesktopProgress')==258
  incoming(0,1);now+=20000000;page();assert outgoing()==0
  for ticket in (42,43):
   status[19]=ticket;status[20]=0x534b0202;status[22:]=[ticket,~ticket&0xffffffff]
   now+=20000000;page();assert outgoing()==(2 if ticket==43 else 0)
  assert run('DesktopProgress')==514
 else:
  word(sym['requested'],0x11717);word(sym['selection'],0x11717)
  incoming(0,1);page();assert outgoing()==0
  word(sym['confirmed'],1);page();assert outgoing()==2
 if folder.name=='standalone':
  word(sym['progress'],0x101)
  u.mem_write(handler+61,b'\x02')
  page();assert titles[-1]==(257,0)
  word(sym['progress'],0x102)
  page();assert titles[-1]==(258,2)
  print('Final ready and incomplete vote title updates passed')
 print(folder,'12 players, stale responses, late skin, unchanged vote and 12s timeout passed')

