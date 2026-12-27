.include "asm_setup.S"

.extern HalfTimer
.global RaceCountMod

# Get HalfTimer value
RaceCountMod:
#if defined(HNS_CUPS) && defined(REGION_P) && !defined(HNS_SOLO)
lis r7,HnsActiveExtra@ha
lbz r7,HnsActiveExtra@l(r7)
cmpwi r7,0
beq 1f
addi r7,r7,2
b 2f
1:
#endif
lis r7, HalfTimer@ha
lbz r7, HalfTimer@l(r7)

2:
# Get pointer to count array
lis r12, RaceCounts@h
ori r12, r12, RaceCounts@l

# Get corresponding race count
lbzx r0, r7, r12
blr

RaceCounts:
.byte 1, 3, 0, 0, 1, 3
.align 4
