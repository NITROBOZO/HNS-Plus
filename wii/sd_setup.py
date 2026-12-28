"""Prepare an existing HNS Plus PAL Riivolution SD card or USB drive. No disc data is sent."""
from pathlib import Path
from struct import unpack_from,pack
import argparse,hashlib,urllib.request,re,xml.etree.ElementTree as ET,shutil,os
# Standalone equivalents from the project's cupfiles, rr_ui and arrows helpers.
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

def tree(data):
    raw=unpack(data)
    base=unpack_from('>I',raw,4)[0]
    count=unpack_from('>I',raw,base+8)[0]
    root={}
    stack=[(count,root)]
    for i in range(1,count):
        while i>=stack[-1][0]:stack.pop()
        k,p,n=unpack_from('>III',raw,base+i*12)
        pos=base+count*12+(k&0xffffff)
        name=raw[pos:raw.index(b'\0',pos)].decode()
        parent=stack[-1][1]
        if k>>24:
            parent[name]={}
            stack.append((n,parent[name]))
        else:parent[name]=raw[p:p+n]
    return root

def pack_tree(tree):
    strings=bytearray()
    nodes=[]
    content=bytearray()
    def visit(name,item,parent):
        idx=len(nodes)
        key=len(strings)
        strings.extend(name.encode()+b'\0')
        if isinstance(item,dict):
            nodes.append(None)
            for child,value in item.items():visit(child,value,idx)
            nodes[idx]=(0x1000000+key,parent,len(nodes))
        else:
            nodes.append((key,len(content),len(item)))
            content.extend(item)
            content.extend(bytes(-len(content)%32))
    visit('',tree,0)
    size=12*len(nodes)+len(strings)
    base=(32+size+31)&~31
    header=pack('>IIII16x',0x55aa382d,32,size,base)
    toc=b''.join(pack('>III',k,p if k>>24 else p+base,n) for k,p,n in nodes)
    return (header+toc+strings).ljust(base,b'\0')+content
MEMBERS=('driver_model.brres','kart_model.brres')
def prepare(clean,mod=None):
    dirs=tree(clean)
    root=dirs.get('.',dirs)
    for k in MEMBERS:root[k]=root.pop(k)
    base=bytes(pack_tree(dirs))
    if len(base)>524288:raise ValueError("stock model too large")
    if mod is None:return base,b''
    src=tree(mod.read_bytes())
    original=src.get('.',src)
    packdata=bytearray()
    for i,k in enumerate(MEMBERS):
        item=original.get(k)
        if item is None or item==root[k]:continue
        if not (32<=len(item)<=458752 and item[:6]==b'bres\xfe\xff' and item[16:20]==b'root' and unpack_from('>I',item,8)[0]==len(item)):
            raise ValueError(f'Unsupported model in {mod.name}')
        name=mod.name.lower().encode()
        packdata+=bytes([len(name)])+name+pack('>BI',i,len(item))+item
        root[k]=item
    if len(packdata)>458752 or len(pack_tree(dirs))>524288:raise ValueError(f'{mod.name} exceeds Wii limit')
    return base,packdata

def identity(save,slot):
    with save.open('rb') as f:
        f.seek(8+(slot-1)*0x8cc0+0x50)
        rec=f.read(16)
    uid=int.from_bytes(rec[:8],'big')&((1<<43)-1)
    pid=int.from_bytes(rec[12:],'big')
    if not uid or not pid:raise ValueError('This license must connect to BOZO WFC first.')
    fc=((hashlib.md5(pid.to_bytes(4,'little')+b'JCMR').digest()[0]>>1)<<32)|pid
    return fc,pid,uid

def registrations(save,existing,slot=None):
    import urllib.error
    result={}
    for i in ([slot] if slot else range(1,5)):
        try:
            fc,_,_=identity(save,i)
            name=f'{fc:016x}.key'
            if name in result:continue
            if name in existing and len(existing[name])==96:
                result[name]=existing[name]
            else:
                name,result_key=pair(save,i)
                result[name]=result_key
            print('License',i,'ready')
        except (ValueError,urllib.error.URLError) as exc:
            print('License',i,'skipped:',exc)
    if not result:raise ValueError('No paired profiles. Connect a license to BOZO WFC first.')
    return result

