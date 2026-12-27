"""HNS sheet controls. Layouts and animations are resolved from the player's disc."""
from struct import pack
from trophies import textures

def arrow(right,combo=False):
    side='R' if right else 'L'
    layout='common_w021_yajirushi_right' if right else 'common_w016_yajirushi_left'
    if combo:layout='common_w020_file_kanri'
    table=bytearray()
    offsets={}
    def ref(name):
        if name not in offsets:
            offsets[name]=len(table)
            table.extend(name.encode('ascii')+b'\0')
        return offsets[name]
    ref('')
    ref(layout)
    message_table=ref('Menu') if combo else 0
    groups=[
        ('Loop','fuchi_pattern',[('Loop','fuchi_check_loop','')]),
        ('Select','select_free_g',[('Free','free',''),('FreeToSelect','free_to_select','Select'),
                                    ('Select','select',''),('SelectToFree','select_to_free','Free')]),
        ('SelectIn','chara_light_02',[('SelectIn','chara_light_02_select','SelectStop'),
                                      ('SelectStop','chara_light_02_stop','')]),
        ('OK','chara_light_01',[('OK','chara_light_01_ok','OKStop'),('OKStop','chara_light_01_stop','')]),
        ('Active','fade_in_out_g',[('Active','fade_in_after',''),('Inactive','fade_in_before','')])]
    if combo:
        groups=[(g,p.replace('chara','text'),[(a,f.replace('chara','text'),n) for a,f,n in clips]) for g,p,clips in groups[:-1]]
    anims=bytearray()
    panes=bytearray()
    for group,pane,clips in groups:
        panes+=pack('>4H',ref(group),ref(pane),len(anims)//12,len(clips))
        for name,file,next_name in clips:
            anims+=pack('>4Hf',ref(name),ref(layout+'_'+file+'.brlan'),ref(next_name),0,1.0)
    anim=pack('>4H',8,len(groups),8+len(panes),len(anims)//12)+panes+anims
    def transform(wide,y,inset):
        x=(278 if right else -94) if not wide else (278 if right else -78)
        x+=-inset if right else inset
        return (x,y,50,0.8,0.8)
    if not combo:
        # The centered arena list and arrow sheet share the same origin.
        rows=b''.join(pack('>4H11f4H',ref(name+side),255,1,0,0,
                           *transform(False,y,inset),*transform(True,y,inset),0,0,0,0)
                      for name,y,inset in [('HnsCup',102,0),('HnsArena',0,10)])
        variants=pack('>6H',12,2,132,0,132,0)+rows
    if combo:
        rows=bytearray()
        messages=bytearray()
        for i,(name,msg,x) in enumerate([('Random',22201,-182),('ButtonOK',2000,0),('Change',22202,182)]):
            sx=.70 if x else .46
            rows+=pack('>4H11f4H',ref(name),255,1,0,9,x,-115,0,sx,.86,x,-115,0,sx,.86,i,1,0,0)
            messages+=pack('>II',0,msg)
        variants=pack('>6H',12,3,192,3,216,0)+rows+messages
    head=pack('>4s8H',b'bctr',2,ref(layout),message_table,0,20,20+len(anim),20+len(anim)+len(variants),0)
    return head+anim+variants+table

def ui_archive(resources,active=None):
    # Rebuild U8 directory and offsets after inserting the two new controls.
    tree={'button':{'ctrl':{'HnsCupL.brctr':arrow(False),'HnsCupR.brctr':arrow(True)},'timg':textures(active)},
          'game_image':{'ctrl':{'spore.brctr':resources['spore.brctr']}},
          'message':{k:v for k,v in resources.items() if k.endswith('.bmg')}}
    # common_w020_file_kanri and its animations live under control/.
    tree['control']={'ctrl':{'HnsCombo.brctr':arrow(False,True)}}
    return pack_tree(tree)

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
