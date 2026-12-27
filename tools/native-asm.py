from pathlib import Path as P
p=P("payload/main/itemhit.S")
s=p.read_text()
a=s.index("# Do bl trick")
b=s.index("##################",a)
s=s[:a]+"""# Native translation must not branch into a local PC-capture label.
lis r5, HnsHitMultiplier@ha
addi r5, r5, HnsHitMultiplier@l
lfs f2, 0(r5)
fmuls f28, f28, f2
mtlr r3
blr
HnsHitMultiplier:
.float 1.25

"""+s[b:]
p.write_text(s)

# Keep the HNS tag event, then report no physical bump to the kart solver.
p=P("payload/main/itemhit.c")
s=p.read_text()
a=s.index("return result;",s.index("bool ItemHitLocal("))
p.write_text(s[:a]+"// The native client handles contact as a tag without a kart impulse.\n    return false;"+s[a+len("return result;"):])
