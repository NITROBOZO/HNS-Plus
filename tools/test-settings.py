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
 reg(24,sym['RKNetController']&0xffff0000)
 word(sym['RKNetController'],0x81010000)
 u.mem_write(0x8101005a,b'\x03')
 for values in itertools.product(*(range(n) for n in (2,2,2,3,3,2,2,2,2,4,2,2))):
  mode,*rules=values
  u.mem_write(sym['HnsRules'],bytes([0]+rules))
  packet=0x01000005|(mode<<8)
  reg(4,packet)
  run('HostFlags',sym['HostFlagsHook']+4)
  sent=get(4)
  assert sent==packet+sum(x<<n for x,n in zip(rules,[23,22,20,18,17,16,15,14,12,11,10]))
  assert u.mem_read(sym['HnsActiveExtra'],3)==bytes(rules[8:])
  run('RaceCountMod')
  expected=((1,3,0)[rules[2]],0,1,3)[rules[8]]
  assert get(0)==expected
  run('FlagReset')
  assert u.mem_read(sym['HnsActiveExtra'],3)==bytes(3)
  reg(3,sent);reg(4,3);run('GuestFlags')
  assert get(3)==packet,(hex(get(3)),hex(packet))
  run('RaceCountMod');assert get(0)==expected
  assert u.mem_read(0x800002b0,8)+u.mem_read(sym['Showdown'],1)+u.mem_read(sym['HnsActiveExtra'],3)==bytes(values)
  assert u.mem_read(sym['HnsRules'],12)==bytes([0]+rules)
 for chat in range(96):
  reg(4,0x04000000|(chat<<8))
  run('HostFlags',sym['HostFlagsHook']+4)
  assert u.mem_read(sym['HnsRules'],12)==bytes([0]+rules)
  assert u.mem_read(0x800002b0,8)+u.mem_read(sym['Showdown'],1)+u.mem_read(sym['HnsActiveExtra'],3)==bytes(values)
 run('FlagReset')
 reg(3,sent);reg(4,2);run('GuestFlags')
 assert get(3)==0 and u.mem_read(sym['HnsActiveExtra'],3)==bytes(3)
 print(folder,'18432 start packets and 96 chat messages passed')
 # Exercise compiled page handlers. Stub game drawing/input, not HNS logic.
 s,p=0x81100000,0x81110000
 word(sym['current'],s)
 word(s,p);word(p+8,4)
 u.reg_write(UC_PPC_REG_MSR,0x2000)
 labels={}
 def record(u,a,n,d):labels[get(3)]=get(4)
 for addr in [0x805e8368,0x8063ddb4,0x807e987c,0x805bdaf0,0x805be130,0x8060247c]:
  word(addr,0x4e800020)
  if addr==0x805e8368:
   word(addr,0x38600000);word(addr+4,0x4e800020)
  elif addr in (0x8063ddb4,0x807e987c):
   u.hook_add(UC_HOOK_CODE,record,begin=addr,end=addr)
 # Exercise the actual PPC NAND calls against a simulated per-profile filesystem.
 disk={}; handles={}; faults=set()
 def nand(u,a,n,d):
  result=0
  if a in (0x8019c800,0x8019b43c):
   name=bytes(u.mem_read(get(3),13)).split(bytes(1))[0]
   assert name in (b'hnsplus0.dat',b'hnsplus1.dat')
   if a==0x8019b43c:
    assert get(4)==0x30
    disk[name]=b''
   elif name not in disk:result=-12
   else:handles[get(4)]=name
  elif a==0x8019ca80:handles.pop(get(3))
  else:
   name=handles[get(3)]
   assert get(4)%32==0 and get(5)==64
   if a==0x8019b884:
    disk[name]=bytes(u.mem_read(get(4),16 if 'short' in faults else 64))
   else:u.mem_write(get(4),disk[name])
   result=len(disk[name])
  reg(3,result&0xffffffff)
 for addr in [0x8019c800,0x8019b43c,0x8019ca80,0x8019b884,0x8019b7a4]:
  word(addr,0x4e800020)
  u.hook_add(UC_HOOK_CODE,nand,begin=addr,end=addr)
 word(0x80601a60,0x4e800020)
 # Settings: 4 pointers, vtable, two actions, 4 values, hidden snapshots.
 first=s+16+25*4+40+16+56*5+4
 for i in range(8):word(first+0x254*i+0x240,i)
 radio=first+8*0x254
 for i in range(6):word(radio+i*0x298+0x294,0x81200000+i*0x1000)
 for addr in [0x80605f24,0x80605d74,0x8063f0c0,0x8063f16c,0x8051bed0,0x8051af84]:word(addr,0x4e800020)
 def click(i):
  reg(3,p);reg(4,first+i*0x254);run('settingsClick')
 vt=int.from_bytes(u.mem_read(sym["radioClick"],4),"big")
 sym["radioHandler"]=int.from_bytes(u.mem_read(vt+8,4),"big")
 def choose(i,v):
  reg(4,radio+i*0x298);reg(6,v);run('radioHandler')
 # The pointer scan uses +0x70 even for invisible controls. Retain the
 # previous page's hitboxes, as observed after leaving Froom on PAL.
 scroll=radio+6*0x298+12+4
 buttons=[first+j*0x254+0x174 for j in range(8)]
 radios=[radio+j*0x298+0x210 for j in range(6)]
 sliders=[scroll+j*0x5c8+0x218 for j in range(4)]
 back=p+0xb00+0x174
 for m in buttons+radios+sliders+[back]:word(m+0x70,1) # native load defaults
 def enabled(m):
  return int.from_bytes(u.mem_read(m+0x70,4),'big')
 def checkMasks():
  for group,offset in [(buttons,0x174),(radios,0x210),(sliders,0x218)]:
   for m in group:
    hidden=u.mem_read(m-offset+0x80,1)[0]
    assert enabled(m)==1-hidden,(hex(m),hidden,enabled(m))
 def checkGrid(ids):
  checkMasks()
  for k in (1,4):
   if k>=len(ids):continue
   assert enabled(buttons[k])
   y=130 if k==1 else 78
   for x in (-70,-35,0,35,70):
    for dy in (-15,0,15):
     hits=[j for j in range(len(ids)) if enabled(buttons[j]) and
           abs(x-155*(j%3-1))<72 and abs(y+dy-(130-52*(j//3)))<22]
     for row,m in enumerate(radios):
      if enabled(m) and abs(y+dy-(140-row*30))<14.2 and abs(x-15)<54:hits.append('stale radio')
     assert hits==[k],(x,y+dy,hits)
 for ctx,ids in [(0xc0,[1,2,3,4]),(0x8d,[1,2,3,5,6]),(0x9d,[1,2,3,5,6]),(0x91,[1,2,5,3])]:
  word(s+156,ctx)
  reg(3,s);reg(4,0);run('show');checkGrid(ids)
  for i in range(8):
   b=first+i*0x254
   assert u.mem_read(b+0x80,1)[0]==(i>=len(ids)),(ctx,i,labels,hex(first))
   assert u.mem_read(b+0x1e9,1)[0]==(i>=len(ids))
   if i>=len(ids):continue
   assert labels[b]==22400+ids[i]
   click(i);checkMasks()
   assert labels[p+0x290]==22400+ids[i]
   assert u.mem_read(radio+0x285,1)==bytes(1)
   if ids[i]==1:
    assert [labels[radio+j*0x298] for j in range(6)]==[22483,22511,22515,22516,22474,22478]
    choose(1,2);choose(2,1);choose(3,3);click(7)
    assert [labels[radio+j*0x298] for j in range(3)]==[22461,22484,22488]
    click(6);click(5)
    assert [u.mem_read(sym[k],1)[0] for k in ('HnsInput','HnsHeads','HnsSpeed')]==[2,1,3]
   elif ids[i]==6:
    for displayed,stored in enumerate((1,0,2)):
     choose(2,displayed);click(5)
     assert u.mem_read(sym['HnsRules']+3,1)[0]==stored
     click(i)
     assert int.from_bytes(u.mem_read(radio+2*0x298+0x204,4),'big')==displayed
    before=u.mem_read(sym['HnsRules'],12)
    choose(0,0);reg(3,p);run('backPress')
    assert u.mem_read(sym['HnsRules']+1,1)==bytes(1)
    click(i)
    for j in range(6):
     assert labels[radio+j*0x298]==22450+j
     choose(j,2 if j in (2,3) else 1)
    click(7)
    assert labels[radio]==22456 and labels[radio+0x298]==22457
    assert [labels[radio+j*0x298] for j in range(2,5)]==[22555,22556,22557]
    choose(0,1);choose(1,1);choose(2,3);choose(3,0);choose(4,0);click(6);click(5)
    assert u.mem_read(sym['HnsRules'],12)==bytes([0,1,1,2,2,1,1,0,1,3,1,1])
   else:
    reg(3,p);run('backPress')
   assert labels[p+0x290]==22400
   checkGrid(ids)
 u.mem_write(sym['HnsActiveExtra'],bytes([2,0,1]))
 for stored,displayed in enumerate((1,0,2)):
  u.mem_write(0x800002b3,bytes([stored]))
  reg(3,s);reg(4,7);run('show')
  assert int.from_bytes(u.mem_read(radio+2*0x298+0x204,4),'big')==displayed
 assert struct.unpack('>3I',u.mem_read(sym['TimerVals'],12))==(36000,18000,216000)
 word(radio+6*0x298+12,6)
 reg(3,s);run('panel')
 assert [labels[radio+i*0x298] for i in range(2,5)]==[22555,22556,22557]
 assert [int.from_bytes(u.mem_read(radio+i*0x298+0x204,4),'big') for i in range(2,5)]==[2,1,0]
 assert u.mem_read(sym['HnsRules']+9,3)==bytes([3,1,1])
 assert not any(enabled(m) for m in buttons+radios+sliders+[back])
 print(folder,'Menu and Froom pointer grid, hidden controls and preview input masks passed')
 assert all(u.mem_read(first+i*0x254+0x1e9,1)[0] for i in range(8))
 assert all(u.mem_read(radio+i*0x298+0x285,1)[0] for i in range(6))
 print(folder,'page contexts, category navigation, Froom paging, Save, Back and read-only preview passed')


 def restart():
  assert not handles
  u.mem_write(base,blob)
  reg(3,p);reg(4,0x5d);reg(5,0x81300000);run('HnsInitWithSettings')
 def values():
  return bytes(u.mem_read(k,1)[0] for k in struct.unpack('>38I',u.mem_read(sym['keys'],152)))
 disk.clear();restart()
 assert values()==bytes(38)
 def save(v):
  for k,x in zip(struct.unpack('>38I',u.mem_read(sym['keys'],152)),v):u.mem_write(k,bytes([x]))
  word(s+160,6);u.mem_write(radio+6*0x298,bytes([v[18],v[19],(1,0,2)[v[20]],*v[21:24]])+bytes([v[24]^1,v[25]]))
  u.mem_write(radio+6*0x298+8,bytes([v[35],v[36]^1,v[37]^1]))
  reg(3,s);run('savePanel')
 first_values=bytes([1]*13+[2,4,6,8,10,1,1,2,2,1,1,1,1,2,1,3,11,4,1,1,4,1,3,1,1])
 save(first_values);restart();assert values()==first_values,values()
 second_values=bytes([0,1]*13+[0]*12)
 save(second_values);restart();assert values()==second_values
 faults.add('short');save(first_values)
 assert u.mem_read(sym['saveFailed'],1)[0]==1
 faults.clear();restart();assert values()==second_values
 save(first_values);restart();assert values()==first_values
 disk[b'hnsplus1.dat']=bytes(64)
 restart();assert values()==second_values
 print(folder,'38 stored fields, clean boot, restart, short write, retry and corrupt record fallback passed')
 # Validate the course remap through every button, including wraparound.
 mapped=next(n for n in sym if n=='mapped' or n.startswith('mapped.part.'))
 def tracks(mode):
  u.mem_write(sym['HnsAlphabetical'],bytes([mode]))
  out=set()
  for col in range(10):
   word(sym['column'],col)
   for b in range(32):
    reg(3,b);run(mapped);out.add(get(3))
  return out
 assert len(tracks(0))==80 and tracks(0)==tracks(1)
 source=0x81240000
 word(0x805927d4,0x3c608124);word(0x805927d8,0x4e800020)
 u.mem_write(source,struct.pack('>144I',*range(144)))
 for aspect in range(3):
  u.mem_write(sym['fov'],bytes([aspect]));run('camera')
  actual=struct.unpack('>144I',u.mem_read(get(3),576))
  assert actual==tuple(i if not aspect else (i&~4)|(4 if aspect==1 else 0) for i in range(144))
 assert struct.unpack('>144I',u.mem_read(source,576))==tuple(range(144))
 print(folder,'both cup layouts, 80 unique tracks and all camera aspect modes passed')
 # Feed an artificial local controller into the compiled HUD updates.
 meter,data,info,players,racer,pad=range(0x81300000,0x81360000,0x10000)
 word(0x807ec3e0,0x4e800020)
 word(sym['Racedata'],data);word(sym['Raceinfo'],info)
 word(info+0xc,players);word(players,racer);word(racer+0x48,pad)
 u.mem_write(data+0x24,b'\x01')
 panes=[0x81400000+i*0x100 for i in range(14)]
 for i,ptr in enumerate(panes):word(meter+0x198+80+4*i,ptr)
 def inputs(mask,direction):
  u.mem_write(pad+0x2c,struct.pack('>H',mask))
  u.mem_write(pad+0x3a,bytes([direction]))
  reg(3,meter);run('inputTick')
  return [i for i,ptr in enumerate(panes[:13]) if u.mem_read(ptr+0xbb,1)[0]&1]
 u.mem_write(sym['HnsInput'],bytes([1]))
 def accelAt(x,y):
  for ptr in panes[5:7]:assert struct.unpack('>2f',u.mem_read(ptr+0x2c,8))==(x,y)
 assert inputs(0,0)==[0,5,7,9]
 accelAt(70,-10)
 assert inputs(15,1)==[1,6,8,10]
 assert inputs(0,3)==[3,5,7,9]
 for i in range(9):assert inputs(0,0)==[3,5,7,9]
 assert inputs(0,0)==[0,5,7,9]
 u.mem_write(sym['HnsInput'],bytes([2]))
 for direction in range(5):
  for ptr in panes[:5]:u.mem_write(ptr+0xbb,bytes([0xff]))
  assert inputs(0,direction)==[5,7,9]
  assert all(u.mem_read(ptr+0xbb,1)[0]==0xfe for ptr in panes[:5])
  assert inputs(15,direction)==[6,8,10]
 u.mem_write(sym['HnsBrake'],bytes([1]))
 assert inputs(16,3)==[5,7,9]
 assert inputs(11,1)==[6,7,10]
 u.mem_write(sym['HnsInput'],bytes([1]))
 assert inputs(16,3)==[3,5,7,9,12]
 accelAt(90,7)
 assert inputs(0,0)==[3,5,7,9,11]
 u.mem_write(sym['HnsActiveExtra'],bytes([0,1,1]))
 assert inputs(16,3)==[3,5,7,9]
 accelAt(70,-10)
 word(data+0x34,6)
 u.mem_write(sym['HnsHeads'],bytes([1]))
 reg(3,data);reg(6,0);run('iconCharacter');assert get(3)==6
 run('FlagReset')
 for heads,expected in [(0,6),(1,42)]:
  u.mem_write(sym['HnsHeads'],bytes([heads]))
  reg(3,data);reg(6,0);run('iconCharacter');assert get(3)==expected
 frames=[]
 def frame(u,a,n,d):frames.append(int(struct.unpack('>d',struct.pack('>Q',u.reg_read(UC_PPC_REG_FPR1)))[0]))
 for addr in [0x8063c820,0x8063cb20]:word(addr,0x4e800020)
 u.hook_add(UC_HOOK_CODE,frame,begin=0x8063cb20,end=0x8063cb20)
 for speed,digits,expected in [(0,0,[0]),(651,1,[6,11,5]),(8033,2,[8,0,11,3,3]),(12345,2,[1,2,3,11,4,5])]:
  frames.clear();reg(3,meter);reg(4,speed);reg(5,digits);run('drawDigits')
  assert frames==expected+[10]*(7-len(expected)),frames
 print(folder,'input panes, standard D-pad hold and Nunchuk D-pad hidden, minimap icons and speedometer digits passed')
 # Validate the selected HUD palette and preserve split-player slot colors.
 c0,c1=0x81510000,0x81510010
 def key(k,v):u.mem_write(sym[k],bytes([v]))
 def rgb(addr):return struct.unpack('>4H',u.mem_read(addr,8))
 for idx,expected in [(0,(255,255,255)),(1,(60,60,60)),(10,(36,224,255)),(11,(0,128,128))]:
  key('HnsColor',idx)
  reg(3,0);reg(4,c0);reg(5,c1);run('menuColor')
  assert rgb(c0)==expected+(253,)
  assert rgb(c1)==tuple(max(0,x-50) for x in expected)+(253,)
 word(meter+0x78,1);reg(3,meter);reg(4,c0);reg(5,c1);run('menuColor')
 assert rgb(c0)==(255,255,0,255)
 # All three VR actions follow the selected color even with a slot override.
 room,vr,pair=0x81600000,0x81610000,0x81620000
 word(sym['room'],room);word(sym['buttons'],pair)
 word(0x809c1e38,room+0x800);word(room+0x800,room)
 word(room,0x60);word(room+8+4*0x91,vr)
 for addr in [pair,pair+0x254,vr+0x564]:
  word(addr+0x174+0x78,1)
  for idx in range(12):
   key('HnsColor',idx)
   reg(3,addr+0x174);reg(4,c0);reg(5,c1);run('menuColor')
   assert rgb(c0)==tuple(u.mem_read(sym['colors']+3*idx,3))+(253,)
 # The startup shortcut must leave the page alone on return or missing data.
 save,licensePage=0x81520000,0x81560000
 word(0x809bd748,save);word(save+0x14,0x81570000)
 word(licensePage+8,4)
 picks=[]
 def selected(u,a,n,d):picks.append(get(4))
 word(0x805eb7a0,0x4e800020)
 u.hook_add(UC_HOOK_CODE,selected,begin=0x805eb7a0,end=0x805eb7a0)
 for slot in range(5):
  key('startupLicense',slot)
  btn=licensePage+0x468+max(slot-1,0)*0x254
  word(btn+0x240,slot)
  for valid,mii in [(0,1),(1,0),(1,1)]:
   picks.clear();key('startupChecked',0)
   word(0x80544d10,0x38600000+valid);word(0x80544d14,0x4e800020)
   u.ctl_remove_cache(0x80544d10,0x80544d18)
   word(save+0x4e+max(slot-1,0)*0x93f0,mii)
   for visit in range(2):
    reg(3,licensePage);run('startupUpdate')
   assert picks==([btn] if slot and valid and mii else []),(slot,valid,mii,picks)
 print(folder,'all combo colors, one-shot startup, missing licenses and missing Miis passed')
 word(0x8085110c,0x4e800020)
 u.hook_add(UC_HOOK_CODE,selected,begin=0x8085110c,end=0x8085110c)
 word(licensePage+0xca4,btn)
 for enabled,hidden,locked,choice in [(0,0,0,4),(1,1,0,4),(1,0,1,4),(1,0,0,5),(1,0,0,4)]:
  picks.clear();key('bootOnline',enabled);key('bootHandled',0)
  word(btn+0x240,choice)
  u.mem_write(btn+0x80,bytes([hidden]));u.mem_write(btn+0x1e9,bytes([locked]))
  for visit in range(2):
   reg(3,licensePage);run('bootMenuUpdate')
  assert picks==([btn] if enabled and not hidden and not locked and choice==4 else [])
 print(folder,'1P WFC startup and return guards passed')
 def readstr(a):return bytes(u.mem_read(a,32)).split(bytes(1))[0]
 def path(name,ending,setting,expected):
  key('HnsLanguage',setting)
  u.mem_write(c0,name+bytes(1));u.mem_write(c0+64,ending+bytes(1))
  reg(3,c0+128);reg(4,256);reg(5,c0+96);reg(6,c0);reg(7,c0+64)
  run('uiPath',0x80011938)
  assert readstr(get(7))==expected
 for k,letter in enumerate(b'EEFGIS'):
  path(b'/Scene/UI/Race',b'_E.szs',k,b'_'+bytes([letter])+b'.szs')
  path(b'/Race/Course',b'_E.szs',k,b'_E.szs')
  path(b'/Scene/UI/MenuSingle',b'.szs',k,b'.szs')
 mgr,section,friends=0x81520000,0x81521000,0x81522000
 word(0x809c1e38,mgr);word(mgr,section);word(section+8+4*0x8d,friends)
 word(meter,c0);word(c0+60,0x80001400)
 for state in range(7):
  word(friends+8,state)
  for enabled in (0,1):
   key('HnsPrivacy',enabled);reg(3,meter);reg(4,0)
   run('drawCaption',0x80001000 if enabled and 2<=state<=5 else 0x80001400)
 print(folder,'palette, UI language filtering, and Friends caption privacy passed')
