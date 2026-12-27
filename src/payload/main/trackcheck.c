#include "common.h"
#include "dwc.h"
#include "hidenseek.h"
#include "os.h"
#include "racedata.h"
#include "raceinfo.h"
#include "racemodeonline.h"
#include "rknetcontroller.h"

extern u32 ptr_miscPacketHandler; // if this is a pointer shouldn't i be defining it as such?
bool finishedTrackCheck;

void InsertTrackIdent(RaceModeOnlineVs *RaceModeOnlineVs) {
    if(!DWC_IsServerMyself()){
        RaceModeOnlineVs->outPacket.minimumRaceFinishTime = ENPTCRC; // Replace unused field with CRC32 of the ENPT section for the current track
    }
    clearSendRH2(ptr_miscPacketHandler);
}


// Mirror GetRaceHeader2Buffer without passing an AID through its PID lookup again.
static bool readable(u32 address, u32 bytes) {
    return !(address & 3) && ((address >= 0x80000000 && address <= 0x81800000 - bytes) ||
        (address >= 0x90000000 && address <= 0x94000000 - bytes));
}
static u32 trackCRC(u8 *net, u32 aid, u32 bank) {
    u32 split = *(u32*)(net + 0x150 + 48*bank + 4*aid);
    if (!readable(split,12)) return 0;
    u32 holder = *(u32*)(split+8);
    if (!readable(holder,12) || *(u32*)(holder+8)<0x1c) return 0;
    u32 packet = *(u32*)holder;
    return readable(packet,0x1c) ? ((RaceHeader2VS*)packet)->minimumRaceFinishTime : 0;
}

void CheckTrackIdent(void) {
    if (!Raceinfo || !Racedata || !RKNetController || !ENPTCRC ||
        Raceinfo->timer < 240 || Raceinfo->timer > 360 || Raceinfo->timer % 5) return;
    u32 count = Racedata->main.scenarios[0].playerCount;
    if (count > 12) return;
    u32 host = DWC_GetServerAid();
    if (host >= 12) return;
    bool localHost = DWC_IsServerMyself();
    for (u32 pid=0; pid<count; ++pid) {
        u8 *state = &HideNSeekData.players[pid].doneTrackCheck;
        if (*state || Racedata->main.scenarios[0].players[pid].playerType != PLAYER_REAL_ONLINE) continue;
        bool irq = OSDisableInterrupts();
        _RKNetController *controller = RKNetController;
        u8 *net = (u8*)controller;
        u32 aid = controller->aidsToPids[pid];
        u32 sub = *(u32*)(net+0x291c);
        if (aid < 12 && aid != host && sub < 2 &&
            (*(u32*)(net+0x48+sub*0x58) & (1u<<aid)) &&
            !(controller->disconnectedAids & (1u<<aid)) &&
            !(controller->disconnectedPlayers & (1u<<pid))) {
            u32 bank = *(u32*)(net+0x27a4+32*aid);
            if (bank < 2) {
                u32 crc = trackCRC(net,aid,bank);
                if (crc == ENPTCRC) *state = 1;
                // Require agreement from both received buffers before reporting a mismatch.
                else if (crc && crc == trackCRC(net,aid,bank^1)) {
                    *state = 2;
                    if (localHost) DWC_CloseConnectionHard(aid);
                }
            }
        }
        OSRestoreInterrupts(irq);
    }
}
