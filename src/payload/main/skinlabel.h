#include "dvd.h"
// A per-launch cookie prevents stale license selections from being reused.
typedef struct {
    u8 button[BUTTON_SIZE];
    u32 methods[19],click[5],frames;
    u16 text[72];
} SkinLabel;
static u32 lastSkinCookie[2],lastSkinSlot,lastChoice;

static int announceSlot(u32*,u32,u32);
static u32 voteToken,hasVoteMonitor;
#ifndef HNS_WII_TRANSFER
static u32 desktopWaiting,desktopProgress,desktopRetry;
u32 DesktopProgress(void){return desktopProgress;}
int DesktopPending(void){return desktopWaiting!=0;}
void DesktopReset(void){desktopRetry=desktopProgress=desktopWaiting=0;if(lastChoice&&lastSkinSlot)announceSlot(lastSkinCookie,lastSkinSlot,0);}
// Called on the Vote page thread, never from the SELECT packet sender.
void DesktopPoll(int refresh){
    static u32 last;
    if(!HnsSkinSharing||!hasVoteMonitor||!lastChoice)return;
    if(refresh)desktopRetry=desktopWaiting=1;
    u32 now=FN(0x801aad74,u32,void)();
    if(now-last<15187500u)return;
    last=now;
    if(desktopRetry){
        u32 choice=lastChoice;
        lastChoice=0;
        if(!announceSlot(lastSkinCookie,lastSkinSlot,choice)){lastChoice=choice;return;}
        desktopRetry=0;
    }
    DVDHandle file;
    if(!FN(0x8015e2bc,int,const char*,DVDHandle*)("/hns/live/status.bin",&file))return;
    u8 scratch[128];
    u32 *data=(u32*)(((u32)scratch+31)&~31u);
    int read=file.length==96?FN(0x8015e834,s32,DVDHandle*,void*,u32,u32,u32)(&file,data,96,0,2):0;
    FN(0x8015e568,void,DVDHandle*)(&file);
    if(read==96&&data[0]==lastSkinCookie[0]&&data[1]==lastSkinCookie[1]&&
       data[2]==lastSkinSlot&&data[21]==0x484e5303&&data[23]==~data[22]){
        if(data[19]==voteToken && (data[20]>>16)==0x534b)
            desktopProgress=data[20]&65535;
        desktopWaiting=data[22]!=voteToken;
    }
}
#endif
static int announceSlot(u32 *data,u32 slot,u32 choice){
    if(lastChoice==choice && lastSkinSlot==slot && data[0]==lastSkinCookie[0] && data[1]==lastSkinCookie[1])return 1;
    u32 f[35];
    const char *path="hnssync.dat";
    int rc=FN(0x8019c800,int,const char*,void*,u32)(path,f,2);
    if(rc==-12){
        if(FN(0x8019b43c,int,const char*,u32,u32)(path,0x30,0))return 0;
        rc=FN(0x8019c800,int,const char*,void*,u32)(path,f,2);
    }
    if(rc)return 0;
    u8 scratch[64];
    u32 *record=(u32*)(((u32)scratch+31)&~31u);
    for(int i=0;i<8;i++)record[i]=0;
    record[0]=data[0];record[1]=data[1];record[2]=slot;
    record[3]=0x484e5302;record[4]=choice;record[5]=~choice;
#ifndef HNS_WII_TRANSFER
    if(choice&&hasVoteMonitor){
        if(!++voteToken)voteToken=1;
        record[6]=voteToken;record[7]=~voteToken;
    }
#endif
    int bytes=FN(0x8019b884,int,void*,void*,u32)(f,record,32);
    if(FN(0x8019ca80,int,void*)(f)||bytes!=32)return 0;
#ifndef HNS_WII_TRANSFER
    desktopWaiting=record[6];
#endif
    lastChoice=choice;lastSkinSlot=slot;lastSkinCookie[0]=data[0];lastSkinCookie[1]=data[1];
    return 1;
}
// Only publish committed selections, never the character/vehicle hover animation.
static void skinTick(SkinLabel*);
static void syncSettingChanged(void){
#ifdef HNS_WII_TRANSFER
    extern void WiiReset(void);
    WiiReset();
#else
    desktopRetry=desktopProgress=desktopWaiting=0;
    if(!HnsSkinSharing && lastSkinSlot)announceSlot(lastSkinCookie,0,0);
#endif
}
void HnsSkinChoice(void){
    if(!HnsSkinSharing)return;
#ifndef HNS_WII_TRANSFER
    if(!lastSkinSlot)return;
#endif
    u8 *mgr=*(u8**)0x809c1e38;
    if(!mgr || !PTR(mgr,0) || WORD(PTR(mgr,0),0)!=0x60)return;
    u8 *params=PTR(mgr,0x98);
    if(!params)return;
    u32 driver=WORD(params,0x12c),kart=WORD(params,0x13c);
    if(driver<42 && kart<36){
#ifdef HNS_WII_TRANSFER
        extern void WiiSelect(u32,u32);
        WiiSelect(driver,kart);
#else
        announceSlot(lastSkinCookie,lastSkinSlot,0x10000|(driver<<8)|kart);
#endif
    }
}
static void skinTick(SkinLabel *label){
    if(!HnsSkinSharing){label->button[0x80]=1;label->frames=0;return;}
    if(label->frames){label->frames--;return;}
    label->frames=59;
    u8 *save=*(u8**)0x809bd748;
    if(!save)return;
    u32 slot=*(u16*)(save+0x36)+1;
    if(slot>4)return;
    const char *path="/hns/live/status.bin";
    if(FN(0x8015df4c,s32,const char*)(path)<0){label->button[0x80]=1;label->frames=600;return;}
    DVDHandle file;
    if(!FN(0x8015e2bc,int,const char*,DVDHandle*)(path,&file))return;
    u8 scratch[128];
    u32 *data=(u32*)(((u32)scratch+31)&~31u);
    int read=file.length==96?FN(0x8015e834,s32,DVDHandle*,void*,u32,u32,u32)(&file,data,96,0,2):0;
    FN(0x8015e568,void,DVDHandle*)(&file);
    if(read!=96 || !(data[0]|data[1]))return;
    hasVoteMonitor=data[21]==0x484e5303;
    const char *msg="Skins - connecting";
    if(!announceSlot(data,slot,lastChoice))msg="Skin sync unavailable";
    else if(data[2]==slot)msg=(char*)(data+3);
    int i=0;
    while(i<70 && msg[i]>=32 && msg[i]<127){label->text[i]=msg[i];i++;}
    label->text[i]=0;
    if(i)chatLabel(label->button,label->text,0);
    label->button[0x80]=!i;
}
static void addSkinLabel(u8 *page,u32 idx){
#ifdef HNS_WII_TRANSFER
    extern void WiiReset(void);
    WiiReset();
#endif
    if(lastChoice && lastSkinSlot)announceSlot(lastSkinCookie,lastSkinSlot,0);
    SkinLabel *l=FN(0x80229dcc,SkinLabel*,u32)(sizeof(SkinLabel));
    if(!l)return;
    l->frames=0;
    action(l->click,page,0x44,openSettings);
    load(page,l->button,idx,"SkinStatus","Page0",l->click);
    visible(l->button,0);
    u32 *methods=(u32*)PTR(l->button,0);
    for(u32 n=0;n<19;n++)l->methods[n]=methods[n];
    l->methods[7]=(u32)skinTick;
    PTR(l->button,0)=(u8*)l->methods;
}