def pair(save,slot):
    fc,pid,uid=identity(save,slot)
    def post(path,data):
        url='https://5c04a5cb.nip.io/bozo-skins/v1/'+path
        with urllib.request.urlopen(url,data,timeout=10) as r:
            if r.geturl()!=url:raise ValueError('Unexpected redirect')
            return r.read(65)
    nonce=post('challenge',b'').decode()
    if not re.fullmatch('[0-9a-f]{64}',nonce):raise ValueError('Bad challenge')
    proof=hashlib.sha256(f'bozo-skins-v1/{nonce}/{pid}/{uid}'.encode()).hexdigest()
    keys=post('wii-pair',f'{fc:012d}/{nonce}/{proof}'.encode())
    if len(keys)!=64:raise ValueError('Pairing failed')
    return f'{fc:016x}.key',keys+bytes(32)

def provision(dest):
    key=dest/'install.key'
    if key.exists():
        if key.stat().st_size!=96:raise ValueError('Invalid drive key. Back it up and remove it before setup.')
        return
    url='https://5c04a5cb.nip.io/bozo-skins/v1/wii-install'
    with urllib.request.urlopen(url,b'',timeout=12) as r:
        if r.geturl()!=url:raise ValueError('Unexpected redirect')
        data=r.read(97)
    if len(data)!=96 or data[64:72]!=bytes(8) or data[80:]!=bytes(16):
        raise ValueError('Invalid installation response')
    with key.open('xb') as f:f.write(data)
    if key.read_bytes()!=data:raise IOError('Drive key verification failed')

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('sd',type=Path,metavar='DRIVE',help='SD or USB root containing riivolution and hns')
    parser.add_argument('--kart',type=Path,help='Your own extracted DATA/files/Race/Kart directory')
    parser.add_argument('--share',type=Path,help='Optional dedicated folder of custom SZS files to share')
    parser.add_argument('--save',type=Path,help='Local rksys.dat to pair a license')
    parser.add_argument('--slot',type=int,choices=[1,2,3,4])
    parser.add_argument('--auto',action='store_true',help='Use the active WFC license automatically')
    args=parser.parse_args()
    sd=args.sd.resolve()
    xml=sd/'riivolution/HNS-Plus.xml'
    if not xml.is_file():parser.error('HNS-Plus.xml missing')
    doc=ET.parse(xml)
    patch=next((x for x in doc.findall('./patch') if x.get('id') in ('hns','usbplusTesthns','plusTesthns')),None)
    if patch is None or doc.find("./id[@game='RMCP']") is None:parser.error('Expected a PAL HNS Plus installation')
    usb=patch.get('id')!='hns'
    folder='hnsPlusTest' if usb else 'hns'
    pal=sd/folder/'hns/HideNSeekP.bin'
    if not pal.is_file():parser.error('Missing PAL payload')
    dest=sd/'hnsWii'
    option=doc.find("./options/section/option[@name='My Stuff']")
    if option is None:parser.error('My Stuff option missing')
    local=option.find("./choice[@name='Enabled']/patch")
    if local is None:parser.error('My Stuff patch missing')
    marker='hnsPlusShareSelected'
    title='Enabled + Share Skins'
    for old in list(option):
        if old.get('name')==title:option.remove(old)
    for old in doc.findall("./patch[@id='"+marker+"']"):doc.getroot().remove(old)
    choice=ET.SubElement(option,'choice',name=title)
    ET.SubElement(choice,'patch',id=local.get('id'))
    ET.SubElement(choice,'patch',id=marker)
    toggle=ET.SubElement(doc.getroot(),'patch',id=marker)
    ET.SubElement(toggle,'file',disc='/hns/share-'+('usb' if usb else 'local')+'.bin',external='/hnsWii/share.bin',create='true')
    if usb and (dest/'install.key').is_file() and (dest/'base').is_dir() and not (dest/'original.xml').exists():
        shutil.copyfile(pal,dest/'original.bin')
        shutil.copyfile(xml,dest/'original.xml')
    if args.kart:
        if not (args.kart/'ma_kart-mr.szs').is_file():parser.error('Clean Race/Kart directory missing')
        if args.share and not args.share.is_dir():parser.error('Missing share folder')
        if dest.exists() and not (dest/'original.xml').is_file():
            parser.error('hnsWii already exists without an installer backup. Choose a clean SD or USB layout.')
        if args.share and dest in args.share.resolve().parents:
            parser.error('Choose your original skins folder outside the generated hnsWii directory.')
        if not (dest/'original.xml').exists():
            dest.mkdir(exist_ok=True)
            shutil.copyfile(xml,dest/'original.xml')
            shutil.copyfile(pal,dest/'original.bin')
        for subdir in ['base','send']:(dest/subdir).mkdir(exist_ok=True)

        count=0
        models={}
        for path in sorted(args.kart.glob('*.szs')):
            if not re.fullmatch(r'[sml](?:df|[a-e])_(?:bike|kart)-[a-z0-9_]{2,12}\.szs',path.name) or path.stem.endswith(('_2','_4')):continue
            local=args.share/path.name if args.share else None
            try:base,model=prepare(path.read_bytes(),local if local and local.is_file() else None)
            except (KeyError,ValueError,IndexError) as err:
                print('Skipped',path.name,err);continue
            (dest/'base'/path.name).write_bytes(base)
            if model:models[path.name]=model
            count+=1
        if not count:raise ValueError('No valid templates')
        for node in list(patch):
            if node.get('disc','').startswith(('/hns/wii/','/hns/live/')):patch.remove(node)
        for i in range(12):
            with (dest/f'{i}.szs').open('wb') as f:f.truncate(608*1024)
            ET.SubElement(patch,'file',disc=f'/hns/wii/{i}.szs',external=f'/hnsWii/{i}.szs',create='true')

        print(count,'local templates prepared')
    if args.auto:
        if not (dest/'original.bin').is_file():parser.error('Prepare templates first')
        provision(dest)
    if (args.kart or args.save or args.auto) and (dest/'original.bin').is_file():
        send=dest/'send'
        if (args.kart or args.auto) and send.is_dir() and any(send.glob('*.szs')):
            backup=dest/'send-before-mystuff'
            i=1
            while backup.exists():
                backup=dest/f'send-before-mystuff-{i}'
                i+=1
            send.rename(backup)
            print('Previous prepared models backed up in',backup)
        send.mkdir(exist_ok=True)
        if args.kart:
            for name,data in models.items():(send/name).write_bytes(data)
        (sd/folder/'My Stuff').mkdir(exist_ok=True)
        (dest/'share.bin').write_bytes(b'HNS-PLUS-SHARE'.ljust(32,bytes(1)))
        stage=pal.with_suffix('.hns-new')
        data=(Path(__file__).parent/'out/HideNSeekP.bin').read_bytes()
        stage.write_bytes(data)
        if stage.read_bytes()!=data:raise IOError('Payload verification failed')
        config=xml.with_suffix('.hns-new')
        ET.indent(doc)
        doc.write(config,encoding='utf-8',xml_declaration=True)
        ET.parse(config)
        stage.replace(pal)
        config.replace(xml)
    if args.save:
        if not dest.is_dir():parser.error('Prepare templates first')
        existing={f.name:f.read_bytes() for f in dest.glob('*.key') if f.stat().st_size==96}
        for name,keys in registrations(args.save,existing,args.slot).items():
            if existing.get(name)!=keys:(dest/name).write_bytes(keys)
    if not (args.kart or args.save or args.auto):parser.error('Provide --kart or --auto')
if __name__=='__main__':main()
