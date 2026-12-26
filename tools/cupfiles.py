from pathlib import Path
from struct import pack,unpack_from,pack_into

def unpack(data):
    if data[:4]!=b'Yaz0':return data
    size=unpack_from('>I',data,4)[0]
    if size>0x4000000:raise ValueError("archive too large")
    out=bytearray()
    p=16
    while len(out)<size:
        mask=data[p];p+=1
        for bit in range(7,-1,-1):
            if len(out)==size:break
            if mask>>bit&1:
                out.append(data[p]);p+=1
            else:
                x,y=data[p:p+2];p+=2
                d=((x&15)<<8)+y+1
                n=(x>>4)+2
                if n==2:n=data[p]+18;p+=1
                if d>len(out) or len(out)+n>size:raise ValueError('bad Yaz0')
                for i in range(n):out.append(out[-d])
    return bytes(out)

def files(data):
    data=unpack(data)
    if data[:4]!=b'U\xaa8-':raise ValueError('not U8')
    base=unpack_from('>I',data,4)[0]
    count=unpack_from('>I',data,base+8)[0]
    for i in range(1,count):
        k,p,n=unpack_from('>III',data,base+i*12)
        if k>>24:continue
        pos=base+count*12+k
        name=data[pos:data.index(b'\0',pos)].decode()
        yield name,data[p:p+n]

def parts(b):
    pos=32
    assert b[:8]==b'MESGbmg1'
    for _ in range(unpack_from('>I',b,12)[0]):
        size=unpack_from('>I',b,pos+4)[0]
        yield b[pos:pos+size]
        pos+=size

def entries(b):
    inf,dat,mid=parts(b)
    count,width=unpack_from('>HH',inf,8)
    for i in range(count):
        key=unpack_from('>I',mid,16+i*4)[0]
        record=inf[16+i*width:16+(i+1)*width]
        off=8+unpack_from('>I',record)[0]
        yield key,record,dat[off:].decode('utf-16-be',errors='replace').split('\0')[0]

