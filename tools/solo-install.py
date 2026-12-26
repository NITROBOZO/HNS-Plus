from cupbuild import *
from xml.etree import ElementTree as ET
solo=dolphin/'Mods/HNS-Cup-Test'
solo.mkdir(exist_ok=True)
(solo/'hns/hns').mkdir(parents=True,exist_ok=True)
(solo/'riivolution').mkdir(exist_ok=True)
(solo/'hns/My Stuff').mkdir(parents=True,exist_ok=True)
shutil.copytree(target/'hns/UI',solo/'hns/UI',dirs_exist_ok=True)
shutil.copyfile(root/'solo-bin/Loader.bin' if (root/'solo-bin/Loader.bin').exists() else target/'hns/Loader.bin',solo/'hns/Loader.bin')
shutil.copyfile(root/'solo-bin/HideNSeekP.bin',solo/'hns/hns/HideNSeekP.bin')
shutil.copyfile(target/'LICENSE',solo/'LICENSE')
# Give the ordinary single-player Time Trials route its own label in this profile.
archive=solo/'hns/UI/Patch.szs'
raw=bytearray(unpack(archive.read_bytes()))
bmg=dict(files(raw))['Manu.bmg']
base=raw.index(bmg)
inf,dat,mid=parts(bmg)
for key,rec,title in entries(bmg):
    if key not in (3001,3100): continue
    assert title=='Time Trials'
    where=base+32+len(inf)+8+unpack_from('>I',rec)[0]
    value='Cup Test'.encode('utf-16-be')+bytes(2)
    raw[where:where+len(value)]=value
data=compress_ui(raw)
assert {k:s for k,r,s in entries(dict(files(data))['Manu.bmg']) if k in (3001,3100)}=={3001:'Cup Test',3100:'Cup Test'}
archive.write_bytes(data)
xml=solo/'riivolution/hns.xml'
tree=ET.parse(target/'riivolution/hns.xml')
patch=tree.find('patch')
for item in patch.findall('file'):
    relative=item.attrib['external'].lstrip('/')
    assert re.fullmatch(r'hns/Courses/hc[0-9]+\.szs',relative)
    dest=solo/relative
    dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(target/relative,dest)
tree.write(xml,encoding='utf-8')
desc=json.loads((dolphin/'Games/HNS-Cups.json').read_text())
desc['display-name']='HNS - Single Player Cup Test'
desc['riivolution']['patches'][0].update(root=str(solo),xml=str(xml))
(dolphin/'Games/HNS-Solo.json').write_text(json.dumps(desc,indent=2))
profile=dolphin/'SoloUser'
(profile/'Config').mkdir(exist_ok=True,parents=True)
for name in ['GCPadNew.ini','WiimoteNew.ini','GFX.ini','Hotkeys.ini','GCKeyNew.ini']:
    original=dolphin/'User/Config'/name
    if original.exists() and not (profile/'Config'/name).exists():shutil.copyfile(original,profile/'Config'/name)
ini=profile/'Config/Dolphin.ini'
if not ini.exists():
    settings=(dolphin/'User/Config/Dolphin.ini').read_text()
    ini.write_text('\n'.join(x for x in settings.splitlines() if not x.startswith(('ID =','WirelessMac','ISOPath')))+'\n')
save=Path('Wii/title/00010004/524d4350/data/rksys.dat')
if not (profile/save).exists() and (dolphin/'User'/save).exists():
    (profile/save).parent.mkdir(exist_ok=True,parents=True)
    shutil.copyfile(dolphin/'User'/save,profile/save)
(output/'Launch-HNS-Solo.cmd').write_text((output/'Launch-HNS-Cups.cmd').read_text().replace('HNS-Cups.json','HNS-Solo.json').replace('%CD%\\User','%CD%\\SoloUser').replace('HNS private VPS test','HNS offline cup browser'))
print(desc['display-name'],profile)

