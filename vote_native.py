from pathlib import Path
import zipfile as Z,hashlib,copy,re
dest=Path("vote-pack");dest.mkdir(exist_ok=True)
def digest(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for chunk in iter(lambda:f.read(1048576),b''):h.update(chunk)
 return h.hexdigest().upper()
def repack(name,edits):
 src=Path('../deploy210')/name
 target=dest/name
 with Z.ZipFile(src) as z,Z.ZipFile(target,'w',Z.ZIP_DEFLATED,compresslevel=1) as w:
  for i in z.infolist():
   assert not re.search(r'(?i)\.(?:iso|rvz|wbfs|key)$|/(?:rksys.dat|nand.bin|HNS-Plus.exe)$|/UserData/',i.filename),i.filename
   w.writestr(copy.copy(i),edits.pop(i.filename) if i.filename in edits else z.read(i),compresslevel=1)
  for n,b in edits.items():w.writestr(n,b)
 with Z.ZipFile(target) as z:assert not z.testzip()
 print(name,digest(target),flush=True)
 return digest(target)
mod=repack('HNS-Plus-Riivolution.zip',{'hns/hns/HideNSeekP.bin':Path('HideNSeek/src/bin/HideNSeekP.bin').read_bytes(),'hns/UI/Patch.szs':Path('qol-native/Patch-label.szs').read_bytes(),'hns/live-skins-v1':b'vote-v3\n'})
with Z.ZipFile('../deploy210/HNS-Plus-Windows.zip') as z:
 inst=z.read('HNS-Plus/Install.ps1').decode('utf-8-sig')
 old='F00FDC8AF725B358EC4F07F699FA76B14D567F26864CCAED1E7AA6CDD80D4A97'
 assert old in inst
 inst=inst.replace(old,mod).replace(old[:8],mod[:8]).replace('hns-209.1/','hns-210.0/')
changes={'HNS-Plus/build/hns/'+x:Path('qol-native',x).read_bytes() for x in ('Code.pul','callbacks.txt')}
changes.update({'HNS-Plus/build/hns/hns/live-skins-v1':b'vote-v3\n','HNS-Plus/runtime/src/friend_code_keyboard.cpp':Path('friend_code_keyboard.cpp').read_bytes(),'HNS-Plus/Install.ps1':inst.encode('utf-8-sig')})
repack('HNS-Plus-Windows.zip',changes)

