#if defined(HNS_CUPS) && defined(REGION_P)
.include "asm_setup.S"
# PAL Hybrid drift. Ismy, CLF78 and Ro, via Retro Rewind HybridDrift.cpp.
# No host option in HNS. Keep the existing manual/automatic save bit.
.global HnsSlide,HnsDrift3,HnsDrift4,HnsCharge,HnsRelease
HnsSlide:
    lwz r0,20(r3)
    lwz r12,0(r28)
    lwz r12,0(r12)
    lwz r12,20(r12)
    lwz r12,0(r12)
    lwz r12,4(r12)
    cmpwi r12,2
    beqlr
    cmpwi r12,0
    beq 1f
    lwz r12,4(r3)
    andis. r12,r12,0x1000
    bnelr
1:  li r0,0
    blr

.macro hybrid_state base
    lwz r0,20(\base)
    andi. r12,r0,0x2000
    beq 1f
    ori r0,r0,16
    stw r0,20(\base)
1:  lwz r0,4(\base)
    blr
.endm
HnsDrift3:
    hybrid_state r3
HnsDrift4:
    hybrid_state r4
HnsCharge:
    andi. r0,r0,16
    li r0,0
    stw r0,456(r3)
    blr
HnsRelease:
    lwz r3,4(r30)
    andi. r4,r3,0x84
    beq 1f
    lwz r4,20(r30)
    rlwinm r4,r4,0,28,26
    stw r4,20(r30)
    rlwinm r3,r3,0,4,2
    stw r3,4(r30)
1:  mr r3,r30
    blr
#endif
