"""Build a PAL HNS voting catalog from local, extracted Riivolution packs."""
from cupfiles import *
import trophies,grid
from official import OFFICIAL
import json,hashlib,shutil,sys,re
root=Path(__file__).resolve().parents[1]
output=root.parents[1]/'outputs'
dolphin=output/'Dolphin-HNS-Test'
target=dolphin/'Mods/HNS-Nintendo'
ui=root/'files/UIPatches'
names="""castle_course farm_course kinoko_course volcano_course factory_course shopping_course boardcross_course truck_course beginner_course senior_course ridgehighway_course treehouse_course koopa_course rainbow_course desert_course water_course old_peach_gc old_mario_gc old_waluigi_gc old_donkey_gc old_falls_ds old_desert_ds old_garden_ds old_town_ds old_mario_sfc old_obake_sfc old_mario_64 old_sherbet_64 old_koopa_64 old_donkey_64 old_koopa_gba old_heyho_gba venice_battle block_battle casino_battle skate_battle sand_battle old_CookieLand_gc old_House_ds old_battle4_sfc old_battle3_gba old_matenro_64""".split()
standard=[8,1,2,4,0,5,6,7,9,15,11,3,14,10,12,13,16,20,25,26,27,31,23,18,21,30,29,17,24,22,19,28]
nitro=standard[:16]  # the four Wii-only native cups
n64=[8,1,15,21,10,6,19,26,18,27,0,28,29,20,25,13,23,9,12,3,11,24,17,5,7,30,14,22,38,39,40,41]
packs=['N64','Arcade GP','DS','GCN','3DS','Extreme','Krash']
def scan(folder,label):
    paths={}
    for f in folder.rglob('*.szs'):
        key=f.stem.lower()
        if key in [n.lower() for n in names]:
            if key in paths:raise ValueError(f'Duplicate {key} in {folder}')
            paths[key]=f
    labels={}
    for menu in folder.rglob('MenuSingle_E.szs'):
        for name,b in files(menu.read_bytes()):
            if name=='Common.bmg':
                labels.update({i:s for i,r,s in entries(b)})
    override=folder/'tracks.json'
    manual=json.loads(override.read_text(encoding='utf-8-sig')) if override.exists() else None
    order=n64 if label=='N64' else standard+list(range(32,42))
    if label in ('DS','3DS') and manual:
        order=[names.index(stem) for stem in manual]
    for slot in order:
        stem=names[slot]
        f=paths.get(stem.lower())
        if not f: continue
        title=manual.get(stem,'-') if manual is not None else labels.get((9300 if slot<32 else 9368)+slot)
        if title is None:raise ValueError(f'{label}: provide tracks.json for {stem}')
        if title.strip() in ('','-','---'):continue
        if not title.isprintable():raise ValueError(f'{label}: supply plain text for {stem} in tracks.json')
        if f.read_bytes()[:4] not in [b'Yaz0',b'U\xaa8-']:raise ValueError(f)
        yield dict(pack=label,slot=slot,title=title,sha256=hashlib.sha256(f.read_bytes()).hexdigest()),f

