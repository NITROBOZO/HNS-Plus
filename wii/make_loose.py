from pathlib import Path
import subprocess as sp,sys,hashlib
gcc,root=sys.argv[1:]
base=gcc[:-3]
p=Path(root)
sp.check_call([gcc,'-Os','-fPIC','-ffreestanding','-nostdlib','-Wall','-Wl,-T,'+str(p/'loose.ld')+',--emit-relocs',str(p/'loose.c'),'-lgcc','-o','loose.elf'])
sp.check_call([base+'objcopy','-O','binary','loose.elf','loose.bin'])
rows=sp.check_output([base+'objdump','-h','loose.elf']).decode().splitlines()
got=next(x.split() for x in rows if ' .got2 ' in x)
start=int(got[3],16)
raw=Path('loose.bin').read_bytes()
assert start+int(got[2],16)==len(raw)
entry=int(next(x.split()[0] for x in sp.check_output([base+'nm','loose.elf']).decode().splitlines() if x.endswith(' T run')),16)
assert b'R_PPC_ADDR' not in sp.check_output([base+'objdump','-r','-j','.text','loose.elf'])
data=raw+bytes(-len(raw)%32)
Path('loose.bin').write_bytes(data)
Path('include/loose_meta.h').write_text('enum {LOOSE_SIZE=%d,LOOSE_GOT=%d,LOOSE_END=%d,LOOSE_ENTRY=%d};\nstatic const u8 looseHash[]={%s};\n'%(len(data),start,len(raw),entry,','.join(map(str,hashlib.sha256(data).digest()))))
