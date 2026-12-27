"""Build the settings overlay locally from a supplied Retro Rewind UI archive."""
import os,re
from cupfiles import files,unpack,unpack_from,pack_into,Path
from arrows import pack_tree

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

def panes(layout,kind):
    pos=unpack_from('>H',layout,12)[0]
    while pos<len(layout):
        size=unpack_from('>I',layout,pos+4)[0]
        if size<8 or pos+size>len(layout):raise ValueError('bad layout block')
        if layout[pos:pos+4]==kind:
            yield pos,layout[pos+12:pos+28].split(bytes(1))[0].decode()
        pos+=size

def vote_icon(ctrl):
    # The voting page loads the Settings1P variant, but uses RR's icon-only VR layout.
    v=bytearray(ctrl)
    a,b=unpack_from('>2H',v,14)
    row=a+12
    variant=b+unpack_from('>H',v,row)[0]
    assert v[variant:]==b'Settings\0'
    v[variant:]=b'Settings1P\0'
    for offset in (12,32): # 4:3 and widescreen
        pack_into('>2f',v,row+offset,278,-115)
    return bytes(v)

def voting_layout(dest,ctrl,name,old,new):
    # Keep OK at its original font size.
    assert len(old)==len(new) and ctrl.count(old.encode()+bytes(1))==1
    layout=bytearray(dest['blyt'][old+'.brlyt'])
    for pos,pane in panes(layout,b'txt1'):
        layout[pos+84]=4
        pack_into('>2f',layout,pos+68,159,54)
        pack_into('>4f',layout,pos+100,19,23,-0.5,0)
    dest['ctrl'][name+'.brctr']=bytes(ctrl.replace(old.encode(),new.encode()))
    dest['blyt'][new+'.brlyt']=bytes(layout)

def merge(data):
    root=tree(data)
    assets=Path(os.environ.get('HNS_RR_UI',Path.home()/'Documents/bc/RetroRewind6/Assets/UIAssets.szs'))
    rr=tree(assets.read_bytes())
    for folder,names in [('button','Settings SettingsButton Settings1P SettingsVR PULiMemberConfirmButton SettingsPageSelect'),
                         ('control','RadioBase RadioOption UpDownBase UpDownL UpDownR UpDownText UpDownValue')]:
        src=rr[folder]
        dest=root.setdefault(folder,{})
        for name in names.split():
            key=name+'.brctr'
            v=bytearray(src['ctrl'][key])
            a,b=unpack_from('>2H',v,14)
            layout=b+unpack_from('>H',v,6)[0]
            key2=v[layout:v.index(0,layout)].decode()+'.brlyt'
            _,_,off,count=unpack_from('>4H',v,a)
            for i in range(count):
                if name=='PULiMemberConfirmButton':
                    assert count==3 and key2=='WifiMember.brlyt'
                    pack_into('>I',v,a+off+8*i+4,(22201,2000,22202)[i])
                elif name!='SettingsButton' or i>=3:pack_into('>I',v,a+off+8*i+4,22400)
            # HNS supplies its labels via Manu.bmg, including the initial load.
            v=v.replace(b'\0Common\0',b'\0Menu\0\0\0')
            dest.setdefault('ctrl',{})[key]=bytes(v)
            lyt=src['blyt'].get(key2,b'')
            if lyt:dest.setdefault('blyt',{})[key2]=lyt
            if name=='SettingsVR':
                dest['ctrl']['HnsVoteSettings.brctr']=vote_icon(v)
            if name=='PULiMemberConfirmButton':
                voting_layout(dest,v,'HnsSideCombo','WifiMember','HnsTwoLine')
            for raw in re.findall(rb'[a-zA-Z0-9._-]+\.(?:tpl|brlan)',v+lyt):
                file=raw.decode()
                sub='anim' if file.endswith('.brlan') else 'timg'
                if file in src.get(sub,{}):
                    dest.setdefault(sub,{})[file]=src[sub][file]
                elif not file.startswith(('common_w004','common_w102','tt_glass_sphere_', 'tt_gr_maru_normal_', 'tt_open_icon_rule_')):
                    raise ValueError(f'Missing settings resource {folder}/{sub}/{file}')
    race=tree(assets.with_name('RaceAssets.szs').read_bytes())['game_image']
    hud=root.setdefault('game_image',{})
    for name in ('PULSpeedo','PULInputViewer','PULInputViewerChuk'):
        ctrl=race['ctrl'][name+'.brctr']
        layout=race['blyt'][name+'.brlyt'].replace(b'ht_SquareWhite_00.tpl',b'ht_squareWhite_00.tpl')
        if name=='PULInputViewer':
            # Leave clearance between both 38.5-unit circles and the analog stick.
            layout=bytearray(layout)
            for pos,pane in panes(layout,b'pic1'):
                if pane.startswith('Accel'):pack_into('>2f',layout,pos+36,90,7)
                if pane.startswith('TriggerBD'):pack_into('>2f',layout,pos+36,60,-31)
            layout=bytes(layout)
        hud.setdefault('ctrl',{})[name+'.brctr']=ctrl
        hud.setdefault('blyt',{})[name+'.brlyt']=layout
        for raw in re.findall(rb'[a-zA-Z0-9._-]+\.(?:tpl|brlan)',ctrl+layout):
            file=raw.decode()
            if file=='ht_squareWhite_00.tpl':continue # supplied by Race.szs on disc
            folder='anim' if file.endswith('.brlan') else 'timg'
            hud.setdefault(folder,{})[file]=race[folder][file]
    # RLTP frames refer to textures that do not appear in the base layout.
    add_animation_textures(hud,race)
    built=pack_tree(root)
    assert tree(built)==root
    return built

def add_animation_textures(hud,race):
    for anim in hud['anim'].values():
        for raw in re.findall(rb'[a-zA-Z0-9._-]+\.tpl',anim):
            name=raw.decode()
            if name not in hud['timg']:
                hud['timg'][name]=race['timg'][name]