SETTINGS_TEXT = {
    22555:'Race Count',22556:'Allow Brake Drift',22557:'Allow Mii Heads',
    22558:'Auto',22559:'1',22560:'2',22561:'4',22562:'Skin sharing',22563:'Off',22564:'Share & receive',22565:'My Stuff',
    22201:'Randomize\nCombo',22202:'Change\nCombo',22554:'Boot to BOZO WFC',
    22400:'Settings', 22401:'Race', 22402:'Menu', 22403:'Sound',
    22440:'Disabled',22441:'Enabled',22442:'5 min',22443:'10 min',22444:'1 hour',
    22445:'Random',22446:'Seeker',22447:'Hider',22448:'Save',22449:'Next',
    22450:'Two seekers',22451:'Host wins vote',22452:'Timer',22453:'Host role',
    22454:'Allow Glitches',22455:'Long Distance Names',22456:'Star invincibility',22457:'Showdown',
    22458:'Previous',22459:'Froom (2/2)',22461:'Sun Filter',
    22462:'Fast Menu Navigation',22463:'Remember Cup',22464:'Music SpeedUp',
    22465:'Voice Volume',22466:'Engine Volume',22467:'Randomize Combo',
    22468:'Prediction Removal',22469:'Race Tags',22470:'100%',22471:'75%',22472:'50%',22473:'Mute',
    22474:'Auto Acceleration',22475:'Host rules (2/2)',22476:'Keep',22477:'Reset',
    22521:'Name Tag Range',22522:'Room',22523:'Close',22524:'Hide Friends ID',
    22525:'HUD Color',22526:'UI Language',22548:'Startup License',22549:'Ask',
    **{22550+i:f'License {i+1}' for i in range(4)},
    **{22530+i:v for i,v in enumerate(('White','Black','Red','Orange','Yellow','Green','Blue','Purple','Pink','Magenta','Cyan','Teal'))},
    **{22542+i:v for i,v in enumerate(('System','English','French','German','Italian','Spanish'))},
    22511:'Input Display',22512:'Disabled',22513:'Enabled',22514:'Nunchuk',
    22515:'Mii Heads on Minimap',22516:'Speedometer',22517:'Disabled',
    22518:'0 Decimals',22519:'1 Decimal',22520:'2 Decimals',
    22483:'Brake Drifting',22484:'Field of View',22485:'Default',22486:'16:9',22487:'4:3',
    22488:'Region Line Color',22489:'Default',22490:'Mii Color',22491:'Cup Layout',
    22492:'Original',22493:'A-Z',22494:'Race (2/2)',22495:'Save failed',
    22481:'Menu Music Volume',22482:'Race Music Volume',
    **{22500+i:f'{10*i}%' for i in range(11)},
    22478:'Framerate',22479:'60fps',22480:'30fps',
    22404:'Misc', 22405:'Online', 22406:'Froom', 22407:'Back',
    22410:'Fast menus: Off', 22411:'Fast menus: On',
    22414:'Cups: start at first', 22415:'Cups: remember position',
    22412:'Final minute music: On', 22413:'Final minute music: Off',
    22416:'Randomize Combo: Show', 22417:'Randomize Combo: Hide',
    22418:'Reset personal settings', 22419:'Personal settings reset',
    22420:'Room rules', 22421:'Host rules',
    22422:'Prediction removal: On', 22423:'Prediction removal: Off',
    **{22430+i:f'Voice volume: {100-i*25}%' for i in range(5)},
    **{22435+i:f'Engine volume: {100-i*25}%' for i in range(5)},
}

def append_bmg(b,extra):
    inf,dat,mid=parts(b)
    records={k:r for k,r,s in entries(b)}
    assert not (records.keys() & extra.keys()) - {3306,3309,3350,22201,22202}
    dat=bytearray(dat)
    for k,s in extra.items():
        records[k]=pack('>I',len(dat)-8)+records.get(k,records[2000])[4:]
        dat+=s.encode('utf-16-be')+b'\0\0'
    def section(x):
        x=bytearray(x);x.extend(bytes(-len(x)%32));pack_into('>I',x,4,len(x))
        return x
    def table(t,fmt):
        x=bytearray(t[:16]);pack_into('>H',x,8,len(records))
        return section(x+b''.join(fmt(i) for i in sorted(records)))
    raw=bytearray(b[:32])+table(inf,records.get)+section(dat)+table(mid,lambda i:pack('>I',i))
    pack_into('>I',raw,8,len(raw))
    return raw

def compress_ui(raw):
    import tempfile, subprocess
    with tempfile.TemporaryDirectory(dir=root.parent) as tmp:
        src=Path(tmp)/'menu.arc'
        src.write_bytes(raw)
        subprocess.run(['wszst','compress',src.name,'--yaz0','-d','menu.szs'],cwd=tmp,check=True)
        data=(src.parent/'menu.szs').read_bytes()
    assert data[:4]==b'Yaz0' and data[12:16]==bytes(4)
    data=data[:12]+b'HNSU'+data[16:]
    if len(data)>=len(raw) or unpack(data)!=raw:
        raise ValueError('Unsafe menu archive size or failed Yaz0 round trip')
    return data

