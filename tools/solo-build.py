"""Compile only the PAL cup browser and UI hooks. Leave src/bin untouched."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
src=root/'src'
out=root/'solo-bin'
out.mkdir(exist_ok=True)
prefix=str(root/'devkitPPC/bin/powerpc-eabi-')
obj=out/'HideNSeekP.o'
subprocess.run([prefix+'gcc','-Iinclude','-pipe','-nostartfiles','-nostdinc','-Os','-DREGION_P','-DHNS_CUPS','-DHNS_SOLO',
    '-Wl,-T,payload/mem.ld,-T,rmc.ld,-T,rmcp.ld','payload/addrinit.S','payload/common.S',
    'payload/main/patchfile.S','payload/main/msgeditor.S','payload/main/cups.c',
    'payload/main/battlefixes.S','payload/main/battlefixes.c',
    'payload/main/hybrid.S','payload/main/hybrid_hooks.c','-o',str(obj)],cwd=src,check=True)
subprocess.run([prefix+'objcopy','-O','binary','-R','.eh_frame','-R','.eh_frame_hdr',str(obj),str(obj.with_suffix('.bin'))],check=True)
print('Offline payload bytes',obj.with_suffix('.bin').stat().st_size)

