#include "common.h"
#ifdef HNS_SETTINGS
#include "raceinfo.h"
#include "racedata.h"
// PAL controls and section contexts based on Retro-Rewind-Team/rr-pulsar
// Settings/UI/{SettingsPageSelect,SettingsPanel,ExpOptionsPage} and Race/AutoAcceleration.

// The game owns each section, its control groups and the backing scene heap.
#define FN(a,r,...) ((r(*)(__VA_ARGS__))(a))
#define PTR(p,o) (*(u8**)((p)+(o)))
#define WORD(p,o) (*(u32*)((p)+(o)))
#define FLOAT(p,o) (*(float*)((p)+(o)))
enum { OPTIONS=0xc0, FRIENDS=0x8d, LOBBY=0x9d, VOTE=0x91 };
enum { HOME, RACE, MENU, SOUND, MISC, ONLINE, FROOM, PREVIEW };
enum { LABEL=22400, BUTTON_SIZE=0x254 };
static const u8 offline[]={RACE,MENU,SOUND,MISC};
static const u8 online[]={RACE,MENU,SOUND,ONLINE,FROOM};
static const u8 voting[]={RACE,MENU,ONLINE,SOUND};
static const u8 choices[]={2,2,3,3,2,2,2,2,4,2,2};
// Both conversions are self-inverse. Show timers shortest first while keeping
// the stored and network order (10 minutes, 5 minutes, 1 hour).
static u8 roomValue(u32 i,u8 v){
    if(i==2 && v<2)return v^1;
    return v^(i==6 || i==9 || i==10);
}
// Active host rules are distinct from preferences. Zero keeps legacy behavior.
u8 HnsActiveExtra[3];
// Byte zero is reserved for the game mode, selected on Start.
u8 HnsRules[12] __attribute__((aligned(4)))={0};
u8 HnsRememberCups=0,HnsQuietFinish=0;
u8 HnsSkinSharing=1;
#ifdef HNS_WII_TRANSFER
u8 HnsMyStuff=1;
#define LOCAL_SETTINGS ,TOGGLE(HnsMyStuff,22565,0)
#else
#define LOCAL_SETTINGS
#endif
static u8 sharingConfigured;
static void syncSettingChanged(void);
static u8 reservedFlash,fastMenus,prediction,engineVolume,voiceVolume;
static u8 startupLicense,startupChecked,bootOnline,bootHandled;
static u8 hideRandom,previewPending,autoAccel,disableBloom,halfRate,reset;
u8 HnsHideTags,HnsAlphabetical,HnsMiiColor;
extern u8 HnsColor,HnsLanguage,HnsShortTags,HnsPrivacy;
static u8 fov;
u8 HnsBrake,HnsHeads,HnsInput,HnsSpeed;
// RR MiscUI camera aspect selection. Return a copy, never modify disc parameters.
static u32 *camera(u32 weight,u32 screens){
    static u32 copy[9*4*4];
    u32 *source=FN(0x805927d4,u32*,u32,u32)(weight,screens);
    if(!source || !fov)return source;
    for(u32 i=0;i<sizeof(copy)/4;i++)copy[i]=source[(i&~4u)|(fov==1?4:0)];
    return copy;
}
// Controller masks and braking conditions from RR's Race/200cc.cpp.
// Keep the original virtual update for both karts and bikes.
static void speedUpdate(u8 *move){
    FN(WORD(PTR(move,0xc),0x44),void,u8*)(move);
    if(!HnsBrake || HnsActiveExtra[1] || !PTR(move,0))return;
    u8 *status=PTR(PTR(move,0),4);
    if(!status || !PTR(status,0x18))return;
    if((WORD(status,4)&0x8014001f)!=0x4000f)return;
    u8 *holder=FN(0x805903f4,u8*,u8*)(PTR(status,0x18));
    if(holder && (*(u16*)(holder+0x2c)&0x10))FLOAT(move,0x30)=-1.5f;
}
static void controller(u8 *h,u32 paused){
    static u8 held[4],running[4];
    FN(0x80521198,void,u8*,u32)(h,paused);
    u8 *mgr=*(u8**)0x809bd70c;
    if(!mgr)return;
    u32 slot=((u32)h-(u32)mgr-4)/0xec;
    if(slot>=4)return;
    u8 *pad=PTR(h,4);
    int pressed=pad && (*(u16*)(pad+8)&1);
    if(HnsBrake && !HnsActiveExtra[1] && pad && Raceinfo && Raceinfo->raceState==2 && !paused && !h[0xe4] &&
       Racedata && Racedata->main.scenarios[0].settings.gamemode!=MODE_TIME_TRIAL &&
       Racedata->main.scenarios[0].settings.gamemode!=MODE_GHOST_RACE){
        static const u16 masks[]={0x700,0xc04,0x250,0x320};
        u32 type=FN(WORD(PTR(pad,0),0x10),u32,u8*)(pad);
        if(type<4 && (*(u16*)(h+0x2e)&masks[type])==masks[type])*(u16*)(h+0x2c)|=0x10;
    }
    if(!autoAccel || !pad || !Raceinfo || Raceinfo->raceState!=2 || h[0xe4] || !Racedata ||
        Racedata->main.scenarios[0].settings.gamemode==MODE_TIME_TRIAL ||
        Racedata->main.scenarios[0].settings.gamemode==MODE_GHOST_RACE)running[slot]=0;
    else if(!paused){
        if(pressed && !held[slot])running[slot]^=1;
        if(running[slot]){
            u16 *actions=(u16*)(h+0x2c),last=*(u16*)(h+0x44);
            *actions|=1;
            if((*actions&2) && (!(last&2) || (last&8)))*actions|=8;
        }
    }
    held[slot]=pressed;
}
extern u8 Showdown;
// RR FastMenus.cpp, Extra.cpp and Sound/MiscSound.cpp call sites.
static void sceneChange(void *manager,u32 delay,u32 color){
    FN(0x80635ac8,void,void*,u32,u32)(manager,fastMenus?0:delay,color);
}
static u8 menuVolume,raceVolume;
static u8 *const volumeKeys[]={&voiceVolume,&engineVolume,&menuVolume,&raceVolume};
static void music(u8 *player,float volume){
    u8 *audio=*(u8**)0x809c2898;
    if(audio && PTR(audio,0x5bc) && PTR(PTR(audio,0x5bc),0x34)==player){
        u8 *scene=FN(0x8051bed0,u8*,void)();
        if(scene)volume*=(10-(WORD(scene,0x28)==2?raceVolume:menuVolume))*.1f;
    }
    FN(0x800a35e0,void,u8*,float)(player,volume);
}
static void engine(void *actor,u32 sound,float pitch,float volume){
    FN(0x8070c564,void,void*,u32,float,float)(actor,sound,pitch,volume*(10-engineVolume)*.1f);
}
static void voice(void *sound,int frames,float volume){
    FN(0x8008f560,void,void*,int,float)(sound,frames,volume*(10-voiceVolume)*.1f);
}
typedef struct {u8 *value; u16 label,base; u8 count,invert;} Option;
#define TOGGLE(v,id,inv) {&v,id,22440,2,inv}
static const Option personal[][12]={
    [RACE]={TOGGLE(HnsBrake,22483,0),{&HnsInput,22511,22512,3,0},TOGGLE(HnsHeads,22515,0),
            {&HnsSpeed,22516,22517,4,0},TOGGLE(autoAccel,22474,0),{&halfRate,22478,22479,2,0},
            TOGGLE(disableBloom,22461,1),{&fov,22484,22485,3,0},{&HnsMiiColor,22488,22489,2,0},{&HnsShortTags,22521,22522,2,0}},
    [MENU]={TOGGLE(fastMenus,22462,0),{&HnsAlphabetical,22491,22492,2,0},TOGGLE(HnsRememberCups,22463,0),TOGGLE(bootOnline,22554,0)},
    [SOUND]={TOGGLE(HnsQuietFinish,22464,1)},
    [MISC]={{&reset,22418,22476,2,0} LOCAL_SETTINGS},
    [ONLINE]={TOGGLE(hideRandom,22467,1),TOGGLE(prediction,22468,1),TOGGLE(HnsHideTags,22469,1),TOGGLE(HnsPrivacy,22524,0),{&HnsSkinSharing,22562,22563,2,0} LOCAL_SETTINGS}
};
static void setRate(void){
    u8 *scene=FN(0x8051bed0,u8*,void)();
    if(scene)FN(0x8051af84,void,u8*,u32)(scene,halfRate);
}
static void applyPersonal(void){
    if(reset){
        startupLicense=HnsColor=HnsLanguage=0;
        for(int i=0;i<4;i++)*volumeKeys[i]=0;
        for(int cat=RACE;cat<=ONLINE;cat++)
            for(int j=0;j<12 && personal[cat][j].value;j++)*personal[cat][j].value=0;
    }
    setRate();
    _directWrite8((void*)0x802575df,disableBloom?0:3);
    *(volatile float*)0x80896830=fastMenus?0.0f:176.0f;
    *(volatile float*)0x80891b28=prediction?.1f:1.0f;
}
#include "hnspreferences.h"
#include "lobbychat.h"
typedef struct {
    u8 *page,*parent,*section,*random;
    u32 methods[25],click[5],back[5];
    u32 context,category,frames,slot;
    u8 *hidden[56],wasHidden[56];
    u32 hiddenCount;
    u8 rows[8][BUTTON_SIZE];
    u8 radio[6][0x298],draft[12];
    u32 offset;
    u8 scroll[4][0x5c8],text[4][0x474];
    u32 textAction[5];
    u8 (*keys)[BUTTON_SIZE];
    u8 shift,length,draftChat[CHAT_MAX+1];
    u16 line[CHAT_MAX+1];
    // LayoutUIControl stores floats at +4. The UTF-16 draft can end on a halfword.
    u8 inputLine[BUTTON_SIZE] __attribute__((aligned(4)));
} Settings;
_Static_assert(BUTTON_SIZE % 4 == 0, "button stride");
#define CHECK_UI_ALIGNMENT(field) _Static_assert(__builtin_offsetof(Settings, field) % 4 == 0, #field " must be word aligned")
CHECK_UI_ALIGNMENT(inputLine);
CHECK_UI_ALIGNMENT(rows);
CHECK_UI_ALIGNMENT(radio);
CHECK_UI_ALIGNMENT(scroll);
CHECK_UI_ALIGNMENT(text);
#undef CHECK_UI_ALIGNMENT
static Settings *current;
static u8 *getPage(Settings *s,u32 id){return PTR(s->section,8+4*id);}
static void setMessage(u8 *b,u32 id){
    FN(0x8063ddb4,void,u8*,u32,void*)(b,id,0);
}
// CheckActions (PAL 805f1064) tests the enabled HUD slots before scanning
// child touch boxes. The inaccessible flag alone only blocks navigation.
static void acceptInput(u8 *manip,int enabled){
    WORD(manip,0x70)=enabled?1:0;
    manip[0x75]=!enabled;
}
static void visible(u8 *b,int show){
    b[0x80]=!show;
    acceptInput(b+0x174,show);
}
static void optionsLayout(u8 *b,const char *folder,const char *ctr,const char *variant,u32 players,u32 flags,u32 lock){
    FN(0x805bd518,void,u8*,const char*,const char*,const char*,u32,u32,u32)
        (b,folder,"SettingsButton",variant,players,flags,lock);
}
static void load(u8 *page,u8 *b,u32 index,const char *name,const char *variant,u32 *click){
    FN(0x805bd3a8,void,u8*)(b);
    FN(0x8060246c,void,u8*,u32,u8*,u32)(page,index,b,0);
    FN(0x805bd518,void,u8*,const char*,const char*,const char*,u32,u32,u32)
        (b,"button",name,variant,1,0,0);
    WORD(b,0x240)=index;
    FN(0x805bdac8,void,u8*,u32*,u32)(b,click,0);
}
static void action(u32 *out,u8 *page,u32 off,void *target){
    out[0]=WORD(page,off); out[1]=(u32)page;
    out[2]=0; out[3]=~0u; out[4]=(u32)target;
}
static u32 contextList(Settings *s,const u8 **list){
    if(s->context==OPTIONS){*list=offline;return sizeof offline;}
    if(s->context==VOTE){*list=voting;return sizeof voting;}
    *list=online;return sizeof online;
}
static void chooseRadio(void *holder,u8 *radio,u32 hud,u32 value){
    Settings *s=current;
    u32 i=WORD(radio,0x20c);
    if(s && s->category!=PREVIEW && s->category && i<12 && value<WORD(radio,0x200))
        s->draft[i]=value;
}
static const void *const callbacks[]={0,0,chooseRadio};
static const void *const radioClick=callbacks;
static void volumeText(u8 *p,u8 *text,u32 value){
    u32 category=current?current->category:HOME;
    if(category==MENU && text>=current->text[1] && text<current->text[1]+0x474 && value<5)setMessage(text,22549+value);
    else if(category==MENU && value<12)setMessage(text,22530+value);
    else if(category==MISC && value<6)setMessage(text,22542+value);
    else if(value<=10)setMessage(text,22500+value);
}
#include "chatkeys.h"
static void panel(Settings *s){
    int editing=s->category==CHAT;
    u32 cat=editing?HOME:s->category;
    if(s->keys){
        for(int i=0;i<CHAT_KEYS;i++)visible(s->keys[i],editing);
        s->inputLine[0x80]=!editing;
    }
    int preview=cat==PREVIEW,room=cat>=FROOM;
    // Lock the whole page, including pointer hit boxes, while showing the rules.
    s->page[0x6c+0xc]=preview;
    const u8 *list;
    u32 count=editing?0:contextList(s,&list);
    for(u32 i=0;i<8;i++){
        u8 *b=s->rows[i];
        int active=cat==HOME?i<count:!preview && (i==5 || ((room || cat==RACE) && i==(s->offset?6:7)));
        visible(b,active);
        if(active)setMessage(b,i<5?LABEL+list[i]:i==5?22448:i==6?22458:22449);
    }
    for(u32 i=0;i<6;i++){
        u8 *r=s->radio[i];
        u32 j=i+s->offset;
        const Option *o=room?0:&personal[cat][j];
        int display=room?j<sizeof(choices):cat && o && o->count;
        r[0x80]=!display;
        if(!display){
            acceptInput(r+0x210,0);
            continue;
        }
        u32 n=room?choices[j]:o->count;
        u32 base=room?(j==2?22442:j==3?22445:j==8?22558:22440):o->base;
        WORD(r,0x200)=n;
        WORD(r,0x204)=WORD(r,0x208)=s->draft[j];
        WORD(r,0x20c)=j;
        setMessage(r,room?(j<8?22450+j:22555+j-8):o->label);
        for(u32 k=0;k<4;k++){
            u8 *b=PTR(r,0x294)+0x17c*k;
            b[0x80]=k>=n;
            if(k<n)setMessage(b,base+k);
        }
        FN(0x80605f24,void,u8*)(r);
        acceptInput(r+0x210,!preview);
    }
    static const u16 volumeLabels[]={22465,22466,22481,22482};
    for(u32 i=0;i<4;i++){
        u8 *scroll=s->scroll[i];
        int single=(i==0 && (cat==MENU || cat==MISC)) || (i==1 && cat==MENU);
        scroll[0x80]=s->text[i][0x80]=cat!=SOUND && !single;
        if(single){
            setMessage(scroll,i?22548:cat==MENU?22525:22526);
            FN(0x8063f0c0,void,u8*,u32,u32)(scroll,i?5:cat==MENU?12:6,i?startupLicense:cat==MENU?HnsColor:HnsLanguage);
            FN(0x8063f16c,void,u8*)(scroll);
        }
        if(cat==SOUND){
            setMessage(scroll,volumeLabels[i]);
            FN(0x8063f0c0,void,u8*,u32,u32)(scroll,11,10-*volumeKeys[i]);
            FN(0x8063f16c,void,u8*)(scroll);
        }
        acceptInput(scroll+0x218,single || cat==SOUND);
    }
    u8 *back=s->page+0xb00;
    u32 title=preview?(s->offset?22475:22421):s->offset?(cat==RACE?22494:22459):LABEL+cat;
    if(!cat && saveFailed)title=22495;
    FN(0x807e987c,void,u8*,u32,void*)(s->page+0x290,title,0);
    back[0x80]=preview;
    WORD(back,0x174+0x70)=preview?0:1;
    if(s->keys)s->page[0x290+0x80]=editing;
    if(editing){
        s->length=s->shift=s->draftChat[0]=0;
        chatLabels(s);
        chatTitle(s);
        HnsChatInput[2]=0;
        HnsChatInput[1]=(u32)s->page;
        HnsChatInput[0]=0x484e5343;
        FN(0x805bdaf0,void,u8*,u32)(s->keys[10],0);
        return;
    }
    if(cat && !preview)FN(0x80605d74,void,u8*,u32)(s->radio[0],0);
    else FN(0x805bdaf0,void,u8*,u32)(preview?back:s->rows[0],0);
}
static void show(Settings *s,u32 category){
    s->category=category;
    s->offset=0;
    if(category==CHAT){panel(s);return;}
    if(category>=FROOM){
        for(u32 i=0;i<sizeof(choices);i++){
            u32 v=category==PREVIEW?(i>=8?HnsActiveExtra[i-8]:i==7?Showdown:*(volatile u8*)(0x800002b1+i)):HnsRules[i+1];
            s->draft[i]=roomValue(i,v<choices[i]?v:0);
        }
    }else if(category){
        for(u32 i=0;i<12 && personal[category][i].count;i++){
            const Option *o=&personal[category][i];
            s->draft[i]=*o->value^o->invert;
        }
    }
    panel(s);
}
static void closePanel(Settings *s){
    if(WORD(s->page,8)==4 && !s->page[0xc])
        FN(0x8060247c,void,u8*)(s->page);
}
static void savePanel(Settings *s){
    if(s->category==PREVIEW || (s->category==FROOM && s->context==VOTE))return;
    u8 priorSharing=HnsSkinSharing;
#ifdef HNS_WII_TRANSFER
    u8 priorLocal=HnsMyStuff;
#endif
    u32 cat=s->category;
    u32 selected=WORD(s->scroll[0],0x204);
    if(cat==MENU && selected<12)HnsColor=selected;
    if(cat==MENU && WORD(s->scroll[1],0x204)<5)startupLicense=WORD(s->scroll[1],0x204);
    if(cat==MISC && selected<6)HnsLanguage=selected;
    if(cat==SOUND){
        for(u32 i=0;i<4;i++){
            u32 value=WORD(s->scroll[i],0x204);
            if(value<=10)*volumeKeys[i]=10-value;
        }
    }
    if(cat==FROOM){
        for(u32 j=0;j<sizeof(choices);j++)HnsRules[j+1]=roomValue(j,s->draft[j]);
    }else{
        for(u32 j=0;j<12 && personal[cat][j].count;j++){
            const Option *o=&personal[cat][j];
            *o->value=s->draft[j]^o->invert;
        }
        applyPersonal();
    }
    if(cat==ONLINE || priorSharing!=HnsSkinSharing)sharingConfigured=1;
    if(priorSharing!=HnsSkinSharing
#ifdef HNS_WII_TRANSFER
       || priorLocal!=HnsMyStuff
#endif
    )syncSettingChanged();
    storePreferences();
}
static void backPress(u8 *p,u32 hud){
    Settings *s=current;
    if(p!=s->page || WORD(p,8)!=4)return;
    if(s->category==CHAT || s->category==HOME || s->category==PREVIEW){closePanel(s);return;}
    savePanel(s);
    show(s,HOME);
}
static void settingsClick(u8 *p,u8 *b,u32 hud){
    Settings *s=current;
    u32 i=WORD(b,0x240),cat=s->category;
    if(p!=s->page || WORD(p,8)!=4 || (i!=8 && b[0x1e9]))return;
    if(i==8){backPress(p,hud);return;}
    if(cat==CHAT){chatClick(s,i-20);return;}
    if(cat==PREVIEW)return;
    FN(0x805be130,void,u8*,u32,s32)(b,0,-1);
    if(!cat){
        const u8 *list;
        if(i<contextList(s,&list))show(s,list[i]);
    }else if(i==5){
        savePanel(s);
        show(s,HOME);
    }else if((cat==FROOM || cat==RACE) && (i==6 || i==7)){
        s->offset=i==7?6:0;
        panel(s);
    }
}
static void hide(Settings *s,u8 *control){
    if(!control || s->hiddenCount>=56)return;
    u32 n=s->hiddenCount++;
    s->hidden[n]=control;
    s->wasHidden[n]=control[0x80];
    control[0x80]=1;
}
static void hideGroup(Settings *s,u8 *p){
    if(!p || !PTR(p,0x24))return;
    for(u32 i=0;i<WORD(p,0x34) && i<32;i++)hide(s,PTR(PTR(p,0x24),4*i));
}
static void activate(u8 *page){
    Settings *s=current;
    s->hiddenCount=s->frames=0;
    hideGroup(s,s->parent);
    if(s->context==FRIENDS)hideGroup(s,getPage(s,0x95));
    if(s->context==LOBBY){
        hideGroup(s,getPage(s,0x9c));
        hideGroup(s,getPage(s,0x95));
        u8 *waiting=getPage(s,0x9b);
        if(waiting)hide(s,waiting+0x54);
    }
    show(s,s->category);
}
static void deactivate(u8 *page){
    HnsChatInput[0]=0;
    Settings *s=current;
    for(u32 i=0;i<s->hiddenCount;i++)s->hidden[i][0x80]=s->wasHidden[i];
    if(s->category==PREVIEW)page[0x6c+0xc]=0;
    if(s->context==VOTE && s->random)visible(s->random,!hideRandom);
    s->hiddenCount=0;
    s->parent=0;
}
// Mirror FriendRoom::AfterControlUpdate PAL 805d852c..805d8564.
// A guest loses the room when aid 0 vanishes or the host migrates.
// The manager ending flag alone is too late: it is set on dialog return.
static int roomClosing(Settings *s){
    u8 *p=s->parent,*mgr=getPage(s,0x9c);
    if(!mgr || mgr[0x2a40])return 1;
    if(!p)return 0;
    if(p[0xc] || p[0xdc0])return 1;
    if(WORD(p,0xdb4)!=1)return 0;
    u8 *net=chatNet();
    return !net || !(WORD(net,0x48)&1) || net[0x5a]!=0;
}
static void dismissRoomPanel(Settings *s){
    if(s->category==CHAT){
        HnsChatInput[0]=HnsChatInput[1]=HnsChatInput[2]=0;
        s->length=s->draftChat[0]=0;
    }
    closePanel(s);
}
static void update(u8 *page){
    Settings *s=current;
    for(u32 i=0;i<s->hiddenCount;i++)s->hidden[i][0x80]=1;
    if(s->context==VOTE){
        u8 *mgr=getPage(s,0x90);
        if(s->category==PREVIEW){
            page[0x6c+0xc]=1;
            if(s->frames==120){s->offset=6;panel(s);}
            // Radio controls can animate a selection before calling chooseRadio.
            for(u32 i=0;i<6 && i+s->offset<sizeof(choices);i++){
                u8 *r=s->radio[i];
                u32 v=s->draft[i+s->offset];
                if(WORD(r,0x204)!=v || WORD(r,0x208)!=v){
                    WORD(r,0x204)=WORD(r,0x208)=v;
                    FN(0x80605f24,void,u8*)(r);
                }
                acceptInput(r+0x210,0);
            }
        }
        if(!mgr || FLOAT(mgr,0x6c)<=0 || (s->category==PREVIEW && ++s->frames>=240))closePanel(s);
    }else if(s->context==LOBBY){
        if(roomClosing(s))dismissRoomPanel(s);
        else if(s->category==CHAT && WORD(page,8)==4){
            u32 count=HnsChatInput[2];
            HnsChatInput[2]=0;
            for(u32 i=0;i<count && i<32;i++)chatKey(s,HnsChatInput[3+i]);
        }
    }
}
static void initPanel(u8 *p){
    Settings *s=current;
    u8 *mgr=p+0x6c;
    WORD(p,0xd64)=~0u;
    FN(WORD(PTR(mgr,0),0x10),void,u8*,u32,u32)(mgr,1,0);
    FN(0x80602474,void,u8*,u8*)(p,mgr);
    FN(0x805f0db4,void,u8*,u32)(mgr,1);
    action(s->click,p,0x44,settingsClick);
    action(s->back,p,0x58,backPress);
    FN(0x805f0d84,void,u8*,u32,u32*,u32,u32)(mgr,1,s->back,0,0);
    s->keys=0;
    if(s->context==LOBBY || s->context==FRIENDS)
        s->keys=FN(0x80229dcc,void*,u32)(CHAT_KEYS*BUTTON_SIZE);
    FN(0x8060245c,void,u8*,u32)(p,s->keys?21+CHAT_KEYS:20);
    if(s->keys){
        load(p,s->inputLine,20+CHAT_KEYS,"ChatDraft","Page0",s->click);
        visible(s->inputLine,0);
    }
    if(s->keys)for(int i=0;i<CHAT_KEYS;i++){
        char name[]="Chat00";
        name[4]+=i/10;name[5]+=i%10;
        load(p,s->keys[i],20+i,name,"Page0",s->click);
        visible(s->keys[i],0);
    }
    static const char *const variants[]={"Page0","Page1","Page2","Page3","Page4","SAVE","LEFT","RIGHT"};
    for(u32 i=0;i<8;i++)load(p,s->rows[i],i,i<5?"SettingsPageSelect":"Settings",variants[i],s->click);
    for(u32 i=0;i<6;i++){
        char variant[]="Row0",option[4][12];
        const char *names[5]={0};
        variant[3]+=i;
        for(int j=0;j<4;j++){
            const char *pattern="Row0Option0";
            for(int k=0;k<12;k++)option[j][k]=pattern[k];
            option[j][3]+=i;
            option[j][10]+=j;
            names[j]=option[j];
        }
        u8 *r=s->radio[i];
        FN(0x80605724,void,u8*)(r);
        FN(0x8060246c,void,u8*,u32,u8*,u32)(p,10+i,r,0);
        FN(0x8060594c,void,u8*,u32,u32,const char*,const char*,const char*,const char*,const char**,u32,u32,u32)
            (r,4,0,"control","RadioBase",variant,"RadioOption",names,1,0,0);
        WORD(r,0x1f0)=(u32)&radioClick;
        WORD(r,0x20c)=i;
        r[0x80]=1;
        acceptInput(r+0x210,0);
    }
    action(s->textAction,p,0x44,volumeText);
    for(u32 i=0;i<4;i++){
        char variant[]="UpDown0";
        variant[6]+=i;
        u8 *scroll=s->scroll[i],*text=s->text[i];
        FN(0x8063e960,void,u8*)(scroll);
        FN(0x806405d0,void,u8*)(text);
        FN(0x8060246c,void,u8*,u32,u8*,u32)(p,16+i,scroll,0);
        // UpDownDisplayedText is the secondary base at +0x174.
        FN(0x8063ebdc,void,u8*,u32,u32,const char*,const char*,const char*,const char*,const char*,const char*,const char*,u8*,u32,u32,u32,u32,u32)
            (scroll,11,0,"control","UpDownBase",variant,"UpDownR","Right","UpDownL","Left",text+0x174,1,0,0,1,1);
        WORD(scroll,0x20c)=i;
        FN(0x806406b0,void,u8*,const char*,const char*,const char*,const char*,const char*)
            (text,"control","UpDownValue","Value","UpDownText","Text");
        FN(0x806407d4,void,u8*,u32*)(text,s->textAction);
        scroll[0x80]=text[0x80]=1;
        acceptInput(scroll+0x218,0);
    }
    // Reuse the Options constructor's CtrlMenuBackButton and title.
    u8 *back=p+0xb00;
    FN(0x8060246c,void,u8*,u32,u8*,u32)(p,8,back,0);
    FN(0x805bd518,void,u8*,const char*,const char*,const char*,u32,u32,u32)
        (back,"button","Back","ButtonBack",1,0,1);
    WORD(back,0x240)=8;
    FN(0x805bdac8,void,u8*,u32*,u32)(back,s->click,0);
    FN(0x8060246c,void,u8*,u32,u8*,u32)(p,9,p+0x290,0);
    FN(0x807e947c,void,u8*,u32)(p+0x290,s->context==OPTIONS);
    FN(0x805bdaf0,void,u8*,u32)(s->rows[0],0);
}
static void openPanel(u8 *parent,u32 category){
    Settings *s=current;
    u8 *mgr=*(u8**)0x809c1e38;
    if(!s || !mgr || PTR(mgr,0)!=s->section || s->parent || WORD(parent,8)!=4 ||
       WORD(s->section,0x37c)>=10 || getPage(s,s->slot)!=s->page)return;
    s->parent=parent;
    s->context=WORD(parent,4);
    s->category=category;
    FN(0x806025b0,void,u8*,u32,u32)(parent,s->slot,0);
}
static void openSettings(u8 *p,u8 *b,u32 hud){openPanel(p,HOME);}
static void entry(u8 *p,u32 index,u32 context){
    u8 *button=FN(0x80229dcc,u8*,u32)(BUTTON_SIZE+20);
    u32 *handler=(u32*)(button+BUTTON_SIZE);
    action(handler,p,0x44,openSettings);
    load(p,button,index,context==OPTIONS?"SettingsButton":context==VOTE?"HnsVoteSettings":"Settings1P",
        context==OPTIONS?"Settings":"Settings1P",handler);
    setMessage(button,LABEL);
    if(context==OPTIONS)FN(0x805bdaf0,void,u8*,u32)(button,0);
}
static void optionsReady(u8 *first,u32 hud){
    entry(first-0x404,5,OPTIONS);
}
#include "chatroom.h"
#include "skinlabel.h"
static void roomReady(u8 *first,u32 hud){
    u8 *p=first-0x2e0;
    chatClear();
    entry(p,5,LOBBY);
    addSkinLabel(p,7);
    {
        u8 *b=FN(0x80229dcc,u8*,u32)(BUTTON_SIZE+20);
        u32 *handler=(u32*)(b+BUTTON_SIZE);
        action(handler,p,0x44,openChat);
        load(p,b,6,"ChatOpen","Page0",handler);
        setMessage(b,22601);
        visible(b,1);
    }
    FN(0x805bdaf0,void,u8*,u32)(first,hud);
}
static void friendsReady(u8 *roster,u32 hud){
    u8 *p=roster-0x230;
    if(WORD(p,4)==FRIENDS && WORD(p,0x34)==8){entry(p,6,FRIENDS);addSkinLabel(p,7);}
    FN(0x805bdaf0,void,u8*,u32)(roster,hud);
}
static u8 *randomButton;
void HnsVotingButton(u8 *vr,u8 *random){
    randomButton=random;
    visible(random,!hideRandom);
    entry(vr,17,VOTE);
    addSkinLabel(vr,18);
}
static void votingUpdate(u8 *vr){
    FN(0x8064aac4,void,u8*)(vr);
    if(!current || current->parent || WORD(vr,8)!=4 || vr[0xc])return;
    if(previewPending && getPage(current,VOTE)==vr){
        previewPending=0;
        openPanel(vr,PREVIEW);
    }
}
static void roomActivate(u8 *p){
    chatClear();chat.active=1;chatPeers();
    previewPending=1;
    FN(0x805d8444,void,u8*)(p);
}
static void drawCaption(u8 *caption,u32 layer){
    u8 *mgr=*(u8**)0x809c1e38;
    u8 *section=mgr?PTR(mgr,0):0;
    u8 *friends=section?PTR(section,8+4*FRIENDS):0;
    if(HnsPrivacy && friends && WORD(friends,8)>=2 && WORD(friends,8)<=5)return;
    FN(WORD(PTR(caption,0),60),void,u8*,u32)(caption,layer);
}
static void installCaption(u8 *globe){
    u8 *caption=globe+0x1c8;
    u32 *old=(u32*)PTR(caption,0);
    if(!old || old[5]==(u32)drawCaption)return;
    u32 *table=FN(0x80229dcc,u32*,u32)(64);
    if(!table)return;
    for(u32 i=0;i<15;i++)table[i]=old[i];
    table[15]=old[5];
    table[5]=(u32)drawCaption;
    PTR(caption,0)=(u8*)table;
}
// Let the game bind the controller normally. Only auto-select on first entry.
static void startupUpdate(u8 *p){
    if(startupChecked || WORD(p,8)!=4)return;
    startupChecked=1;
    if(p[0xc] || !startupLicense || startupLicense>4)return;
    u8 *save=*(u8**)0x809bd748;
    u32 index=startupLicense-1;
    u8 *button=p+0x468+index*BUTTON_SIZE;
    if(!save || !PTR(save,0x14) || WORD(button,0x240)!=startupLicense ||
       !FN(0x80544d10,int,u8*,u32)(save,index))return;
    u8 *id=save+0x38+index*0x93f0+0x16;
    if(!(id[0]|id[1]|id[2]|id[3]))return;
    FN(0x805eb7a0,void,u8*,u8*,u32)(p,button,0);
}
// Run the normal 1P WFC entry once. Back and disconnect must never reconnect.
static void bootMenuUpdate(u8 *p){
    if(bootHandled || WORD(p,8)!=4)return;
    bootHandled=1;
    if(!bootOnline || p[0xc])return;
    u8 *wifi=PTR(p,0xca4);
    if(wifi && WORD(wifi,0x240)==4 && !wifi[0x80] && !wifi[0x1e9])
        FN(0x8085110c,void,u8*,u8*,u32)(p,wifi,0);
}
void HnsInitWithSettings(u8 *p,u32 id,u8 *section){
    // Load before constructing any interactive HNS controls, including Randomize.
    if(id==0x65 || id==0x5d || id==OPTIONS || id==FRIENDS || id==LOBBY || id==VOTE)loadPreferences();
    FN(0x80601a60,void,u8*,u32)(p,id);
    if(id==0x95)installCaption(p);
    if(id!=OPTIONS && id!=FRIENDS && id!=LOBBY && id!=VOTE)return;
    if(id==VOTE && WORD(section,0)!=0x60)return;
    // Use a slot unused by this section. Section destruction owns the page.
    u32 slot=id==OPTIONS?0x6b:OPTIONS;
    if(PTR(section,8+slot*4))return;
    current=FN(0x80229dcc,Settings*,u32)(sizeof(Settings));
    Settings *s=current;
    if(!s)return;
    s->section=section;
    s->slot=slot;
    s->parent=0;
    s->random=id==VOTE?randomButton:0;
    s->context=id;
    s->category=s->hiddenCount=0;
    s->page=FN(0x80623390,u8*,u32)(OPTIONS);
    if(!s->page){current=0;return;}
    u32 *methods=(u32*)PTR(s->page,0);
    for(u32 i=0;i<25;i++)s->methods[i]=methods[i];
    s->methods[0x28/4]=(u32)initPanel;
    s->methods[0x30/4]=(u32)activate;
    s->methods[0x34/4]=(u32)deactivate;
    s->methods[0x48/4]=(u32)update;
    PTR(s->page,0)=(u8*)s->methods;
    PTR(section,8+slot*4)=s->page;
    FN(0x80601a60,void,u8*,u32)(s->page,slot);
}
extern void HnsPageInit(void);
void ApplySettings(void){
    _directWriteBranch((void*)0x80622d38,HnsPageInit,true);
    _directWriteBranch((void*)0x805fd7bc,optionsLayout,true);
    _directWriteBranch((void*)0x805fd80c,optionsLayout,true);
    _directWriteBranch((void*)0x805fd858,optionsLayout,true);
    extern void HnsTagColor(void);
    _directWriteBranch((void*)0x807f042c,HnsTagColor,true);
    _directWriteBranch((void*)0x80579910,speedUpdate,true);
    _directWriteBranch((void*)0x805a20d4,camera,true);
    _directWriteBranch((void*)0x80521784,controller,true);
    _directWrite32((void*)0x805fd750,0x38800006);
    _directWriteBranch((void*)0x805fd8c8,optionsReady,true);
    _directWrite32((void*)0x805d825c,0x38800008);
    _directWriteBranch((void*)0x805daaa8,chatBmg,true);
    _directWriteBranch((void*)0x805e4df4,chatBubble,true);
    _directWrite32((void*)0x808b8fd8+0x34,(u32)roomExit);
    _directWrite32((void*)0x808b8fd8+0x4c,(u32)roomUpdate);
    _directWriteBranch((void*)0x8065b15c,chatExport,true);
    _directWriteBranch((void*)0x8065add8,chatImport,true);
    _directWriteBranch((void*)0x8065b22c,chatImport,true);
    _directWriteBranch((void*)0x805d8408,roomReady,true);
    _directWrite32((void*)0x8064cb00,0x38800008);
    _directWriteBranch((void*)0x8064ceec,friendsReady,true);
    _directWrite32((void*)0x808da0ec,(u32)bootMenuUpdate);
    _directWrite32((void*)0x808b9898,(u32)startupUpdate);
    extern void InstallRaceDisplays(void);
    InstallRaceDisplays();
    extern void InstallAppearance(void);
    InstallAppearance();
    _directWriteBranch((void*)0x80602510,sceneChange,true);
    _directWriteBranch((void*)0x8070f438,music,true);
    _directWriteBranch((void*)0x806fb2d4,engine,true);
    _directWriteBranch((void*)0x8086587c,voice,true);
    _directWriteBranch((void*)0x80868bcc,voice,true);
    _directWrite32((void*)0x808b8fd8+0x30,(u32)roomActivate);
    _directWrite32((void*)0x808bfd0c+0x4c,(u32)votingUpdate);
}
#endif
