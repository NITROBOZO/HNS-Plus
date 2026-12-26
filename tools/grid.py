# Positive IDs are immutable network IDs. Negative IDs use the player's disc.
# None leaves a disabled row in a short cup.
native={16:'GCN Peach Beach',19:'GCN DK Mountain',20:'DS Yoshi Falls',21:'DS Desert Hills',
22:'DS Peach Gardens',23:'DS Delfino Square',24:'SNES Mario Circuit 3',25:'SNES Ghost Valley 2',
26:'N64 Mario Raceway',27:'N64 Sherbet Land',28:"N64 Bowser's Castle",37:'GCN Cookie Land',
38:'DS Twilight House',39:'SNES Battle Course 4',41:'N64 Skyscraper'}
race=[]
battle=[]
def add(lst,tag,title,icon,*ids):
    assert 1<=len(ids)<=4
    label=' '.join(part for part in (tag,title.strip()) if part)
    if lst is race:
        label+=' Cup'
    lst.append((tag,label,icon,list(ids)+[None]*(4-len(ids))))
# Four cups per console in a 2 by 2 block, suitable for scrolling columns.
for tag,base,tracks in [
 ('N64',5,[(1,2,3,4),(5,6,7,-26),(8,-27,9,83),(10,11,12,13)]),
 ('GCN',14,[(41,-16,54,46),(44,53,45,51),(50,47,43,-19),(52,42,48,49)]),
 ('DS',18,[(29,-20,30,31),(-21,-23,32,33),(34,35,36,37),(38,-22,39,40)]),
 ('3DS',26,[tuple(range(i,i+4)) for i in range(57,73,4)])]:
    for j,title in enumerate(['Mushroom','Flower','Star','Special']):
        add(race,tag,title,base+j,*tracks[j])
# Remaining Nintendo console, then the arcade series in release order.
add(race,'SNES','',34,-25,-24,82)
add(race,'Arcade GP','A',30,17,18,19,20)
add(race,'Arcade GP','B',31,21,22,23)
add(race,'Arcade GP2','',32,24,25,26)
add(race,'Arcade DX','',33,27,28)
# Arena cups are kept after the race grid, never interleaved with it.
add(battle,'N64','Battle',5,14,15,16,-41)
add(battle,'GCN','Battle 1',14,-37,55,77)
add(battle,'GCN','Battle 2',15,56,78,76)
add(battle,'DS','Battle',18,73,-38,74,75)
add(battle,'3DS','Battle',26,79,80,81)
# Keep every console in its own row through wraparound; then the arcade series;
# then the arena cups, so battle stages stay out of the race columns.
order=[i+j for i in (0,8) for k in (0,1,4,5) for j in (k,k+2)]+list(range(16,21))
cups=[race[i] for i in order]+battle
def build_grid(rows):
    assert sorted(x for _,_,_,ids in cups for x in ids if x and x>0)==list(range(1,84))
    result=[]
    for tag,title,icon,ids in cups:
        tracks=[(rows[x-1]['title'] if x>0 else native[-x]) if x else None for x in ids]
        prefix={'Arcade GP':'GP','Arcade GP2':'GP','Arcade DX':'DX'}.get(tag,tag)
        assert all(not t or t.startswith(prefix+' ') for t in tracks)
        result.append(dict(name=title.strip(),tracks=tracks,ids=ids))
    return result
