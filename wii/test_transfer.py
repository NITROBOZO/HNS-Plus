import sys,struct,io,tempfile,time,os,re
from pathlib import Path
w=Path(__file__).resolve().parent
chat=w.parent.parent
sys.path[:0]=[str(chat/'sshlib'),str(chat.parent/'cups/testlibs'),str(chat)]
from unicorn import *
from unicorn.ppc_const import *
from elftools.elf.elffile import ELFFile
import bozo_skins as b
from sd_setup import prepare,tree
temp=tempfile.TemporaryDirectory()
b.ROOT=Path(temp.name)
me='529280977436'
peers=[str(387547056667+i) for i in range(11)]
b.membership=lambda fc:(True,set(peers))
secret=os.urandom(64)
(b.ROOT/(me+'.wii')).write_bytes(secret+bytes(24))
name='la_bike-rs.szs'
stock=(Path(sys.argv[1])/name).read_bytes()
raw,local=prepare(stock,chat/'AuroraTeto/Aurora'/name)
_,remote=prepare(stock,chat/'AuroraTeto/Teto'/name)
for fc in peers:
 b.combos[fc]=bytes(remote)
 b.choices[fc]=(time.monotonic()+300,dict(name=name,hash=b.digest(remote)))
files={'file/hns/Wii/base/'+name:raw,'file/hns/Wii/send/'+name:local,'file/hns/Wii/%016x.key'%int(me):secret+bytes(32)}
for i in range(12):files[f'file/hns/Wii/{i}.szs']=b''
u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
u.mem_map(0x80000000,0x1a00000)
direct='standalone' in sys.argv
folder=w/('dolphin/standalone' if direct else 'out')
u.mem_write(0x808dd400,(folder/'HideNSeekP.bin').read_bytes())
with (folder/'HideNSeekP.o').open('rb') as f:
 sym={e.name:e['st_value'] for e in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
def reg(n,v):u.reg_write(UC_PPC_REG_0+n,v&0xffffffff)
def get(n):return u.reg_read(UC_PPC_REG_0+n)
def word(a,v):u.mem_write(a,struct.pack('>I',v))
def read(a,n):return bytes(u.mem_read(a,n))
def string(p):return read(p,220).split(b'\0')[0].decode()
def run(fn,*args):
 for i,x in enumerate(args):reg(3+i,x)
 u.reg_write(UC_PPC_REG_LR,0x80001000)
 try:u.emu_start(sym[fn],0x80001000,count=850000000)
 except Exception:print('PC',hex(u.reg_read(UC_PPC_REG_PC)));raise
 assert u.reg_read(UC_PPC_REG_PC)==0x80001000,hex(u.reg_read(UC_PPC_REG_PC))
 return get(3)
reg(1,0x81008000)
u.reg_write(UC_PPC_REG_MSR,0x2000)
word(0x809c2108,0x81110000);word(0x81110000,0x01000000)
u.mem_write(0x811100b0,int(me).to_bytes(8,'big'))
class Fake:
 def reply(self,status,data=b''):
  assert status==200,status
  return b'HTTP/1.0 200 OK\r\n\r\n'+data
def hook(u,a,n,d):
 global fd,pos,req,res,serial,ticks,dvd
 x,y,z=get(3),get(4),get(5)
 r=0
 if a in (0x80005f34,0x8000f1f0):u.mem_write(x,read(y,z));r=x
 elif a==0x80005f84:u.mem_write(x,bytes([y])*z);r=x
 elif a==0x80011938:
  fmt=string(z);args=[]
  for i,s in enumerate(re.findall('%[0-9]*[sxduc]',fmt)):
   v=get(i+6);args.append(string(v) if s=='%s' else v)
  out=(fmt%tuple(args)).encode();assert len(out)<y
  u.mem_write(x,out+b'\0');r=len(out)
 elif a==0x80008e84:r=0x81120000;word(r+0x24,1)
 elif a==0x80229814:r=0x81130000 if x==0x4400 else 0x81500000 if z==1 else 0x81200000
 elif a==0x801a9e84:serial=z;r=1
 elif a==0x801aad5c:r=14;reg(4,123)
 elif a==0x801aad74:r=ticks
 elif a==0x801aaca8:
  ticks+=y
  if case==(2 if direct else 1):
   # Change a model twice after the original roster has fully loaded.
   done=int.from_bytes(read(sym['progress'],4),'big')
   if done in (0x0b0b,0x0c0c):
    changed=local if done==0x0b0b else remote
    b.combos[peers[-1]]=bytes(changed)
    b.choices[peers[-1]]=(time.monotonic()+300,dict(name=name,hash=b.digest(changed)))
    word(sym['scan'],done)

 elif a==0x8019c800:
  fd=string(x);pos=0;r=0 if fd in files else -12
 elif a==0x8019b43c:files[string(x)]=b''
 elif a==0x8019b884:
  files[fd]=files[fd][:pos]+read(y,z);pos+=z;r=z
 elif a==0x8019b7a4:
  part=files[fd][pos:pos+z];u.mem_write(y,part);pos+=len(part);r=len(part)
 elif a==0x8015df4c:r=1 if string(x) in files or string(x)==marker or (case>=2 and string(x) in ('/hns/disc-base.bin','/hns/enroll.bin')) else -1
 elif a==0x8015e2bc:
  dvd=stock if string(x)=='/Race/Kart/'+name else files.get(string(x).replace('/hns/local/','file/hns/My Stuff/'))
  if dvd:word(y+0x34,len(dvd));r=1
 elif a==0x8015e834:
  offset=get(6)
  assert z%32==0 and y%32==0 and offset%32==0 and offset+z<=(len(dvd)+31)&~31
  u.mem_write(y,dvd[offset:offset+z].ljust(z,bytes(1)));r=z
 elif a==0x8015e568:r=1
 elif a==0x801938f8:
  fd=string(x);pos=0;r=4 if fd in files or fd=="/dev/es" else -1
 elif a==0x801945e0:
  assert fd=="/dev/es" and y==48 and z==1 and get(6)==2
  u.mem_write(int.from_bytes(read(get(7)+8,4),'big'),os.urandom(60))
 elif a==0x80193c80:
  u.mem_write(y,bytes(files[fd][:z]));r=min(len(files[fd]),z)
 elif a==0x80193e88:
  files[fd]=files[fd][:pos]+read(y,z);pos+=z;r=z
 elif a==0x801ecff4:req=b'';res=None;r=7
 elif a==0x801ed4c8:req+=read(y,z);r=z
 elif a==0x801ed47c:
  if res is None:
   hdr,p=req.split(b'\r\n\r\n',1);assert hdr.startswith(b'POST /wii-transfer ')
   h=Fake();h.headers={'Content-Length':str(len(p)), 'X-Forwarded-For':'127.0.0.1'};h.rfile=io.BytesIO(p)
   res=b.wii_handle(h)
   requests.append(len(res))
   if corrupt:res=res[:-1]+bytes([res[-1]^1])
  chunk=res[:min(8192,z)];res=res[len(chunk):];r=len(chunk)
  if chunk:u.mem_write(y,chunk)
 reg(3,r)
for a in [0x8019c800,0x8019ca80,0x8019b7a4,0x8019b884,0x8019b43c,0x801945e0,0x8015e2bc,0x8015e834,0x8015e568,0x8015df4c,0x801a25d0,0x80005f34,0x8000f1f0,0x80005f84,0x80011938,0x80008e84,0x80229814,0x80229b84,0x801a9e84,0x801aa58c,0x801aad5c,0x801aad74,0x801aaca8,0x801938f8,0x80193c80,0x80193e88,0x80193ad8,0x801ecff4,0x801ed4c8,0x801ed47c,0x801ed0e4,0x801ed4ec,0x801ed270,0x801a65ac,0x801a65d4]:
 word(a,0x4e800020);u.hook_add(UC_HOOK_CODE,hook,begin=a,end=a)
word(0x80543b84,0x4e800020)
word(0x81120034,2)
marker=None;case=-1
run('rootEnter',0x81120000)
assert int.from_bytes(read(sym['workspace'],4),'big')==0x81200000
import hashlib
ident=os.urandom(8)
save=0x81400000
word(0x809bd748,save)
def verify(fc,ip,nonce,proof):
 assert fc==me and ip=='127.0.0.1'
 return hashlib.sha256(f'bozo-skins-v1/{nonce}/{pid}/{uid}'.encode()).hexdigest()==proof
b.profile_matches=verify
for case,corrupt in enumerate((True,False,False,False,False,False)):
 if direct and case<2:continue
 if case>=2:
  slot=case-2
  if not slot:
   import nacl.bindings as sodium,hmac
   b.drive_keys(ident)
   key=hmac.digest((b.ROOT/'drive-master').read_bytes(),b'hns-wii-enrollment-v1','sha256')
   u.mem_write(sym['serverPublic'],sodium.crypto_scalarmult_base(key))
   files['file/hns/Wii/auto.bin']=bytes(96)
   del files['file/hns/Wii/%016x.key'%int(me)]
   del files['file/hns/Wii/base/'+name]
   u.mem_write(sym['cached'],bytes(72*12))
  me=f'{529280977436+slot:012d}'
  pid=int(me)&0xffffffff
  uid=0x4abcde98765+slot
  u.mem_write(0x811100b0,int(me).to_bytes(8,'big'))
  u.mem_write(save+0x36,slot.to_bytes(2,'big'))
  dwc=save+0x38+slot*0x93f0+0x8fb8
  u.mem_write(dwc+0x10,uid.to_bytes(8,'big'))
  word(dwc+0x1c,pid)
 u.mem_write(sym["HnsMyStuff"],bytes([int(case not in (3,5))]))
 marker=None
 expected_pack=local
 local_file=chat/'AuroraTeto/Aurora'/name
 if case>=2:
  marker='/hns/share-usb.bin' if case in (2,4) else '/hns/share-local.bin'
  prefix='file/hnsPlusTest/My Stuff/' if case in (2,4) else 'file/hns/My Stuff/'
  if direct:marker='/hns/share-local.bin';prefix='file/hns/My Stuff/'
  for key in list(files):
   if '/My Stuff/' in key:del files[key]
  local_file=chat/'UAraw'/name
  expected_pack=prepare(stock,local_file)[1] if case<4 else b''
  if case in (2,5):files[prefix+name]=local_file.read_bytes()
  if case==3:files['/hns/patches/'+name]=local_file.read_bytes()
  else:files.pop('/hns/patches/'+name,None)
  if case==4:files[prefix+name]=b'Yaz0'+(256).to_bytes(4,'big')+bytes(18)
  files[prefix+'la_bike-mr.szs']=local_file.read_bytes()
 requests=[];ticks=0
 run('WiiReset');run('WiiSelect',23,23)
 packet=0x81140008
 assert read(sym['waiting'],4)==bytes.fromhex('00000001')
 run('WiiPoll',1)
 assert run('WiiPending')==1
 if case==2:
  corrupt=True
  run('worker',serial)
  assert files['file/hns/Wii/auto.bin']==bytes(96) and len(requests)==1
  corrupt=False
  run('WiiReset');run('WiiSelect',23,23)
 run('worker',serial)
 if case>=2:
  device=files['hnsauto.bin' if direct else 'file/hns/Wii/auto.bin']
  assert device[:64]==b.drive_keys(device[72:80])
 assert run('WiiPending')==int(corrupt),(case,len(requests),[int.from_bytes(read(sym[k],4),'big') for k in ['generation','waiting','scan','confirmed','selection','progress']],serial,fd,pos)
 assert corrupt or run('WiiProgress')==(0x0d0d if case==(2 if direct else 1) else 0x0b0b)
 mask=int.from_bytes(read(sym['mask'],4),'big')
 print('published',hex(mask),'transactions',len(requests),flush=True)
 assert mask==(0x800 if corrupt else 0xfff if expected_pack else 0x7ff)
 if expected_pack:assert b.combos[me]==expected_pack
 else:assert not (me in b.combos)
 if corrupt:continue
 for i in range(12 if expected_pack else 11):
  data=files[f'hns{i}.tmp' if direct else f'file/hns/Wii/{i}.szs']
  actual=tree(data)
  expected=tree((local_file if i==11 else chat/'AuroraTeto/Teto'/name).read_bytes())
  for k in ('driver_model.brres','kart_model.brres'):
   assert actual.get('.',actual)[k]==expected.get('.',expected)[k],(i,k)
 for fc in peers+([me] if expected_pack else []):
  path=('/hns/skins/%016x/la_bike-rs'%int(fc)).encode()
  u.mem_write(0x81100000,path+b'\0')
  assert run('WiiLookup',0x81100000)==1
  if direct and fc==me:
   ptr=run('loadSkinFile',0x81100000,0,1,2,0,0,0x81100100)
   assert ptr and read(ptr,len(data))==data
assert len(requests)>2
print('PowerPC upload, authenticated reply rejection, 12 models, cache and per-player lookup passed')

