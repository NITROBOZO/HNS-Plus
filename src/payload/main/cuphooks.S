#if defined(HNS_CUPS) && defined(REGION_P)
.include "asm_setup.S"
.global CupReceive,CupVoteLabel,CupWinningLabel,CupReset
#ifdef HNS_WII_TRANSFER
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
