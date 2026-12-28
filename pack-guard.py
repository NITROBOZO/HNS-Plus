from pathlib import Path
import hashlib,zipfile
out=Path('../../outputs')
def markers(root,i):
 data=bytes([1,44])+(Path(root)/'stage1/build/stage1.bin').read_bytes()
 return [b'://nas.5c04a5cb.nip.io/w'+str(i).encode(),hashlib.md5(data).hexdigest().encode(),bytes.fromhex('8061000c3880')+len(data).to_bytes(2,'big')+bytes.fromhex('38a1001c')]
wii=Path('HideNSeek/wii/out/HideNSeekP.bin').read_bytes()
for old,new in zip(markers('../wfc-patcher-wii',1),markers('login-v2',2)):
 assert wii.count(old)==1
 wii=wii.replace(old,new)
 assert wii.count(new)==1
for platform,name,b in [('USB','hnsPlusTest',wii),('Dolphin','hns',Path('HideNSeek/wii/dolphin/standalone/HideNSeekP.bin').read_bytes())]:
 dest=out/f'HNS-Plus-{platform}-Texture-Fix.zip'
 path=name+'/hns/HideNSeekP.bin'
 with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED) as z:z.writestr(path,b)
 with zipfile.ZipFile(dest) as z:assert z.read(path)==b
 print(dest,len(b))
