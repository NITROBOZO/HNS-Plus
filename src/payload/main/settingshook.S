#if defined(HNS_CUPS) && defined(REGION_P) && !defined(HNS_SOLO)
.include "asm_setup.S"
.global HnsPageInit
# At Section::CreateAndInitPage, r31 = section + 4*pageId.
HnsPageInit:
slwi r5,r4,2
subf r5,r5,r31
b HnsInitWithSettings
# RR UI/MiiTag.cpp. Preserve HNS visibility checks and the game's color by default.
.global HnsTagColor
HnsTagColor:
lwz r28,0x2c(r1)
lis r12,HnsMiiColor@ha
lbz r12,HnsMiiColor@l(r12)
cmpwi r12,0
beqlr
cmplwi r30,12
bgelr
lis r12,Racedata@ha
lwz r12,Racedata@l(r12)
cmpwi r12,0
beqlr
mulli r11,r30,0xf0
add r12,r12,r11
lwz r28,0x9c(r12)
stw r28,0x14(r1)
stw r28,0x2c(r1)
blr
#endif
