#if defined(HNS_CUPS) && defined(REGION_P)
#include "common.h"
extern void HnsSlide(void),HnsDrift3(void),HnsDrift4(void),HnsCharge(void),HnsRelease(void);
void ApplyHybrid(void){
    _directWriteBranch((void*)0x8057930c,HnsSlide,true);
    _directWriteBranch((void*)0x80578dcc,HnsSlide,true);
    _directWriteBranch((void*)0x8057dfa8,HnsDrift3,true);
    _directWriteBranch((void*)0x8057e018,HnsDrift4,true);
    _directWriteBranch((void*)0x8057e108,HnsCharge,true);
    _directWriteBranch((void*)0x80594aa8,HnsRelease,true);
    _directWrite8((void*)0x8059450e,0x20);
    _directWrite32((void*)0x80594a60,0x60000000);
    _directWrite32((void*)0x805a35bc,0x38600000);
    _directWrite16((void*)0x80745ab0,0x4800);
    // The four-byte field starts on a halfword boundary.
    _directWrite16((void*)0x808cb70a,0);
    _directWrite16((void*)0x808cb70c,0);
}
#endif