def patch_ui(extra):
    from arrows import ui_archive
    resources=dict(files((ui/'Patch.szs').read_bytes()))
    resources['Manu.bmg']=append_bmg(resources['Manu.bmg'],extra)
    raw=ui_archive(resources,{c[0] for c in grid.cups[:16]})
    from rr_ui import merge
    data=compress_ui(merge(raw))
    test=dict(files(data))['Manu.bmg']
    actual={k:s for k,r,s in entries(test) if k in extra}
    assert extra==actual
    return data

def catalog():
    rows=[];paths=[]
    for label in packs:
        folder=dolphin/'Packs'/label
        if label=='N64' and not folder.exists():folder=Path.home()/'Desktop/EMU/Dolphin-x64/mods/HNS/hns/n64'
        if not folder.is_dir():continue
        start=len(rows)
        for row,path in scan(folder,label):
            rows.append(row);paths.append(path)
        if len(rows)==start:raise ValueError(f'No courses in {folder}')
        if label=='N64':assert len(rows)==32
    available={(r['pack'],r['title'],r['sha256']):(r,p) for r,p in zip(rows,paths)}
    selected=[available[k] for k in OFFICIAL]
    castle=next((r,p) for r,p in zip(rows,paths) if r['pack']=='N64' and r['title']=="N64 Bowser's Castle 2")
    alt=next(r for r in rows if r['pack']=='Extreme' and r['title']=="Alternative N64 Bowser's Castle")
    assert alt['sha256']==castle[0]['sha256']
    selected.append((dict(castle[0],alias=alt['title'],aliasPack=alt['pack']),castle[1]))
    selected.extend((r,p) for r,p in zip(rows,paths) if r['slot']>=32 and (r['pack'],r['title'],r['sha256']) not in OFFICIAL)
    return [r for r,p in selected],[p for r,p in selected]

# Two native five-button groups per screen. Short packs retain the disc
# arenas at the remaining positions. Keep IDs stable across page changes.
arena_slots=[33,32,35,34,36,39,40,41,37,38]
def arena_pages(rows):
    def ids(name):
        return [i for i,r in sorted(enumerate(rows,1),key=lambda p:p[1]['slot']) if r['pack']==name and r['slot']>=32]
    pages=[('Wii','Retro',[]),('N64 + GCN','GCN',ids('N64')+ids('GCN')),
           ('DS 1','DS 2',ids('DS')),('3DS + LM2','Retro',ids('3DS')),('Krash 1','Krash 2',ids('Krash'))]
    assert [len(p[2]) for p in pages]==[0,10,8,5,10]
    return [dict(groups=[a,b],ids=seq+[-x for x in arena_slots[len(seq):]]) for a,b,seq in pages]

