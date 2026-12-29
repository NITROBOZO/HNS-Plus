exec_src=open('test_vote_wait.py').read().split(" u.mem_write(sym['HnsSkinSharing']")[0]
exec(exec_src+"""
 reg(1,0x81500000)
 u.reg_write(UC_PPC_REG_MSR,0x2000)
 s,page,section,mgr=0x81000000,0x81100000,0x81200000,0x81300000
 word(sym['current'],s);word(s,page);word(s+8,section);word(section+8+4*0x90,mgr);word(mgr+0x6c,0x41f00000)
 word(s+156,0x91);word(s+160,7)
 radio=s+456+8*0x254;draft=radio+6*0x298
 word(0x80605f24,0x4e800020)
 for offset in (0,6):
  word(draft+12,offset)
  u.mem_write(page+0x78,b'0')
  for i in range(6):
   r=radio+i*0x298
   word(r+0x204,2);word(r+0x208,2);word(r+0x280,1)
  u.mem_write(draft,bytes([1]*12))
  run('update',page)
  assert u.mem_read(page+0x78,1)==bytes([1])
  for i in range(6):
   r=radio+i*0x298
   if offset+i>=11:break
   assert u.mem_read(r+0x204,8)==struct.pack('>II',1,1) and not any(u.mem_read(r+0x280,4)) and u.mem_read(r+0x285,1)==bytes([1]),i
  run('savePanel',s)
 word(s+160,6);run('savePanel',s)
 print(folder,'preview locked and save blocked')
""")

