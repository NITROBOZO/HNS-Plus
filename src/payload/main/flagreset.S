.include "asm_setup.S"

.extern IsInfection, PrevSeekers
.global FlagReset

FlagReset:
li r12, 0
#if defined(HNS_CUPS) && defined(REGION_P) && !defined(HNS_SOLO)
lis r11,HnsActiveExtra@ha
addi r11,r11,HnsActiveExtra@l
stb r12,0(r11)
stb r12,1(r11)
stb r12,2(r11)
#endif
lis r11, IsInfection@ha
stw r12, IsInfection@l(r11)
stw r12, IsInfection@l+4(r11)
sth r12, IsInfection@l+8(r11)

#if defined(HNS_CUPS) && defined(REGION_P)
lis r11, Showdown@ha
stb r12, Showdown@l(r11)
lis r11, IsInfection@ha
#endif
li r12, -1
sth r12, PrevSeekers@l(r11)
blr