def build(install):
    rows,paths=catalog()
    layout=grid.build_grid(rows)[:16]
    active_cups=grid.cups[:16]
    active_ids={x for _,_,_,ids in active_cups for x in ids if x and x>0}
    pages=arena_pages(rows)
    active_ids.update(i for p in pages for i in p['ids'] if i>0)
    native_base=len(rows)+1
    arena_list=[-slot for slot in arena_slots]+[i for p in pages for i in p['ids'] if i>0]
    assert len(set(arena_list))==len(arena_list)==43
    race_ids=list(dict.fromkeys(
        [native_base+slot for slot in nitro] +
        [x if x>0 else native_base-x for _,_,_,ids in active_cups for x in ids if x]))
    # Use the distinct arenas before the final display page wraps around.
    arena_ids=[i if i>0 else native_base-i for i in arena_list]
    random_ids=race_ids+arena_ids
    assert len(set(random_ids))==len(random_ids)==123
    stamp=hashlib.sha256(json.dumps([rows,layout,pages,random_ids,'half-timer-300-v1'],sort_keys=True).encode()).hexdigest()
    # This catalog is wire-compatible with the published Showdown build.
    # Preserve its room ID across the reverted half-timer experiment.
    version = 208 if stamp == '89e3a8be64fa7df40e217bf4107ea30b33ec8d3eaadfa6ab54d700d4851d6cbe' else 128+int(stamp[:2],16)%127
    assert len(rows)==101 and version not in (173,223)
    # Alphabetize inside each console without changing any network IDs.
    wii_names="Luigi Circuit|Moo Moo Meadows|Mushroom Gorge|Toad's Factory|Mario Circuit|Coconut Mall|DK Summit|Wario's Gold Mine|Daisy Circuit|Koopa Cape|Maple Treeway|Grumble Volcano|Dry Dry Ruins|Moonview Highway|Bowser's Castle|Rainbow Road".split('|')
    labels={**grid.native,**dict(zip(nitro,wii_names))}
    labels.update({i+64:r['title'] for i,r in enumerate(rows)})
    def key(i):
        return re.sub(r'^(N64|GCN|DS|3DS|Wii) +','',labels[i],flags=re.I).casefold()
    ids=nitro+[x+63 if x>0 else -x for c in active_cups for x in c[3]]
    alphabetical=[x for start in range(0,80,16) for x in sorted(ids[start:start+16],key=key)]
    assert len(set(alphabetical))==80 and sorted(alphabetical)==sorted(ids)
    header=f"""// Generated by tools/cupbuild.py, catalog {stamp}
#define HNS_COLUMNS {2+len(layout)//2}
#define HNS_VERSION {version}
#define HNS_NATIVE_BASE {native_base}
#define HNS_ARENA_PAGES {(len(arena_list)+4)//5}
static const unsigned char arenaIds[] = {{{','.join(map(str,arena_ids))}}};
static const unsigned char arenaOrder[] = {{{','.join(str(arena_slots.index(i)) for i in range(32,42))}}};
static const unsigned char trophyIds[] = {{{','.join(map(str,[list(trophies.styles).index(c[0]) for c in active_cups]))}}};
static const unsigned char themeIds[] = {{{','.join(str(c[2]) for c in active_cups)}}};
static const unsigned char gridIds[] = {{{','.join(str(255 if not x else -x if x<0 else x+63) for c in active_cups for x in c[3])}}};
static const unsigned char alphabeticalIds[] = {{{','.join(map(str,alphabetical))}}};
static const unsigned char courseIndex[] = {{{','.join(str(standard.index(i)) for i in range(32))}}};
static const unsigned char nativeOrder[] = {{{','.join(map(str,nitro))}}};
static const unsigned char courseSlots[] = {{255,{','.join(str(r['slot']) for r in rows)}}};
static const unsigned char randomIds[] = {{{','.join(map(str,random_ids))}}};
"""
    inc=root/'src/include/cupcatalog.h'
    if not install:
        inc.write_text(header)
        print(len(rows),'maps',stamp);return
    assert inc.read_text()==header
    from collections import Counter
    duplicates=Counter(r['title'] for r in rows)
    def display(r):
        return r['title']+(' ('+r['pack']+')' if duplicates[r['title']]>1 else '')
    bmg={20000+i:display(r) for i,r in enumerate(rows,1) if i in active_ids}
    for i,row in enumerate(rows):
        if i+1 in active_ids and row['slot']<32:bmg[21001+i]=display(row)
    for n,c in enumerate(layout,1):bmg[22000+n]=c['name']
    bmg[22100]='-'
    for j in range((len(arena_list)+4)//5):
        bmg[22300+j]=f'Arenas  {j+1} / {(len(arena_list)+4)//5}'

    bmg.update({22203:'Showdown: ON!',22204:'Showdown: OFF!'})
    bmg[3306]='Hybrid'
    bmg[3350]='Auto drift with hops and Mini-Turbos.'
    bmg[3309]='Hybrid Drift\nTurn to drift automatically.\nHold the drift button to hop and\ncharge a Mini-Turbo.\n\nManual Drift\nUse the drift button to start a drift.\nRelease it to use a charged Mini-Turbo.'
    for k,v in grid.native.items():
        if k>=32:bmg[22100+k]=v
    bmg.update(SETTINGS_TEXT)
    patch=patch_ui(bmg)
    src=dolphin/'Mods/HNS-private-vps'
    shutil.copytree(src,target,dirs_exist_ok=True)
    (target/'hns/UI/Patch.szs').write_bytes(patch)
    shutil.copyfile(root/'src/bin/HideNSeekP.bin',target/'hns/hns/HideNSeekP.bin')
    xml=target/'riivolution/hns.xml'
    import xml.etree.ElementTree as ET
    tree=ET.parse(xml);disc=tree.getroot()
    disc.find('id').set('game','RMCP')
    for el in list(disc.findall('patch')):
        if el.get('id')!='hns':disc.remove(el)
    section=disc.find('options/section')
    for el in list(section)[1:]:section.remove(el)
    folder=target/'hns/Courses';folder.mkdir(exist_ok=True)
    # Remove only generated course files no longer used by the active cups.
    for old in folder.glob('hc*.szs'):
        match=re.fullmatch(r'hc(\d+)\.szs',old.name)
        if match and int(match.group(1)) not in active_ids:old.unlink()
    for i,path in enumerate(paths,1):
        if i not in active_ids:continue
        fname=f'hc{i}.szs'
        shutil.copyfile(path,folder/fname)
        ET.SubElement(disc.find('patch'),'file',disc='/Race/Course/'+fname,external='/hns/Courses/'+fname,create='true')
    # Restore the original HNS My Stuff whole-file overlay.
    option=ET.SubElement(section,'option',name='My Stuff')
    ET.SubElement(option,'choice',name='Disabled')
    choice=ET.SubElement(option,'choice',name='Enabled')
    ET.SubElement(choice,'patch',id='mystuffhns')
    patch=ET.SubElement(disc,'patch',id='mystuffhns')
    (target/'hns/My Stuff').mkdir(parents=True,exist_ok=True)
    ET.SubElement(patch,'folder',external='/hns/My Stuff',recursive='false')
    ET.SubElement(patch,'folder',external='/hns/My Stuff',disc='/')
    ET.indent(tree);tree.write(xml,encoding='utf-8')
    desc=json.loads((dolphin/'Games/HNS-private-vps.json').read_text(encoding='utf-8-sig'))
    desc['display-name']='HNS Plus - Nintendo Console Cups (VPS) '+stamp[:8]
    desc['riivolution']['patches'][0].update(root=str(target),xml=str(xml))
    options=desc['riivolution']['patches'][0]['options']
    if not any(o.get('option-name')=='My Stuff' for o in options):
        options.append({'choice':1,'section-name':'HNS Plus','option-name':'My Stuff'})
    # Mount the user's own UI archive only in this machine's descriptor.
    rr=Path.home()/'Desktop/EMU/Dolphin-x64/mods/RetroRewind6'
    theme=rr/'Assets/UIAssets.szs'
    if theme.is_file() and theme.stat().st_size==549393:
        ref=dolphin/'Mods/HNS-RR-Reference.xml'
        ref.write_text('<wiidisc version="1"><id game="RMCP"/><options><section name="HNS"><option name="Theme"><choice name="Installed"><patch id="localrr"/></choice></option></section></options><patch id="localrr"><file disc="/hns/rr426.szs" external="/Assets/UIAssets.szs" create="true"/></patch></wiidisc>')
        desc['riivolution']['patches'].append({'root':str(rr),'xml':str(ref),'options':[{'choice':1,'section-name':'HNS','option-name':'Theme'}]})
    (dolphin/'Games/HNS-Cups.json').write_text(json.dumps(desc,indent=2))
    (output/'HNS-Cup-Catalog.json').write_text(json.dumps(dict(id=stamp,courses=[dict(id=i,**r) for i,r in enumerate(rows,1) if i in active_ids],cups=layout,battlePages=[[arena_list[(j+k)%len(arena_list)] for k in range(5)] for j in range(0,len(arena_list),5)]),indent=2))
    for ext in ['cmd','ps1']:
        (output/('Launch-HNS-Cups.'+ext)).write_text((output/('Launch-HNS-VPS.'+ext)).read_text().replace('HNS-private-vps.json','HNS-Cups.json'))
    print(desc['display-name'],len(active_ids))
if __name__=='__main__':build('--install' in sys.argv)

