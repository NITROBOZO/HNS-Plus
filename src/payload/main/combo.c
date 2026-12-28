#if defined(HNS_CUPS) && defined(REGION_P) && !defined(HNS_SOLO)
// PAL HNS one-player friend rooms. Adapted from MelgMKW's MIT Pulsar
// UI/ChangeCombo/ChangeCombo.cpp. The game owns the selection pages.
#include "common.h"
#include "hnsrandom.h"
#define F(a,r,...) ((r(*)(__VA_ARGS__))(a))
#define PTR(p,o) (*(u8**)((p)+(o)))
#define WORD(p,o) (*(u32*)((p)+(o)))
static u8 *room,*buttons;
static u32 mode,frames,driver,vehicle;
static u32 previousVehiclePlusOne,modelWait;
static u8 *hover,*rollingPage;
static u8 *page(u32 id){return PTR(room,8+4*id);}
static int inRoom(void){
    u8 *mgr=*(u8**)0x809c1e38;
    return mgr && room && PTR(mgr,0)==room && WORD(room,0)==0x60;
}
static void createPages(u8 *section,u32 id){
    room=section;
    buttons=0;
    mode=0;
    F(0x80622d08,void,u8*,u32)(section,id);
    for(u32 p=0x6b;p<=0x6d;p++)
        if(!page(p))F(0x80622d08,void,u8*,u32)(section,p);
}
static void group(u8 *vr,u32 count){
    buttons=0;
    mode=0;
    if(inRoom() && page(0x90) && page(0x6b) && page(0x6c) && page(0x6d)){
        buttons=F(0x80229dcc,u8*,u32)(2*0x254+2*20);
        if(buttons){
            u8 *timer=page(0x90)+0x6c;
            PTR(page(0x6b),0x90c)=timer;
            PTR(page(0x6b),0x6c4+0x184)=timer;
            PTR(page(0x6c),0x6f0)=timer;
            PTR(page(0x6d),0x6c4)=timer;
            count+=4;
        }
    }
    F(0x8060245c,void,u8*,u32)(vr,count);
}
static void load(u8 *btn,const char *folder,const char *name,const char *variant,u32 players,u32 flags,u32 hidden){
    F(0x805bd518,void,u8*,const char*,const char*,const char*,u32,u32,u32)
        (btn,buttons?"button":folder,buttons?(btn==buttons || btn==buttons+0x254?"HnsSideCombo":"PULiMemberConfirmButton"):name,variant,players,flags,hidden);
}
int HnsComboControl(u8 *m){
    if(!buttons || !m || !inRoom())return 0;
    return m==buttons+0x174 || m==buttons+0x254+0x174 || m==page(0x91)+0x564+0x174;
}
static void click(u8 *vr,u8 *btn,u32 hud){
    if(WORD(vr,8)!=4 || mode)return;
    mode=btn==buttons?1:2;
    if(mode==1){
        hover=rollingPage=0;
        modelWait=0;
        driver=hnsDraw(24);
        vehicle=hnsDraw(previousVehiclePlusOne?11:12);
        if(previousVehiclePlusOne && vehicle+1>=previousVehiclePlusOne)vehicle++;
        frames=36;
    }
    F(0x8064ae6c,void,u8*,u8*,u32)(vr,btn,hud);
}
static void ready(u8 *ok,u32 hud){
    u8 *vr=ok-0x564;
    if(buttons)for(u32 i=0;i<2;i++){
        u8 *b=buttons+i*0x254;
        u8 *handler=buttons+2*0x254+i*20;
        F(0x805bd3a8,void,u8*)(b);
        F(0x8060246c,void,u8*,u32,u8*,u32)(vr,15+i,b,0);
        load(b,"button","PULiMemberConfirmButton",i?"Change":"Random",1,0,0);
        PTR(handler,0)=PTR(vr,0x44);
        PTR(handler,4)=vr;
        WORD(handler,8)=0;
        WORD(handler,12)=~0u;
        PTR(handler,16)=(u8*)click;
        F(0x805bdac8,void,u8*,u8*,u32)(b,handler,0);
    }
    if(buttons){
        extern void HnsVotingButton(u8*,u8*);
        HnsVotingButton(vr,buttons);
    }
    F(0x805bdaf0,void,u8*,u32)(ok,hud);
}
static void layer(u8 *mgr,u32 id,u32 dir){
    if(inRoom() && mode){
        id=0x6b;
        if(mode==2)mode=0;
    }
    F(0x806025b0,void,u8*,u32,u32)(mgr,id,dir);
}
static u8 *child(u8 *g,u32 i){
    return g && PTR(g,0) && i<WORD(g,16)?PTR(PTR(g,0),4*i):0;
}
static u8 *rollButton(u8 *p,int chars,u32 pos){
    if(chars)return F(0x807e35b0,u8*,u8*,u32)(p+0x6c4,pos);
    u8 *list=child(p+0x24,2);
    u8 *row=list?child(list+0x68,pos/2):0;
    return row?child(row+0x68,pos%2):0;
}
static void roll(u8 *p){
    if(mode!=1 || !inRoom() || WORD(p,8)!=4)return;
    int chars=p==page(0x6b);
    if(!chars && p!=page(0x6c))return;
    if(rollingPage!=p){
        rollingPage=p;
        hover=0;
        // Include the initial selection, even if it is a Mii.
        u8 *focus=PTR(p,0x430+0x54);
        u8 *drivers=PTR(p,0x6c4+0x1b0);
        for(u32 i=0;focus && i<(chars?26:12);i++){
            u8 *candidate=chars?(drivers?drivers+i*0x260:0):rollButton(p,0,i);
            if(candidate && candidate+0x174==focus){hover=candidate;break;}
        }
    }
    p[0x43c]=1;
    if(frames && --frames%4)return;
    // Stop on the winner four frames before clicking. Hover requests the
    // vehicle, then MenuKartModelMgr::Update publishes it to the driver.
    u32 step=frames?frames/4-1:0;
    u32 pos=chars?(driver+step)%24:(vehicle+step)%12;
    u8 *b=rollButton(p,chars,pos);
    if(!b || b[0x80] || b[0x1e9]){
        if(!frames){mode=0;p[0x43c]=0;}
        return;
    }
    if(hover!=b){
        if(hover)F(0x805be130,void,u8*,u32,s32)(hover,0,-1);
        F(0x805bdffc,void,u8*,u32,s32)(b,0,-1);
        F(0x805bdb44,void,u8*,u32)(b,0);
        hover=b;
    }
    if(!frames){
        if(!chars){
            // SwitchState reads MenuDriverModel::kart at +0x14 to choose
            // the kart/bike animation. Never confirm the preceding model.
            u8 *models=*(u8**)0x809c1988;
            u8 *drivers=models?PTR(models,0x14):0;
            u8 *model=drivers?PTR(drivers,0x18):0;
            u32 id=WORD(b,0x240);
            if(id>=36 || WORD(p,0x6f4)!=id || (model && WORD(model,0x14)!=id)){
                if(++modelWait>=30){mode=0;p[0x43c]=0;}
                return;
            }
        }
        p[0x43c]=0;
        if(chars)frames=36;
        else {
            previousVehiclePlusOne=vehicle+1;
            mode=0;
        }
        F(0x805be358,void,u8*,u32,s32)(b,0,-1);
    }
}
void ApplyCombo(void){
    _directWriteBranch((void*)0x8062e7e0,createPages,true);
    _directWrite32((void*)0x806508d4,0x60000000);
    _directWriteBranch((void*)0x8064a61c,group,true);
    _directWriteBranch((void*)0x8064a6e8,load,true);
    _directWriteBranch((void*)0x8064a830,ready,true);
    _directWriteBranch((void*)0x806509d0,layer,true);
    _directWrite32((void*)0x808d9308,(u32)roll);
    _directWrite32((void*)0x808d98c8,(u32)roll);
}
#endif

