from cupbuild import *
from zipfile import ZipFile
from xml.etree import ElementTree as ET

def text_at(dat, offset):
    out=bytearray()
    while offset<len(dat)-1:
        ch=dat[offset:offset+2]
        if ch==b'\0\0':break
        if ch==b'\0\x1a':
            size=dat[offset+2]
            if size<4: raise ValueError('bad control code')
            offset+=size
        else:
            out+=ch
            offset+=2
    return ' '.join(out.decode('utf-16-be').split())

def read_pack(z,label):
    members=z.namelist()
    xml=ET.fromstring(z.read(next(f for f in members if f.endswith('.xml'))))
    mapping={}
    for el in xml.iter('file'):
        if '/Race/Course/' in el.get('disc',''):
            slot=Path(el.get('disc')).stem
            src=el.get('external').lstrip('/')
            assert slot in names and src in members and slot not in mapping
            mapping[slot]=src
    if not mapping:
        canonical={s.lower():s for s in names}
        mapping={canonical[Path(f).stem.lower()]:f for f in members if f.endswith('.szs') and Path(f).stem.lower() in canonical}
    b=dict(files(z.read(next(f for f in members if f.endswith('MenuSingle_E.szs')))))['Common.bmg']
    inf,dat,mid=parts(b)
    labels={k:text_at(dat,8+unpack_from('>I',rec)[0]) for k,rec,_ in entries(b) if 9300<=k<9332 or 9400<=k<9410}
    result={}
    for stem,src in mapping.items():
        slot=names.index(stem)
        title=labels[slot+(9300 if slot<32 else 9368)]
        if title in ('','-'):continue
        if not title.isprintable():raise ValueError(title)
        result[stem]=(src,title)
    print(label,len(result),[title for _,title in result.values()] if label in ('DS','3DS') else '',flush=True)
    return result

if __name__=='__main__':
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'Downloads'
    for label,key,n in zip(packs,['N64 Pack','Arcade GP','DS Pack v3','GCN Pack','3DS Pack','Extreme Pack','Krash_Hide'],[32,12,36,22,24,32,42]):
        archive,=[p for p in folder.glob('*.zip') if key in p.name]
        with ZipFile(archive) as z:
            rows=read_pack(z,label)
            assert len(rows)==n
            dest=dolphin/'Packs'/label
            dest.mkdir(exist_ok=True)
            for stem,(src,title) in rows.items():
                data=z.read(src)
                assert data[:4] in (b'Yaz0',b'U\xaa8-'),src
                file=dest/(stem+'.szs')
                if file.exists() and file.read_bytes()!=data:raise ValueError(file)
                file.write_bytes(data)
            (dest/'tracks.json').write_text(json.dumps({stem:title for stem,(_,title) in rows.items()},indent=2),encoding='utf-8')