// Reuse the vote screen's native top title so the player list stays clear.
void SkinTitle(u8 *page,u32 progress,int pending){
    extern int snprintf(char*,u32,const char*,...);
    static u16 text[48];
    static u8 *previous;
    static u32 frames;
    static u32 state;
    u32 value=progress|(pending<<16);
    if(previous==page && value==state && (++frames%30))return;
    previous=page;state=value;
    char line[48];
    u32 total=progress&255,done=(progress>>8)&255;
    snprintf(line,sizeof line,pending==2?"Skin check ended":
        !total?(pending?"Checking skins...":"Skins ready"):
        done<total?"Downloading skins %u/%u":
        pending?"Checking skins %u/%u":"Skins ready %u/%u",done,total);
#ifdef HNS_WII_TRANSFER
    extern const char *HnsUploadStatus(void);
    extern void HnsUploadName(char*);
    const char *why=HnsUploadStatus();
    if(why && !pending){
        char file[32];
        HnsUploadName(file);
        snprintf(line,sizeof line,"%u/%u - %s: %s",done,total,why,file);
    }else if(!pending&&!total)snprintf(line,sizeof line,"Skins ready - no downloads");
#endif
    if(!HnsSkinSharing)snprintf(line,sizeof line,"Skin sharing off");
#ifndef HNS_WII_TRANSFER
    else if(!hasVoteMonitor)snprintf(line,sizeof line,"Skin sync unavailable");
    else if(!pending&&!total)snprintf(line,sizeof line,"Skins ready - no downloads");
#endif
    int i=0;
    for(;i<47&&line[i];i++)text[i]=line[i];
    text[i]=0;
    chatLabel(page+0x6c,text,1);
}
