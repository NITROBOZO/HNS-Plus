.include "asm_setup.S"

.extern snprintf, SystemManager, FilenameEndings, DefaultFileEnding, PatchSZSHook
.global PatchSZS

# Reserve two cache lines after the expanded HNS UI only. Keep r31
# (logical size), r12 (allocator) and the original alignment intact.
# The archive builder tags reserved Yaz0 bytes 12..15 as HNSU.
#if defined(HNS_CUPS) && defined(REGION_P)
.global HnsMenuAllocation
HnsMenuAllocation:
mr r4,r31
lwz r11,0x14(r28)
lwz r11,12(r11)
xoris r11,r11,0x484e
cmplwi r11,0x5355
bnelr
addi r4,r4,64
blr
#endif

# Get sourceCount and skip if less than 3
PatchSZS:
lhz r0, 0x8(r31)
cmplwi r0, 0x2
ble end

# Set state to 1 to replace name entirely
lwz r3, 0x18(r31)
li r0, 1
stw r0, 0x8(r3)

# Call snprintf
lwz r3, 0x10(r31)
lwz r3, 0x8(r3)
li r4, 0x80
lis r5, PatchFilename@h
ori r5, r5, PatchFilename@l
lis r6, DefaultFileEnding@h
ori r6, r6, DefaultFileEnding@l
bl snprintf

# Get sourceCount and skip if less than 4
lhz r0, 0x8(r31)
cmplwi r0, 0x3
ble end

# Set state to 1 to replace name entirely
lwz r3, 0x18(r31)
li r0, 1
stw r0, 0xC(r3)

# Call snprintf
lwz r3, 0x10(r31)
lwz r3, 0xC(r3)
li r4, 0x80
lis r5, PatchFilename@h
ori r5, r5, PatchFilename@l

# Get ending based on language (will work on all regions)
lis r7, SystemManager@ha
lwz r7, SystemManager@l(r7)
lwz r7, 0x5C(r7)
slwi r7, r7, 2
lis r6, FilenameEndings@h
ori r6, r6, FilenameEndings@l
lwzx r6, r6, r7
#if defined(HNS_CUPS) && defined(REGION_P) && !defined(HNS_SOLO)
bl HnsPatchPath
#else
bl snprintf
#endif

# Original instruction
end:
lwz r0, 0x14(r1)
b PatchSZSHook+4

PatchFilename:
.string "/Scene/UI/Patch%s"
.align 2
