from cupbuild import SETTINGS_TEXT, append_bmg, compress_ui
from cupfiles import *
import sys
def extend(data):
    raw=bytearray(unpack(data))
    original=dict(files(raw))
    old=original['Manu.bmg']
    new=append_bmg(old,SETTINGS_TEXT)
    start=raw.index(old)
    diff=len(new)-len(old)
    assert diff%32==0
    base=unpack_from('>I',raw,4)[0]
    for i in range(unpack_from('>I',raw,base+8)[0]):
        node=base+12*i
        k,p,n=unpack_from('>III',raw,node)
        if k>>24:continue
        if p==start:pack_into('>I',raw,node+8,len(new))
        if p>start:pack_into('>I',raw,node+4,p+diff)
    raw[start:start+len(old)]=new
    from rr_ui import merge
    result=compress_ui(merge(bytes(raw)))
    original['Manu.bmg']=new
    assert original.items() <= dict(files(result)).items()
    messages={i:s for i,r,s in entries(new)}
    assert all(messages[i]==s for i,s in SETTINGS_TEXT.items())
    return result
if __name__=='__main__':
    Path(sys.argv[2]).write_bytes(extend(Path(sys.argv[1]).read_bytes()))

