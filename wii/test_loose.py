import sys,struct,mmap
from pathlib import Path
w=Path(__file__).resolve().parent
sys.path[:0]=[str(w),str(w.parents[2]/'cups/testlibs')]
from unicorn import *
from unicorn.ppc_const import *
from elftools.elf.elffile import ELFFile
from sd_setup import tree,pack_tree,unpack
assets=Path(sys.argv[1])
with (assets/'Sound/revo_kart.brsar').open('rb') as f:
 bank=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
 def sample(tag):
  i=bank.find(tag+b'\xfe\xff')
  assert i>=0
  return bank[i:i+int.from_bytes(bank[i+8:i+12],'big')]
 wave=sample(b'RWAR')
 samples={ext:sample(tag) for ext,tag in [('brwsd',b'RWSD'),('brbnk',b'RBNK'),('brseq',b'RSEQ')]}
for folder in [w/'out',w/'dolphin/standalone']:
 u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
 u.mem_map(0x80000000,0x1800000);u.mem_map(0x90000000,0x600000)
 u.mem_write(0x808dd400,(folder/'HideNSeekP.bin').read_bytes())
 with (folder/'HideNSeekP.o').open('rb') as f:
  sym={e.name:e['st_value'] for e in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
 def reg(i,v):u.reg_write(UC_PPC_REG_0+i,v&0xffffffff)
 def get(i):return u.reg_read(UC_PPC_REG_0+i)
 def words(p,*xs):u.mem_write(p,struct.pack('>'+str(len(xs))+'I',*xs))
 def rd(p,n):return bytes(u.mem_read(p,n))
 def string(p):return rd(p,128).split(bytes(1))[0]
 def run(fn,*args):
  for i,x in enumerate(args):reg(3+i,x)
  u.reg_write(UC_PPC_REG_LR,0x80001000)
  try:u.emu_start(sym[fn],0x80001000,count=3000000)
  except:print('PC',hex(u.reg_read(UC_PPC_REG_PC)));raise
  assert u.reg_read(UC_PPC_REG_PC)==0x80001000
 reg(1,0x81008000)
 code=(folder/'loose.bin').read_bytes()
 heap=0x90000000;hooks={};fail=False;fileid=163
 def hook(u,a,n,d):
  global dvd,heap
  x,y,z=get(3),get(4),get(5);r=1
  if a==0x8015df4c:r=1 if string(x)==b'/hns/patches' else -1
  elif a==0x8015e2bc:
   assert string(x)==b'/hns/loose.bin';dvd=code;words(y+52,len(dvd))
  elif a==0x8015e254:
   assert fileid!=164,'Unrelated group caused a disc read'
   dvd=patch[x-2];words(y+52,len(dvd))
  elif a==0x8015e834:
   assert y%32==z%32==0 and z>=len(dvd)
   u.mem_write(y,dvd.ljust(z,bytes(1)));r=-1 if fail else z
  elif a==0x80229814:
   if x>1000000:r=0x81200000
   else:r=heap;heap+=(x+31)&~31
  elif a==0x80005f34:u.mem_write(x,rd(y,z));r=x
  elif a==0x80005f84:u.mem_write(x,bytes([y&255])*z);r=x
  elif a==sym['_directWriteBranch']:hooks[x]=y
  elif a==0x8009fa10:r=0x80500000
  elif a==0x8009dfc0:words(z,1,0,0,capacity,0,len(wave))
  elif a==0x8009dfd0:words(get(6),fileid,0,capacity,0,len(wave))
  elif a==0x8009f260:r=0x80300000
  reg(3,r)
 for a in [0x8015df4c,0x8015e2bc,0x8015e254,0x8015e834,0x8015e568,0x80229814,0x80229ee0,0x801a162c,0x801a1710,0x80005f34,0x80005f84,0x801a25d0,0x80543b84,sym['_directWriteBranch'],0x80519508,0x8009fa10,0x8009dfc0,0x8009dfd0,0x8009f260]:
  words(a,0x4e800020);u.hook_add(UC_HOOK_CODE,hook,begin=a,end=a)
 words(0x81120034,2)
 run('rootEnter',0x81120000)
 assert hooks.get(0x80518f0c)==sym['patchArchive'] and hooks.get(0x800a2994)==sym['patchGroup'],hooks
 def fst(files):
  global patch
  patch=list(files.values())
  data=pack_tree({'patches':files})
  words(0x80000038,0x81130000);u.mem_write(0x81130000,data[32:])
 def apply(data,path):
  words(0x81110000,0,0,0x80600000,len(data),2)
  u.mem_write(0x80600000,bytes(data));u.mem_write(0x81111000,path+bytes(1))
  run('patchArchive',0x81110000,0x81111000,2,0)
  p,n=struct.unpack('>II',rd(0x81110008,8))
  return rd(p,n)
 raw=pack_tree({'a':{'a.bin':b'base','b.bin':b'to delete'},'b':{'a.bin':b'orig'}})
 fst({'1.[a]a.bin.Menu':b'new'*72,'99.a.bin.Menu':b'generic','b.bin.delete.Menu':b''})
 assert tree(apply(raw,b'/Scene/UI/Menu.szs'))=={'a':{'a.bin':b'new'*72},'b':{'a.bin':b'generic'}}
 fail=True;assert apply(raw,b'Menu.szs')==raw;fail=False
 def yaz(data):
  return b'Yaz0'+struct.pack('>I',len(data))+bytes(8)+b''.join(b'\xff'+data[i:i+8] for i in range(0,len(data),8))
 base=pack_tree({'.':{'old':{'orig.tpl':b'keep'},'t.bin':b'base'}})
 mod=pack_tree({'.':{'new':{'sub':{'one.tpl':b'first','two.tpl':b'second'}},'old':{'add.bin':b'add'},'t.bin':b'replace','course.kmp':b'blocked'}})
 for packed in (mod,yaz(mod)):
  fst({'50.Blue.Menu.szs':packed,'10.[new][sub]one.tpl.Menu':b'priority','[old]orig.tpl.delete.Menu':b'','[extra]file.dat.Menu':b'x'})
  assert tree(apply(base,b'/Scene/UI/Menu.szs'))=={'.':{'old':{'add.bin':b'add'},'t.bin':b'replace','new':{'sub':{'one.tpl':b'priority','two.tpl':b'second'}},'extra':{'file.dat':b'x'}}}
  assert apply(base,b'Other.szs')==base
 for broken in (yaz(mod)[:-20],bytes(80),mod[:40]+bytes([255])*70):
  fst({'bad.Menu.szs':broken})
  assert apply(base,b'Menu.szs')==base
 fst({'[..]bad.bin.Menu':b'x','course.kcl.Menu':b'x','[dir]test.slt.Menu':b'x'})
 assert apply(base,b'Menu.szs')==base

 real=unpack((assets/'Race/Kart/la_bike-rs.szs').read_bytes())
 fst({'driver_model.brres.la_bike-rs':b'test'})
 t=tree(apply(real,b'Race/Kart/la_bike-rs.szs'));assert t.get('.',t)['driver_model.brres']==b'test'
 fileid=163
 words(0x81110018,0x81112000);words(0x81112004,1);words(0x81111000,0x80700000)
 u.mem_write(0x80300000,b'GRP_VO_TEST\0')
 for ext,audio in samples.items():
  capacity=len(audio)
  for prefix in ('163','GRP_VO_TEST','163 GRP_VO_TEST'):
   fst({prefix+'.'+ext:audio+(wave if ext=='brwsd' else b'')})
   u.mem_write(0x80500000,audio[:4]+bytes(len(audio)-4))
   u.mem_write(0x80700000,bytes(len(wave)))
   run('patchGroup',0x81110000,2,3,0x81111000,0)
   assert rd(0x80500000,len(audio))==audio,(ext,prefix)
   if ext=='brwsd':assert rd(0x80700000,len(wave))==wave
 def rwav(buf,i):
  table,data=struct.unpack_from('>I4xI',buf,16)
  off,n=struct.unpack_from('>II',buf,table+16+i*12)
  return buf[data+off:data+off+n]
 audio=samples['brwsd'];capacity=len(audio)
 def loadbank(patches):
  fst(patches)
  u.mem_write(0x80500000,audio)
  u.mem_write(0x80700000,wave)
  run('patchGroup',0x81110000,2,3,0x81111000,0)
  return rd(0x80700000,len(wave))
 original=rwav(wave,0)
 assert len(original)<len(rwav(wave,1))
 for files in ({'163.1.brwav':original},{'GRP_VO_TEST.1.rwav':original},{'test.revo_kart.szs':pack_tree({'voice':{'163.1.brwav':original}})}):
  data=loadbank(files)
  assert rwav(data,0)==original and rwav(data,1)==original and rwav(data,2)==rwav(wave,2)
 assert loadbank({'163.1.brwav':bytes(32)})==wave
 assert loadbank({'163.100.brwav':original})==wave
 assert loadbank({'164.1.brwav':original})==wave
 fst({'voice.revo_kart.szs':yaz(pack_tree({'sounds':{'163.brwsd':audio+wave}}))})
 u.mem_write(0x80500000,audio[:4]+bytes(len(audio)-4))
 u.mem_write(0x80700000,bytes(len(wave)))
 run('patchGroup',0x81110000,2,3,0x81111000,0)
 assert rd(0x80500000,len(audio))==audio and rd(0x80700000,len(wave))==wave
 fileid=164
 run('patchGroup',0x81110000,2,3,0x81111000,0)
 fileid=163
 print(folder,'nested additions, raw/Yaz0 bundles, malformed data, individual RWAV and bundled audio passed')

 audio=samples['brwsd'];capacity=32
 fst({'163.rwsd':audio+wave})
 u.mem_write(0x80500000,audio[:4]+bytes(64))
 run('patchGroup',0x81110000,2,3,0x81111000,0)
 assert rd(0x80500004,64)==bytes(64)
 run('HnsSoundFile',0,163);assert rd(get(3),len(audio))==audio
 run('HnsSoundWave',0,163);assert rd(get(3),len(wave))==wave
 print(folder,'module verification, U8 priority, removal, read failure, real Kart, audio and waves passed')

