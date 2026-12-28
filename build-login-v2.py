import pathlib,shutil,subprocess,sys,os
p=pathlib.Path('wfc-patcher-wii')
t=pathlib.Path('chat/login-v2')
for name in ['stage1','include']:
 shutil.copytree(p/name,t/name,ignore=shutil.ignore_patterns('build'),dirs_exist_ok=True)
os.environ['DEVKITPPC']='C:/devkitPro/devkitPPC'
def build():
 subprocess.run([sys.executable,'make-stage1.py','-DWWFC_DOMAIN="5c04a5cb.nip.io"'],cwd=t/'stage1',check=True)
 return (t/'stage1/build/stage1.bin').read_bytes()
old=(p/'stage1/build/stage1.bin').read_bytes()
test=build()
print(len(test),test==old)
assert test==old
f=t/'stage1/wwfcStage1.cpp'
s=f.read_text().replace('"http://nas." WWFC_DOMAIN','"http://92.4.165.203"')
s=s.replace('result = WL_ERROR_PAYLOAD_STAGE1_RESPONSE;', '''// Preserve the HTTP result for this private diagnostic build.
        result = (result > 0 && result < 50) ? -20950 - result :
                 (result < 0 && result > -50) ? -20950 + result :
                 WL_ERROR_PAYLOAD_STAGE1_RESPONSE;''')
s=s.replace('*reinterpret_cast<u16*>(dest) = key;', 'dest[0] = key >> 8; dest[1] = key & 0xff;')
f.write_text(s)
new=build()
assert b'http://92.4.165.203/payload' in new and len(new)<4096
import hashlib
def pin(b):return hashlib.md5(bytes([1,44])+b).hexdigest().encode()
base=pathlib.Path('chat/HideNSeek/wii/out/HideNSeekP.bin').read_bytes()
path=b'://nas.5c04a5cb.nip.io/w1'
assert base.count(pin(old))==base.count(path)==1
patched=base.replace(pin(old),pin(new)).replace(path,path[:-1]+b'2')
# wwfcPatch.s L_AllocDone embeds the response length, including the two-byte prefix.
def check_code(payload):
 return bytes.fromhex("8061000c3880")+(len(payload)+2).to_bytes(2,"big")+bytes.fromhex("38a1001c")
assert patched.count(check_code(old))==1
patched=patched.replace(check_code(old),check_code(new))
assert patched.count(check_code(new))==1
assert len(patched)==len(base)
(t/'HideNSeekP.bin').write_bytes(patched)
print(len(new),hashlib.sha256(new).hexdigest())
