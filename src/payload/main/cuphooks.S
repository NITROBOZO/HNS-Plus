#if defined(HNS_CUPS) && defined(REGION_P)
.include "asm_setup.S"
.global CupReceive,CupVoteLabel,CupWinningLabel,CupReset
#ifdef HNS_WII_TRANSFER

# Return expanded sound buffers only for the file ids that exceeded their
# original slots. Both PAL methods originally begin with stwu r1,-80(r1).
.macro HNS_SOUND name,offset,resume
.global \name
\name:
cmplwi r4,1024
bge 1f
lis r12,HnsSoundCache@ha
lwz r12,HnsSoundCache@l(r12)
slwi r11,r4,3
add r12,r12,r11
lwz r12,\offset(r12)
cmpwi r12,0
beq 1f
mr r3,r12
blr
1:
stwu r1,-80(r1)
lis r12,0x800a
ori r12,r12,\resume
mtctr r12
bctr
.endm
HNS_SOUND HnsSoundFile,0,0x1564
HNS_SOUND HnsSoundWave,4,0x16b4
# RMCP DVDConvertPathToEntrynum original prologue. Preserve caller LR.
.global HnsDiscLookup
HnsDiscLookup:
stwu r1,-48(r1)
lis r12,0x8015
ori r12,r12,0xdf50
mtctr r12
bctr
# RMCP SetModelColorsImpl takes the manager in r3 and the model in r4.
# Skip just this color pass on invalid resources, leaving the model intact.
.global HnsRecolorEntry
HnsRecolorEntry:
stwu r1,-32(r1)
mflr r0
stw r0,36(r1)
stw r3,16(r1)
stw r4,20(r1)
mr r3,r4
bl HnsCanRecolor
cmpwi r3,0
lwz r3,16(r1)
lwz r4,20(r1)
lwz r0,36(r1)
mtlr r0
addi r1,r1,32
beqlr
stwu r1,-96(r1)
lis r12,0x8056
ori r12,r12,0xbe24
mtctr r12
bctr
# RMCP SetModelTEVSwapMode has already saved LR and r25, and r25
# contains the model. Use a private frame for the call and preserve r3.
.global HnsSwapEntry
HnsSwapEntry:
stwu r1,-32(r1)
stw r3,16(r1)
mr r3,r25
bl HnsCanSwap
cmpwi r3,0
lwz r3,16(r1)
addi r1,r1,32
lis r12,0x8056
beq 1f
mr r4,r25
lwz r5,0x10(r4)
ori r12,r12,0xaa40
b 2f
1:
ori r12,r12,0xab18
2:
mtctr r12
bctr
# RMCP ResAnmChr::GetAnmResult. An absent dictionary or entry
# leaves r5 null. Return an unbound result (flags = 0), preserving LR.
.global HnsAnimationNode
HnsAnimationNode:
cmpwi r5,0
bne 1f
li r0,0
stw r0,0(r4)
blr
1:
lwz r8,4(r5)
lis r12,0x8005
ori r12,r12,0x5594
mtctr r12
bctr
.global HnsEmitter
HnsEmitter:
cmpwi r3,0
bne 1f
lis r3,HnsEmptyEmitter@ha
addi r3,r3,HnsEmptyEmitter@l
addi r3,r3,-150
1:
lbz r0,150(r3)
blr
HnsEmptyEmitter:
.long 0
.global HnsLinkHook
HnsLinkHook:
mr r4,r23
b HnsTextureName
#endif
CupReceive:
mr r6,r19
b HnsImport
CupVoteLabel:
lis r26,HnsVoteMsg@ha
lwz r26,HnsVoteMsg@l(r26)
blr
CupWinningLabel:
lis r12,HnsWinMsg@ha
lwz r0,HnsWinMsg@l(r12)
blr
CupReset:
stwu r1,-64(r1)
mflr r0
stw r0,68(r1)
stw r3,8(r1)
bl ResetCups
lwz r3,8(r1)
lwz r0,68(r1)
mtlr r0
lis r12,0x8066
addi r12,r12,-88
mtctr r12
bctr
#endif
