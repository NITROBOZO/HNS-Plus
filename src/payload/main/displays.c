#include "common.h"
#ifdef HNS_SETTINGS
#include "player.h"
#include "racedata.h"
#include "raceinfo.h"

// PAL adaptation of rr-pulsar/UI/CtrlRaceBase. Input display attribution
// and permission notice in LICENSE-input-viewer.txt (mkw-sp, Pablo Stebler).
#define FN(a,r,...) ((r(*)(__VA_ARGS__))(a))
#define PTR(p,o) (*(u8**)((u8*)(p)+(o)))
#define FLOAT(p,o) (*(float*)((u8*)(p)+(o)))
extern u8 HnsActiveExtra[3];
extern u8 HnsSpeed,HnsInput,HnsHeads,HnsBrake;
typedef struct {
    u8 base[0x198];
    u32 methods[20];
    u8 *panes[14];
    float origin[2],range[2];
    u8 direction,hold;
} Meter;

static void drawDigits(Meter *meter,u32 value,u32 precision){
    u32 digits[7]={10,10,10,10,10,10,10};
    u32 n=0;
    if(value>=10000)digits[n++]=value/10000%10;
    if(value>=1000)digits[n++]=value/1000%10;
    digits[n++]=value/100%10;
    if(precision)digits[n++]=11;
    if(precision)digits[n++]=value/10%10;
    if(precision>1)digits[n++]=value%10;
    for(int i=0;i<7;i++){
        void *group=FN(0x8063c820,void*,void*,u32)(meter->base+0x98,i);
        if(group)FN(0x8063cb20,void,void*,u32,float)(group,0,(float)digits[i]);
    }
}
static void speedTick(Meter *m){
    FN(0x807ec3e0,void,void*)(m);
    u32 pid=FN(0x807ec7f8,u8,void*)(m);
    if(!PlayerHolder || !PlayerHolder->players || pid>=12 || pid>=PlayerHolder->playerCount || !PlayerHolder->players[pid])return;
    PlayerPointers *links=&PlayerHolder->players[pid]->pointers;
    u8 *body=PTR(links,8),*move=PTR(links,0x28);
    if(!move || !body || !PTR(body,0x90))return;
    u8 *phys=PTR(PTR(body,0x90),4);
    if(!phys)return;
    float sum[3];
    for(int i=0;i<3;i++)sum[i]=FLOAT(phys,0x14c+4*i)+FLOAT(phys,0xb0+4*i)+FLOAT(phys,0xc8+4*i);
    float v=FN(0x8019ac68,float,float*)(sum),cap=FLOAT(move,0x2c);
    if(v>cap)v=cap;
    if(!(v>=0 && v<1000))v=0;
    drawDigits(m,(u32)(v*100),HnsSpeed-1);
}
// Suppress the brake-drift plus and directional overlays, even before input is available.
static void hideChukExtras(Meter *m){
    for(int i=11;i<13;i++)if(m->panes[i])m->panes[i][0xbb]&=~1;
    for(int i=0;i<5;i++)if(m->panes[i])m->panes[i][0xbb]&=~1;
}
static void inputTick(Meter *m){
    FN(0x807ec3e0,void,void*)(m);
    if(HnsInput==2)hideChukExtras(m);
    else for(int i=5;i<=6;i++){
        u8 *accel=m->panes[i];
        if(!accel)continue;
        int pair=HnsBrake && !HnsActiveExtra[1];
        FLOAT(accel,0x2c)=pair?90.f:70.f;
        FLOAT(accel,0x30)=pair?7.f:-10.f;
    }
    if(!Raceinfo || !Raceinfo->players || !Racedata)return;
    u32 pid=Racedata->main.scenarios[0].settings.hudPlayerIds[0];
    if(pid>=12 || pid>=Racedata->main.scenarios[0].playerCount || !Raceinfo->players[pid])return;
    u8 *holder=Raceinfo->players[pid]->controllerHolder;
    if(!holder)return;
    u8 *state=holder+0x28;
    u32 mask=*(u16*)(state+4);
    int mirror=Racedata->main.scenarios[0].settings.modeFlags&1;
    if(HnsInput!=2){
        u32 dir=state[0x12];
        if(dir && dir<=4){
            m->direction=mirror && dir>=3?7-dir:dir;
            m->hold=10;
        }else if(m->hold && !--m->hold)m->direction=0;
        for(int i=0;i<5;i++){
            u8 *pane=m->panes[i];
            if(pane)pane[0xbb]=(pane[0xbb]&~1)|(m->direction==i);
        }
    }
    static const u8 bits[]={1,4,10,16};
    for(u32 i=5;i<13;i++){
        u8 *pane=m->panes[i];
        if(!pane)continue;
        int on=((mask&bits[(i-5)/2])!=0)==((i-5)&1);
        if(i>=11 && (!HnsBrake || HnsActiveExtra[1] || HnsInput==2))on=0;
        pane[0xbb]=(pane[0xbb]&~1)|on;
    }
    u8 *stick=m->panes[13];
    if(stick)for(u32 axis=0;axis<2;axis++)
        FLOAT(stick,0x2c+axis*4)=m->origin[axis]+m->range[axis]*FLOAT(state,8+axis*4)*(mirror && !axis?-1:1);
}
static void tint(Meter *m,const char *name){
    FN(0x807ebf20,void,void*,const char*,u32)(m,name,1);
}
static void addMeter(u8 *page,u32 index,Meter *m,int speed){
    static const char *names[]={"DpadOff","DpadUp","DpadDown","DpadLeft","DpadRight",
        "AccelOff","AccelPressed","TriggerLOff","TriggerLPressed","TriggerROff","TriggerRPressed",
        "TriggerBDOff","TriggerBDPressed","Stick"};
    static const char *groups[]={"Hundreds","Hundreds",0,"Tens","Tens",0,"Units","Units",0,
        "Dot","Dot",0,"Tenths","Tenths",0,"Hundredths","Hundredths",0,"Thousandths","Thousandths",0,0};
    static const char *empty[]={0,0};
    for(u32 i=0;i<sizeof(*m);i++)((u8*)m)[i]=0;
    FN(0x8063d798,void,void*)(m);
    for(u32 i=0;i<20;i++)m->methods[i]=((u32*)0x808d3a98)[i];
    m->methods[7]=(u32)(speed?speedTick:inputTick);
    PTR(m,0)=(u8*)m->methods;
    FN(0x8060246c,void,void*,u32,void*,u32)(page,index,m,0);
    u32 loader[10];
    FN(0x805c2c18,void,void*,void*)(loader,m);
    FN(0x805c2c60,void,void*,const char*,const char*,const char*,const char**)
        (loader,"game_image",speed?"PULSpeedo":HnsInput==2?"PULInputViewerChuk":"PULInputViewer",
        speed?"Speedo_1_1":"InputDisplay_1_0",speed?groups:empty);
    FN(0x805c2c20,void,void*,int)(loader,0);
    if(speed){
        char digit[]="speed0";
        for(int i=0;i<7;i++){digit[5]='0'+i;tint(m,digit);}
        tint(m,"kmh");
        drawDigits(m,0,HnsSpeed-1);
        return;
    }
    for(int i=HnsInput==2?5:0;i<14;i++)tint(m,names[i]);
    tint(m,"StickBackdrop");
    if(HnsInput==2)tint(m,"ChukBg");
    for(u32 i=0;i<14;i++)m->panes[i]=FN(0x805e8368,u8*,void*,const char*)(m->base+0xa8,names[i]);
    if(HnsInput==2)hideChukExtras(m);
    u8 *stick=m->panes[13];
    if(stick)for(int i=0;i<2;i++){
        m->origin[i]=FLOAT(stick,0x2c+4*i);
        m->range[i]=FLOAT(stick,0x44+4*i)*FLOAT(stick,0x4c+4*i)*(5.f/19.f);
    }
}
static void raceControls(u8 *page,u32 count){
    int local=Racedata && Racedata->main.scenarios[0].settings.gameType!=TYPE_ONLINE_SPECTATOR &&
        Racedata->main.scenarios[0].settings.hudPlayerIds[0]<12;
    Meter *speed=local && HnsSpeed?FN(0x80229dcc,Meter*,u32)(sizeof(Meter)):0;
    Meter *input=local && HnsInput?FN(0x80229dcc,Meter*,u32)(sizeof(Meter)):0;
    FN(0x8060245c,void,void*,u32)(page,count+(speed!=0)+(input!=0));
    if(speed)addMeter(page,count++,speed,1);
    if(input)addMeter(page,count,input,0);
}
static u32 iconCharacter(_Racedata *data,u32 a,u32 b,u32 pid){
    if(!data || pid>=12)return 0;
    RacedataPlayer *player=&data->main.scenarios[0].players[pid];
    return HnsHeads && !HnsActiveExtra[2] && player->characterId<0x2a && player->playerType!=PLAYER_CPU?0x2a:player->characterId;
}
void InstallRaceDisplays(void){
    _directWriteBranch((void*)0x808562d0,raceControls,true);
    _directWriteBranch((void*)0x807eb154,iconCharacter,true);
    _directWrite32((void*)0x807eb15c,0x60000000);
    _directWrite32((void*)0x807eb160,0x88de01b4);
}
#endif
