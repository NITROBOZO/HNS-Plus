#if defined(HNS_CUPS) && defined(REGION_P)
#include "common.h"
#include "cupcatalog.h"
#include "racedata.h"
#include "hnsrandom.h"

// PAL StaticR. The course controls keep their normal 0..31 button IDs.
// A different page changes the label and the vote, never the UI array index.
#define FN(a,r,...) ((r(*)(__VA_ARGS__))(a))
static u32 column,localId,winner;
static u16 peer[12];
u32 HnsVoteMsg,HnsWinMsg;
extern int snprintf(char *,u32,const char *,...);

#include "dvd.h"
// These are scene-local objects, rebuilt when the page is constructed.
static u8 *cupGrid,*pair;
static u32 lastRow;
static u8 *rrUI;

// Mount the player's existing Retro Rewind 4.2.6 UI as a read-only dependency.
// The portable HNS archive has no dependency on this path or any RR files.
static void openTheme(void) {
    rrUI=0;
    const char *path="/hns/rr426.szs";
    if(FN(0x8015df4c,s32,const char*)(path)<0)return;
    DVDHandle file;
    if(!FN(0x8015e2bc,int,const char*,DVDHandle*)(path,&file))return;
    u8 *compressed=0;
    if(file.length==549393)compressed=FN(0x80229df0,u8*,u32)(549440+32);
    if(compressed){
        u32 *input=(u32*)(((u32)compressed+31)&~31u);
        s32 read=FN(0x8015e834,s32,DVDHandle*,void*,u32,u32,u32)(&file,input,549408,0,2);
        if(read>=549393 && input[0]==0x59617a30 && input[1]==1446560){
            u8 *buf=FN(0x80229df0,u8*,u32)(1446560+32);
            if(buf){
                u32 *raw=(u32*)(((u32)buf+31)&~31u);
                FN(0x80218c2c,void,void*,void*)(input,raw);
                if(raw[0]==0x55aa382d && raw[1]==32)rrUI=(u8*)raw;
            }
        }
        FN(0x80229ee0,void,void*)(compressed);
    }
    FN(0x8015e568,void,DVDHandle*)(&file);
}
static void *themeIcon(u32 cup) {
    if(!rrUI || cup<4 || cup>=4+sizeof(trophyIds))return 0;
    u32 icon=themeIds[cup-4];
    if(!icon)return 0;
    // Only the installed version with this texture table is supported.
    u32 *tpl=(u32*)(rrUI+385152+(icon-5)*8256);
    return tpl[0]==0x20af30 && tpl[1]==1 ? tpl:0;
}

// Native arrow positions are measured for Pulsar's interleaved layout.
// HNS uses two rows. Explicitly connect each row's two edges to the
// sheet buttons and restore the row when leaving an arrow.
static u32 distance(u8 *from,u8 *to,u32 dir) {
    const u32 far=0xffffffffu;
    if(cupGrid && pair && (dir==4 || dir==8)){
        u8 *left=pair+0x464,*right=pair+0x21c;
        u8 *first=cupGrid+0x9ac;
        if(from==left || from==right){
            if((from==left)==(dir==8))return far;
            return to==first+(lastRow+(from==left?0:3))*0x254 ? 0:far;
        }
        for(u32 i=0;i<8;i++){
            if(from!=first+i*0x254)continue;
            u8 *dest;
            if(dir==8 && (i&3)==0)dest=left;
            else if(dir==4 && (i&3)==3)dest=right;
            else dest=dir==4?from+0x254:from-0x254;
            if(to!=dest)return far;
            lastRow=i&4;
            return 0;
        }
    }
    return FN(0x805f0e18,u32,void*,void*,u32)(from,to,dir);
}
static void installNavigation(u8 *mgr,u32 type) {
    FN(0x805f0db4,void,void*,u32)(mgr,1);
    if(pair && mgr==cupGrid+0x430){
        // The arrow controls carry Retro Rewind's native positions in their
        // brctr (right at 248, left at -162/-130). Match RR by leaving them
        // untouched instead of re-measuring the grid.
        *(void**)(mgr+0x220)=distance;
        FN(0x80636264,void,void*,u32,u32)(pair,1,1);
    }
}


// Keep native button IDs and course IDs in the menu. A column contains
// two cups. Custom pairs are numbered down, then across, after the Wii grid.
static u32 cupAt(u32 index) {
    // The main grid contains the Wii cups and four console groups.
    u32 columns=10;
    u32 x=2*((column+(index&3))%columns)+(index>>2);
    if(x<8) {
        // Native cups use row order. Additional cups use column order.
        static const u8 order[8]={0,2,1,3,4,5,6,7};
        return order[x];
    }
    return x;
}
static u32 mapped(u32 button) {
    if(button>=32)return button;
    u32 i=courseIndex[button];
    u32 cup=cupAt(i/4);
    if(cup==255)return 255;
#ifdef HNS_SETTINGS
    extern u8 HnsAlphabetical;
    if(HnsAlphabetical){
        // Keep console trophies together. Each group uses its visible row order.
        static const u8 order[]={0,2,1,3};
        u32 pos=cup<4?cup:((cup&~3u)+order[cup&3]);
        return alphabeticalIds[pos*4+i%4];
    }
#endif
    if(cup<4)return nativeOrder[cup*4+i%4];
    u32 entry=(cup-4)*4+i%4;
    return gridIds[entry];
}
static u32 valid(u32 id,u32 slot) {
    return id && id<sizeof(courseSlots) && courseSlots[id]==slot && slot<42 ? id : 0;
}
// Native courses have temporary catalog IDs above the custom IDs. These
// travel in the same vote field and are converted back to course slots.
static u32 randomSlot(u32 id) {
    return id>=HNS_NATIVE_BASE ? id-HNS_NATIVE_BASE : courseSlots[id];
}
static u32 validRandom(u32 id) {
    for(u32 i=0;i<sizeof(randomIds);i++)if(randomIds[i]==id)return id;
    return 0;
}
static u32 randomTrack(void) {
    return randomIds[hnsDraw(sizeof(randomIds))];
}
static u32 message(u32 id,u32 slot) {
    if(id>=HNS_NATIVE_BASE) {
        slot=randomSlot(id);
        id=0;
    }
    return id ? 20000+id : (slot<32?9300:9368)+slot;
}
static u32 cupName(u32 index) {
    // The game supplies an empty message at ID 1.
    return 1;
}
// The menu tile keeps a native button ID. Swap all three icon panes, including
// the two highlights, so that hovering never reveals the previous cup.
static void renderIcon(u8 *tile,u32 index) {
    u32 cup=cupAt(index);
    tile[0x80]=cup==255;
    if(cup==255)return;
    const char *panes[]={"icon","icon_light_01","icon_light_02"};
    void *texture=themeIcon(cup);
    if(!texture && cup>=4 && cup<4+sizeof(trophyIds)) {
        char file[24];
        snprintf(file,sizeof(file),"hns%u.tpl",(u32)trophyIds[cup-4]);
        void *resources=*(void**)(tile+0xcc);
        if(resources)texture=FN(0x800841b0,void*,void*,u32,const char*,void*)
            (resources,0x74696d67,file,0);
    }
    const char *native=texture?0:FN(0x80860b54,const char*,u32)(cup&7);
    for(u32 i=0;i<3;i++) {
        if(!texture){
            FN(0x8063e0f0,void,void*,const char*,const char*)(tile,panes[i],native);
            continue;
        }
        u8 *pane=FN(0x805e8368,u8*,void*,const char*)(tile+0xa8,panes[i]);
        if(!pane)continue;
        void *material=*(void**)(pane+0x28);
        if(!material)continue;
        void *map=FN(0x800809a0,void*,void*)(material);
        if(map)FN(0x80082550,void,void*,void*,u32)(map,texture,0);
    }
}

// CourseSelect owns a separate array of layout controls, not PushButtons.
// Retain the game's selection animation and relative positioning.
static void courseIcons(u8 *group) {
    FN(0x807e45c0,void,u8*)(group);
    for(u32 i=0;i<8;i++){
        u8 *tile=group+0x174+i*0x18c;
        FN(0x8063dfc8,void,u8*)(tile);
        renderIcon(tile,i);
    }
}
static void initIcon(u8 *tile,const char *pane,const char *source) {
    u32 index=*(u32*)(tile+0x240);
    if(index<8){
        // Initial control construction runs before the custom page exists.
        // Refresh each label and icon after its logical position is known.
        renderIcon(tile,index);
    }
    else FN(0x8063e0f0,void,void*,const char*,const char*)(tile,pane,source);
}

typedef struct {
    const void **methods;
    u8 *screen;
    s32 step;
    u32 lastFrame;
} ArrowAction;
static void refreshGrid(u8 *screen) {
    for(u32 i=0;i<8;i++){
        u8 *tile=screen+0x838+i*0x254;

        FN(0x8063ddb4,void,void*,u32,void*)(tile,cupName(i),0);
        renderIcon(tile,i);
    }
    u32 active=*(u32*)(screen+0x1b00);
    if(active<8)FN(0x807e5ff0,void,void*,u32)(screen+0x1c90,active);
}
static void scroll(ArrowAction *action,void *control,u32 hud) {
    u8 *screen=action->screen;
    u32 frame=*(u32*)(screen+0x20);
    if(frame-action->lastFrame<7)return;
    action->lastFrame=frame;
    u32 columns=10;
    column=(column+columns+action->step)%columns;
    refreshGrid(screen);
}
// Pulsar disables CupSelect's movie activation callback.
static void noMovies(u8 *screen,u32 arg) {
    (void)screen;
    (void)arg;
}
static void afterCupUpdate(u8 *screen) {
#ifdef HNS_SETTINGS
    extern void HnsSkinChoice(void);
    if(*(u32*)(screen+8)==4)HnsSkinChoice();
#endif
    FN(0x808414b8,void,void*)(screen);
}
static const void *actionMethods[]={0,0,scroll};
static void initCupPage(u8 *screen) {
    lastRow=0;
#ifdef HNS_SETTINGS
    extern u8 HnsRememberCups;
    if(!HnsRememberCups)
#endif
        column=0;
    cupGrid=screen;
    pair=0;
    openTheme();
    ++*(u32*)(screen+0x3d8);
    FN(0x80836b9c,void,void*)(screen);
}
static u8 *makeSheet(u8 *screen,const void **methods) {
    u8 *sheet=FN(0x80229dcc,u8*,u32)(0x538+2*sizeof(ArrowAction));
    if(!sheet)return 0;
    FN(0x80635ec4,void,void*)(sheet);
    u32 order=(*(u32*)(screen+0x654))++;
    FN(0x8060246c,void,void*,u32,void*,u32)(screen,order,sheet,0);
    ArrowAction *actions=(ArrowAction*)(sheet+0x538);
    for(u32 i=0;i<2;i++){
        actions[i].methods=methods;
        actions[i].screen=screen;
        actions[i].step=i?-1:1;
        actions[i].lastFrame=(u32)-8;
        *(ArrowAction**)(sheet+0x98+i*4)=actions+i;
    }
    bool arena=methods!=actionMethods;
    FN(0x80636120,void,void*,const char*,const char*,const char*,const char*,const char*,u32,u32,u32)
        (sheet,"button","HnsCupR",arena?"HnsArenaR":"HnsCupR",
         "HnsCupL",arena?"HnsArenaL":"HnsCupL",1,0,0);
    return sheet;
}
static void *createCupControl(u8 *screen,u32 index) {
    if(index+1!=*(u32*)(screen+0x3d8))
        return FN(0x80841008,void*,void*,u32)(screen,index);
    return pair=makeSheet(screen,actionMethods);
}
static u32 gridLabel(u32 button,u32 base) {
    u32 id=mapped(button);
    if(id==255)return 22100;
    if(id>=64)return base+id-63;
    return id>=32 ? 22100+id : 9300+id;
}
static u32 preview(u32 button) {return gridLabel(button,21000);}
static u32 courseLabel(u32 button) {return gridLabel(button,20000);}
static int selectable(u8 *button){
    u32 id=*(u32*)(button+0x240);
    return id>=32 || mapped(id)!=255;
}
#ifdef HNS_SOLO
#include "racedata.h"
static void soloDrive(u8 *screen,u8 *button,u32 code) {
    if(!button || screen[0x42c] || *(u32*)(screen+8)!=4 || !code)return;
    u32 slot=randomSlot(code);
    if(slot>=42)return;
    u8 *mgr=*(u8**)0x809c1e38;
    u8 *params=*(u8**)(mgr+0x98);
    // The local KMT declaration is eight bytes short. Address the PAL
    // menu scenario directly instead of using its C array stride.
    RacedataScenario *menu=(RacedataScenario*)((u8*)Racedata+0xc10);
    _Static_assert(__builtin_offsetof(RacedataScenario,settings)==0xb48,"scenario settings");
    // One-player VS free drive. No TT record or ghost for a reused slot.
    winner=code<HNS_NATIVE_BASE?code:0;
    menu->settings.courseId=slot;
    menu->settings.gamemode=MODE_VS_RACE;
    menu->settings.gameType=0;
    menu->settings.cpuMode=CPU_NONE;
    menu->settings.engineClass=CC_150;
    menu->settings.raceNumber=0;
    menu->settings.modeFlags=0;
    menu->playerCount=1;
    for(u32 i=1;i<12;i++)menu->players[i].playerType=PLAYER_NONE;
    *(u32*)(params+0x60)=0;
    *(u32*)(params+0x64)=1;
    *(u32*)(params+0x78)=slot;
    *(u32*)(params+0xf8)=1;
    if(slot<32)*(u32*)(params+0x14c)=slot;
    screen[slot<32?0x215c:0x1a80]=1;
    FN(0x80837e40,void,void*,u32,void*)(screen,0x20,button);
}
static void driveCourse(u8 *screen,void *group,u8 *button,u32 hud) {
    if(!button)return;
    u32 id=*(u32*)(button+0x240);
    if(id>=32)return;
    u32 course=mapped(id);
    if(course!=255)soloDrive(screen,button,course>=64?course-63:HNS_NATIVE_BASE+course);
}
void loadCodes(void) {
    directWrite8(SZSCount,4);
    directWriteBranch(PatchSZSHook,PatchSZS,false);
    directWriteBranch(MessageEditorHook,MessageEditor,true);
    directWrite32(LicenseUnlocker,0x38600001);
    directWrite16(NoTitleDemo,0x4800);
    // Permit all eight physical buttons even on a fresh license.
    _directWrite32((void*)0x807e59cc,0x60000000);
    _directWrite32((void*)0x807e59e0,0x60000000);
    _directWriteBranch((void*)0x80840830,driveCourse,false);
    extern void BattleStartFix(void),BattleCCFix(void),BattleRespawnFixASM(void);
    directWriteBranch(BattleStartFixHook,BattleStartFix,true);
    directWriteBranch(BattleCCFixHook,BattleCCFix,true);
    directWriteBranch(BattleRespawnFixHook,BattleRespawnFixASM,false);
    directWrite8(BattleCamera,1);
    directWrite8Offset(BattleCamera,0x494,1);
    directWrite16(NoLakitu,0x4800);
    directWrite16(NoLaps,0x4800);
    directWriteNop(BattleCountdown);
    directWriteNop(BattleEnd);
    extern void ApplyCups(void);
    ApplyCups();
    sync();
    isync();
}
#endif

// Use the native stage list directly. Its five physical buttons retain
// their valid disc IDs for selection animations and controller focus.
static u32 arenaPage,arenaRow;
static u8 *arenaScreen,*arenaSheet;
static void arenaStart(u8 *screen,u32 hud) {
    u8 *mgr=*(u8**)0x809c1e38;
    u8 *section=mgr?*(u8**)mgr:0;
    if(!section || *(u32*)(screen+8)!=4 || screen[0x42c])return;
    u8 **pages=(u8**)(section+8);
    if(!pages[0x6e] || !pages[0x78] || !pages[0x79] || pages[0x79]!=arenaScreen)return;
    if(screen==pages[0x6e]){
        u32 index=*(u32*)(screen+0x1b00);
        if(index>=8)index=0;
        *(u32*)(pages[0x78]+0x1750)=0;
        u8 *params=*(u8**)(mgr+0x98);
        *(u32*)(params+0x150)=33;
        FN(0x80837720,void,void*,u32,void*)(screen,0x79,screen+0x838+index*0x254);
    }else if(screen==arenaScreen && *(u32*)(screen+0x3ec)==0x6e){
        FN(0x80837a44,void,void*,float)(screen,0.0f);
    }
}
static u32 arenaCode(u32 slot) {
    if(slot<32 || slot>=42)return 0;
    if(!arenaScreen)return HNS_NATIVE_BASE+slot;
    return arenaIds[(5*arenaPage+arenaOrder[slot-32]%5)%sizeof(arenaIds)];
}
static u32 arenaLabel(u32 slot) {
    u32 id=arenaCode(slot);
    return id && id<HNS_NATIVE_BASE?20000+id:FN(0x80833734,u32,u32)(id?id-HNS_NATIVE_BASE:slot);
}
#ifdef HNS_SOLO
static void driveArena(u8 *screen,void *group,u8 *button,u32 hud) {
    if(button)soloDrive(screen,button,arenaCode(*(u32*)(button+0x240)));
}
#else
static void arenaVote(void *vote,u32 slot) {
    u32 code=arenaCode(slot);
    localId=code<HNS_NATIVE_BASE?code:0;
    FN(0x80643f48,void,void*,u32)(vote,code?randomSlot(code):slot);
}
#endif
#define STAGE_BUTTON(i) (arenaScreen+0xce0+(i)*0x26c)
static void centerArenaRows(void) {
    // Load() caches the absolute positions before we move the parent.
    // Reuse each row's local Y now that the parent's origin is zero.
    for(u32 i=0;i<5;i++){
        u8 *row=STAGE_BUTTON(i);
        float y=*(float*)(row+8);
        *(float*)(row+8+0x18)=y;
        *(float*)(row+8+3*0x18)=y;
    }
}
static void refreshArena(void) {
    centerArenaRows();
    static const u8 physical[]={33,32,35,34,36};
    for(u32 i=0;i<5;i++)
        FN(0x8063ddb4,void,void*,u32,void*)(STAGE_BUTTON(i),arenaLabel(physical[i]),0);
    void *title=*(void**)(arenaScreen+0x2bc);
    if(title)FN(0x807e9a38,void,void*,u32,void*)(title,22300+arenaPage,0);
}
static void arenaScroll(ArrowAction *action,void *control,u32 hud) {
    u8 *screen=action->screen;
    if(screen!=arenaScreen || !screen || *(u32*)(screen+8)!=4 || screen[0x42c])return;
    u32 frame=*(u32*)(screen+0x20);
    if(frame-action->lastFrame<7)return;
    action->lastFrame=frame;
    arenaPage=(arenaPage+HNS_ARENA_PAGES+action->step)%HNS_ARENA_PAGES;
    refreshArena();
}
static const void *arenaMethods[]={0,0,arenaScroll};
static void initArenaPage(u8 *screen) {
    arenaScreen=arenaSheet=0;
    arenaPage=arenaRow=0;
    u32 *section=**(u32***)0x809c1e38;
#ifdef HNS_SOLO
    if(section && *section>=0x48 && *section<=0x4a){
#else
    if(section && FN(0x80860484,u32,u32)(*section)){
#endif
        arenaScreen=screen;
        ++*(u32*)(screen+0x3d8);
    }
    FN(0x80836b9c,void,void*)(screen);
}
static void *createArenaControl(u8 *screen,u32 index) {
    if(screen!=arenaScreen || index+1!=*(u32*)(screen+0x3d8)){
        void *ctrl=FN(0x8083ccc0,void*,void*,u32)(screen,index);
        // Center the list and the positions cached by the native loader.
        if(screen==arenaScreen && index==1){
            u8 *list=screen+0xb54;
            *(float*)(list+8)=0.0f;
            *(float*)(list+8+0x18)=0.0f;
            *(float*)(list+8+3*0x18)=0.0f;
            centerArenaRows();
        }
        return ctrl;
    }
    return arenaSheet=makeSheet(screen,arenaMethods);
}
static u32 arenaDistance(u8 *from,u8 *to,u32 dir) {
    if(arenaSheet && arenaScreen && (dir==4 || dir==8)){
        u8 *left=arenaSheet+0x464,*right=arenaSheet+0x21c;
        if(from==left || from==right)
            return to==STAGE_BUTTON(arenaRow)+0x174?0:0xffffffffu;
        for(u32 i=0;i<5;i++)if(from==STAGE_BUTTON(i)+0x174){
            arenaRow=i;
            return to==(dir==4?right:left)?0:0xffffffffu;
        }
    }
    return FN(0x805f0e18,u32,void*,void*,u32)(from,to,dir);
}
static void activateArena(u8 *screen) {
    FN(0x8083cd54,void,void*)(screen);
    if(screen!=arenaScreen || !arenaSheet)return;
#ifdef HNS_SETTINGS
    extern void HnsSkinChoice(void);
    HnsSkinChoice();
#endif
    screen[0x6c8+0x80]=1;
    *(void**)(screen+0x650)=arenaDistance;
    FN(0x80636264,void,void*,u32,u32)(arenaSheet,1,1);
    refreshArena();
}
#ifndef HNS_SOLO
// Replace the active-state check before CourseSelect starts its transition.
static u32 activeState(u8 *screen,void *group,u8 *button) {
    u32 state=*(u32*)(screen+8);
    return state==4 && button && !selectable(button) ? 0:state;
}
static void choose(void *vote,u32 button) {
    if((u8)button==255){
        u32 code=randomTrack();
        u32 slot=randomSlot(code);
        localId=code<HNS_NATIVE_BASE ? code : 0;
        FN(0x80643f48,void,void*,u32)(vote,slot);
        return;
    }
    u32 id=mapped(button);
    localId=button<32 && id>=64 && id!=255 ? id-63 : 0;
    FN(0x80643f48,void,void*,u32)(vote,localId?courseSlots[localId]:id);
}
static u32 voteFor(u32 aid,u32 slot) {
    u8 *net=*(u8**)0x809c20d8;
    u32 active=*(u32*)(net+0x291c);
    if(active>1 || aid>=12)return 0;
    u32 id=aid==net[active*88+89]?localId:peer[aid];
    return (u8)slot==255 ? validRandom(id) : valid(id,slot);
}
// DecideTrack has already chosen the winning aid. For ??? use that
// voter's catalog draw instead of rerolling a stock slot on the host.
static void resolveRandom(u8 *handler) {
    u32 code=voteFor(handler[62],255);
    if(!code){
        u8 *net=*(u8**)0x809c20d8;
        u32 active=*(u32*)(net+0x291c);
        if(active<=1 && handler[62]==net[active*88+89])
            code=localId=randomTrack(); // host decided before first export
    }
    // A peer without a catalog vote can only agree on a native slot.
    handler[60]=code?randomSlot(code):hnsDraw(42);
}
// Keep the full SELECT vote visible. Only the host's decision waits.
// A final read, started after everyone's upload, covers late combo changes.
#if defined(HNS_WII_TRANSFER) || defined(HNS_SETTINGS)
#ifdef HNS_WII_TRANSFER
extern int WiiPending(void);
extern void WiiPoll(int);
extern u32 WiiProgress(void);
#define skinPending WiiPending
#define skinPoll WiiPoll
#define skinProgress WiiProgress
#else
extern int DesktopPending(void);
extern void DesktopPoll(int),DesktopReset(void);
extern u32 DesktopProgress(void);
#define skinPending DesktopPending
#define skinPoll DesktopPoll
#define skinProgress DesktopProgress
#endif
extern void SkinTitle(u8*,u32,int);
enum { BUSY=0, CHECK=1, CONFIRMED=2, PUBLISHED=3 };
static u32 deadlineStart,startedCheck,finalRead,checking,participants;
static u8 reports[12];
static u32 reportIds[12];
static u8 *roomSub(void){
    u8 *n=*(u8**)0x809c20d8;
    if(!n || *(u32*)(n+0x291c)>1)return 0;
    return n+88*(*(u32*)(n+0x291c));
}
static u32 report(void){
    if(checking)return CHECK;
    if(skinPending())return BUSY;
    return finalRead?CONFIRMED:PUBLISHED;
}
static void votePageTick(u8 *page){
    u8 *net=roomSub(),*handler=*(u8**)0x809c2100;
    int refresh=checking;
    if(net&&handler&&net[90]<12&&net[90]!=net[89]){
        u32 host=net[90];
        refresh=reports[host]==CHECK && reportIds[host]==*(u32*)(handler+40);
    }
    // Never touch storage or start a transfer in the network callback.
    skinPoll(refresh&&!finalRead);
    if(refresh)finalRead=1;
    FN(0x806441e8,void,void*)(page);
    // A reply can arrive in the same frame as the winning vote.
    // Refresh through phase 2 so the roulette never inherits a stale check.
    if(handler && (handler[61]==1 || handler[61]==2)){
        u32 count=skinProgress();
        int pending=skinPending();
        if(handler[61]==2 && (pending || (count>>8)<(count&255)))pending=2;
        SkinTitle(page,count,pending);
    }
}
static void decideWhenReady(u8 *handler){
    u8 *net=roomSub();
    if(net&&net[89]<12){
        u32 peers=(*(u32*)(net+72)&4095u)&~(1u<<net[89]);
        u32 now=FN(0x801aad74,u32,void)();
        if(!startedCheck){deadlineStart=now;startedCheck=1;participants=peers;}
        participants&=peers;
        if(participants && now-deadlineStart<12u*60750000u){
            if(skinPending())return;
            for(int i=0;i<12;i++)if(participants&(1u<<i)){
                if(reportIds[i]!=*(u32*)(handler+40))return;
                if(reports[i]!=(checking?CONFIRMED:PUBLISHED))return;
            }
            if(!checking){checking=1;return;}
            if(!finalRead)return;
        }
    }
    FN(0x80661ce8,void,u8*)(handler);
    FN(0x80662034,void,u8*)(handler);
}
#endif
static void exportVote(void *holder,const u8 *data,u32 len) {
    u8 copy[56] __attribute__((aligned(8)));
    _directWriteArray(copy,(void*)data,56);
    // A timeout can submit RANDOM without calling the course click handler.
    // Choose once locally and send the choice to all peers.
    if(data[22]==255 && !validRandom(localId))localId=randomTrack();
    u32 id=data[22]==255 ? validRandom(localId) : valid(localId,data[22]);
    for(u32 n=0;n<2;n++){
        u8 *hi=copy+16+n*8;
        *hi=0x80|((*hi==255)<<5)|((id>>(n*5))&31);
    }
#ifdef HNS_SETTINGS
    // Rank is 0..12 or FFFF. Its low byte already identifies FFFF.
    // Reuse the two redundant sentinel flags, preserving all catalog bits.
    u32 state=report();
    copy[16]=(copy[16]&~32)|((state&1)<<5);
    copy[24]=(copy[24]&~32)|((state&2)<<4);
#endif
    FN(0x8065a34c,void,void*,const void*,u32)(holder,copy,len);
}
void *HnsImport(u8 *dest,u8 *data,u32 len,u32 aid) {
    _directWriteArray(dest,data,len);
    u32 id=0;
    if((dest[16]&192)==128 && (dest[24]&192)==128) {
        id=(dest[16]&31)|((dest[24]&31)<<5);
#ifdef HNS_SETTINGS
        if(aid<12 && dest[53]==1){
            reportIds[aid]=*(u32*)(dest+32);
            reports[aid]=((dest[16]>>5)&1)|((dest[24]>>4)&2);
        }
        dest[16]=dest[17]==255?255:0;
        dest[24]=dest[25]==255?255:0;
#else
        dest[16]=(dest[16]&32)?255:0;
        dest[24]=(dest[24]&32)?255:0;
#endif
    }
    if(aid<12)peer[aid]=dest[22]==255 ? validRandom(id) : valid(id,dest[22]);
    return dest;
}
static int getVote(void *handler,u32 aid,u32 hud) {
    int slot=FN(0x80660574,int,void*,u32,u32)(handler,aid,hud);
    HnsVoteMsg=message(voteFor(aid,slot),slot);
    return slot;
}
static int result(u8 *handler) {
    if(handler[61]!=2)return -1;
    int slot=(s8)handler[60];
    u32 code=voteFor(handler[62],slot);
    if((u8)slot==255 && code)slot=randomSlot(code);
    winner=code<HNS_NATIVE_BASE ? code : 0;
    HnsWinMsg=message(winner,slot);
    return slot;
}
void ResetCups(void) {
#ifdef HNS_WII_TRANSFER
    extern void WiiReset(void);
    WiiReset();
#elif defined(HNS_SETTINGS)
    DesktopReset();
#endif
#ifdef HNS_SETTINGS
    startedCheck=finalRead=checking=participants=0;
    for(int i=0;i<12;i++)reports[i]=BUSY;
#endif
    winner=localId=0;

    for(int i=0;i<12;i++)peer[i]=0;
}
extern void CupReceive(void),CupVoteLabel(void),CupWinningLabel(void),CupReset(void);
#endif
static int coursePath(char *out,u32 len,const char *fmt,const char *base) {
    if(winner)return snprintf(out,len,"Race/Course/hc%d",winner);
    return snprintf(out,len,fmt,base);
}
// Race/Kart archives contain both the driver and vehicle. Select per holder,
// never globally by combo. A missing pack leaves the original My Stuff path.
// The launcher publishes fixed-size DVD files first and the index last.
// A row is the 16 hex digits of the FC, slash and archive stem, padded to 64.
static int liveSkin(char *path){
    extern u8 HnsSkinSharing;
    if(!HnsSkinSharing)return 0;
#ifdef HNS_WII_TRANSFER
    extern int WiiLookup(char*);
    return WiiLookup(path);
#else
    const char *map="/hns/live/index.bin";
    if(FN(0x8015df4c,s32,const char*)(map)<0)return 0;
    DVDHandle file;
    if(!FN(0x8015e2bc,int,const char*,DVDHandle*)(map,&file))return 0;
    u8 scratch[2048+32];
    char *buf=(char*)(((u32)scratch+31)&~31u);
    int slot=-1;
    if(file.length==12288)for(int page=0;page<6;page++){
        if(FN(0x8015e834,s32,DVDHandle*,void*,u32,u32,u32)(&file,buf,2048,page*2048,2)!=2048)break;
        for(int i=0;i<32;i++){
            const char *row=buf+64*i;
            if(!row[0])continue;
            int k=0;
            while(k<48 && row[k] && row[k]==path[11+k])k++;
            if(k<48 && !row[k] && !path[11+k]){slot=page*32+i;break;}
        }
        if(slot>=0)break;
    }
    FN(0x8015e568,void,DVDHandle*)(&file);
    if(slot<0)return 0;
    snprintf(path,64,"/hns/live/%d.szs",slot);
    return 1;
#endif
}
#ifdef HNS_WII_TRANSFER
extern u8 HnsMyStuff;
// Route only replacement directories. Keep Race/Kart on disc for the
// stock component comparison and use sharedKart for per-player models.
extern int HnsDiscLookup(const char *);
static int localPrefix(const char *s,const char *prefix){
    while(*prefix){
        char ch=*s++;
        if(ch>='A'&&ch<='Z')ch+='a'-'A';
        if(ch!=*prefix++)return 0;
    }
    return 1;
}
// DVD path aliases keep unmodified disc data available to skin sync.
// Patches take precedence over My Stuff. Nested paths win over basenames.
int HnsOverride(char *out,int cap,const char *s,int patchesOnly){
    const char *leaf=s;
    int i=0;
    for(;s[i];i++){
        if(i>=cap-16 || (s[i]=='.' && s[i+1]=='.') || s[i]==':' || s[i]==92)return -1;
        if(s[i]=='/')leaf=s+i+1;
    }
    if(!*leaf)return -1;
    static const char *dirs[]={"built","patches","local","mystuff"};
    for(int k=0;k<((!patchesOnly && HnsMyStuff)?4:2);k++){
        for(int flat=0;flat<2;flat++){
            if(flat && leaf==s)break;
            snprintf(out,cap,"/hns/%s/%s",dirs[k],flat?leaf:s);
            int id=FN(0x8015df4c,s32,const char*)(out);
            if(id>=0)return id;
        }
    }
    return -1;
}
static int hnsFileLookup(const char *path){
    if(path){
        const char *s=path+(*path=='/');
        if(localPrefix(s,"race/course/")||localPrefix(s,"scene/ui/")||localPrefix(s,"sound/")||
           localPrefix(s,"race/common/")||localPrefix(s,"race/driver/")||localPrefix(s,"scene/model/")){
            char alias[160];
            int id=HnsOverride(alias,sizeof alias,s,0);
            if(id>=0)return id;
        }
    }
    return HnsDiscLookup(path);
}
#endif
static void *sharedKart(char *dst,char *src,u32 size){
    u8 *mgr=(u8*)dst-0x4e8;
    u32 offset=*(u32*)(mgr+0x4dc)-(u32)mgr-8;
    if(offset>=0x150)offset-=0x150;
    u32 player=offset/0x1c;
    u8 *net=*(u8**)0x809c20d8,*users=*(u8**)0x809c2108;
    if(size!=64 || offset%0x1c || player>=12 || !net || !users || !users[0] || !Racedata)goto fallback;
    RacedataScenario *race=&Racedata->main.scenarios[0];
    if(race->settings.gamemode!=MODE_PRIVATE_VS && race->settings.gamemode!=MODE_PRIVATE_BATTLE)goto fallback;
    u32 sub=*(u32*)(net+0x291c);
    u32 aid=net[0x2920+player];
    if(sub>1 || aid>=12 || !(*(u32*)(net+0x48+sub*88)&(1u<<aid)))goto fallback;
    u8 *user=users+(aid==net[0x59+sub*88]?8:0xc8+aid*0xc0);
    u32 hi=*(u32*)(user+0xa8),lo=*(u32*)(user+0xac);
    if(!lo || hi>255)goto fallback;
    const char *prefix="Race/Kart/";
    for(int i=0;i<10;i++)if(src[i]!=prefix[i])goto fallback;
    char path[64]="/hns/skins/";
    for(int i=0;i<16;i++)path[11+i]="0123456789abcdef"[((i<8?hi:lo)>>((7-i%8)*4))&15];
    path[27]='/';
    int end=28;
    for(int i=10;src[i];i++){
        if(end>=59 || src[i]=='/' || src[i]=='.')goto fallback;
        path[end++]=src[i];
    }
    path[end]=0;
    if(liveSkin(path)){
        if(FN(0x8015df4c,s32,const char*)(path)<0)goto fallback;
        end=0;
        while(end<60 && path[end] && path[end]!='.')end++;
        if(end>=60)goto fallback;
        path[end]=0;
        return _directWriteArray(dst,path+1,end);
    }
    path[end]='.';path[end+1]='s';path[end+2]='z';path[end+3]='s';path[end+4]=0;
    if(FN(0x8015df4c,s32,const char*)(path)<0)goto fallback;
    path[end]=0;
    return _directWriteArray(dst,path+1,end);
fallback:
#ifdef HNS_WII_TRANSFER
    // Keep the stock Race/Kart archive available to the sync worker.
    // Use the private alias only when My Stuff is enabled.
    if(size==64 && src && localPrefix(src,"race/kart/")){
        char file[48];
        int n=snprintf(file,sizeof file,"%s.szs",src);
        if(n>14 && n<48 && HnsOverride(path,sizeof path,file,0)>=0){
            int end=0;
            while(path[end])end++;
            path[end-4]=0;
            return _directWriteArray(dst,path+1,end-4);
        }
    }
#endif
    return _directWriteArray(dst,src,size);
}
#ifdef HNS_WII_TRANSFER
static int modelRange(u32 ptr,u32 len){
    if(ptr&3)return 0;
    if(ptr>=0x80004000 && ptr<0x81800000)return len<=0x81800000-ptr;
    return ptr>=0x90000000 && ptr<0x94000000 && len<=0x94000000-ptr;
}
// PAL ResMdl::GetResMatNumEntries. A missing model has no materials.
static u32 hnsMaterialCount(const u32 *handle){
    if(!modelRange((u32)handle,4))return 0;
    u32 mdl=*handle;
    if(!modelRange(mdl,0x34)||*(u32*)mdl!=0x4d444c30)return 0;
    u32 size=*(u32*)(mdl+4),off=*(u32*)(mdl+0x30);
    if(size<0x34||!modelRange(mdl,size)||off<0x34||(off&3)||off>size-24)return 0;
    u32 *dict=(u32*)(mdl+off),bytes=dict[0],count=dict[1];
    if(bytes<24||bytes>size-off||count>(bytes-24)/16)return 0;
    return count;
}
// RMCP Kart::StarAnmMgr::SetModelColorsImpl. Mirror WiiCompiled's
// canRecolor using the real console RAM limits, without allocating a copy.
int HnsCanRecolor(const u32 *model){
    if(!modelRange((u32)model,0x1c))return 0;
    u32 count=hnsMaterialCount(model+3);
    if(!count || count>1024)return 0;
    const u32 *mdl=(const u32*)model[3];
    u32 group=mdl[12],remaining=mdl[1]-group;
    const u32 *dict=(const u32*)(model[3]+group);
    for(u32 i=0;i<count;i++){
        u32 off=dict[9+4*i];
        if((off&3)||off<dict[0]||off>remaining-4)return 0;
        u32 length=dict[off/4];
        if(length<0x40||length>remaining-off)return 0;
    }
    const u32 *handle=(const u32*)model[4];
    if(!modelRange((u32)handle,8))return 0;
    if(handle[1]==4 && handle[0])return modelRange(handle[0],8);
    for(u32 i=0;i<2;i++){
        const u32 *scene=(const u32*)model[5+i];
        if(!modelRange((u32)scene,8)||scene[1]!=1||!modelRange(scene[0],8))return 0;
    }
    return 1;
}
// Some custom models lack the expected second scene handle. The
// adjacent material count is not a pointer. Never enter TEV setup for it.
int HnsCanSwap(const u32 *model){
    if(!modelRange((u32)model,20)||!hnsMaterialCount(model+3))return 0;
    u32 handle=model[4];
    return modelRange(handle,8)&&*(u32*)(handle+4)==1&&modelRange(*(u32*)handle,8);
}
// The pink Bowser-slot skin ships a stock-shaped distant driver with
// a 2x1 placeholder texture. Use the native single-model path only for
// that archive. Do not edit the BRRES or force all racers to high detail.
static int hnsDriverHasLod(const char *name,u32 **file){
    if(!file||!*file)return 0;
    u32 *r=*file;
    if(r[2]==0x28b00 && r[0x360/4]==0x4d444c30 && r[0x364/4]==92704 &&
       r[0x16d80/4]==0x4d444c30 && r[0x16d84/4]==6880 &&
       r[0x1a340/4]==0x54455830 && r[0x1a35c/4]==0x00020001 &&
       r[0x1a380/4]==0x79a78904 && r[0x1a384/4]==0x4fffffff)return 0;
    return FN(0x8055ba64,int,const char*,u32**)(name,file);
}
// PAL equivalents of RR-Pulsar Race/ResourceFixes.cpp (965b590).
// Game addresses and offsets are for RMCP01. Keep raw transfer validation
// separate from these runtime checks on already bound resources.
extern void HnsLinkHook(void),HnsEmitter(void);
u32 HnsTextureName(u32 link,const u32 *handle){
    u32 mdl=*handle,size=*(u32*)(mdl+4),offset=link-mdl;
    if((offset&3)||offset>=size||size-offset<0x34)return 0;
    u32 start=mdl+*(u32*)(mdl+12),bank=mdl&0xf0000000;
    if((start&3)||start<bank||start>mdl-16)return 0;
    u32 end=start+*(u32*)(start+8);
    if(end<=mdl||end>(bank==0x80000000?0x81800000:0x94000000)||size>end-mdl)return 0;
    u32 delta=*(u32*)link,name=link+delta;
    if(!delta||name<start||name>=end)return 0;
    for(u32 i=name;i<end;i++)if(!*(u8*)i)return name;
    return 0;
}
static int rrRevision(u32 *file){
    return file&&*file&&FN(0x8004d900,int,u32*)(file);
}
static void rrInit(u32 *file){
    if(file&&*file)FN(0x8004d630,void,u32*)(file);
}
static int rrBind(u32 *file,u32 *other){
    return file&&*file&&other&&*other&&FN(0x8004d1f0,int,u32*,u32*)(file,other);
}
static void rrDrain(void *scene){
    FN(0x8051b0f4,void,void*)(scene);
    FN(0x8016e654,void,void)();
    FN(0x8016eab0,void,void)();
}
static void *rrAllocate(u8 *heap,u32 size,int alignment){
    typedef void *(*Alloc)(void*,u32,int);
    void *block=(*(Alloc**)heap)[5](heap,size,alignment);
    if(block)return block;
    u8 *system=FN(0x80008e84,u8*,void)();
    u8 *mgr=system?*(u8**)(system+0x54):0;
    u8 *scene=mgr?*(u8**)(mgr+12):0;
    if(!scene||*(u32*)(scene+40)!=2||*(u8**)(scene+0xc94)!=heap)return 0;
    u8 *second=*(u8**)(scene+0xc98);
    if(!second||(*(u16*)(second+28)&1))return 0;
    return (*(Alloc**)second)[5](second,size,alignment);
}
#endif
void ApplyCups(void) {
    #define CALL(addr,func) _directWriteBranch((void*)addr,func,true)
#ifdef HNS_WII_TRANSFER
    extern void HnsRecolorEntry(void);
    _directWriteBranch((void*)0x8056be20,HnsRecolorEntry,false);
    if(*(volatile u32*)0x8015df4c==0x9421ffd0)
        _directWriteBranch((void*)0x8015df4c,hnsFileLookup,false);
    _directWriteBranch((void*)0x8004ea50,hnsMaterialCount,false);
    extern void HnsSwapEntry(void);
    _directWriteBranch((void*)0x8056aa3c,HnsSwapEntry,false);
    // A material with no TEV object needs no swap. Continue the loop.
    _directWrite32((void*)0x8056aab8,0x41820044); // beq 8056aafc
    _directWrite32((void*)0x8056aabc,0x4800001c); // b 8056aad8
    CALL(0x807d22f4,hnsDriverHasLod);
    CALL(0x802299f8,rrAllocate);
    CALL(0x8055b810,rrRevision);
    CALL(0x8055b81c,rrInit);
    CALL(0x8055b838,rrBind);
    CALL(0x8055b854,rrBind);
    CALL(0x8051b7cc,rrDrain);
    extern void HnsAnimationNode(void);
    _directWriteBranch((void*)0x80055590,HnsAnimationNode,false);
    CALL(0x802245e8,HnsEmitter);
    CALL(0x80228a44,HnsLinkHook);
    _directWrite32((void*)0x80228a48,0x2c030000); // cmpwi r3,0
    _directWrite32((void*)0x80228a4c,0x4182008c); // skip to next link
    _directWrite32((void*)0x80228a50,0x7c761b78); // mr r22,r3
#endif
    extern void HnsMenuAllocation(void);
    CALL(0x80519548,HnsMenuAllocation);
    CALL(0x80540f08,sharedKart);
    CALL(0x8054105c,sharedKart);
    CALL(0x80840fd4,initCupPage);
    _directWrite32((void*)0x808d9570,(u32)createCupControl);
    _directWrite32((void*)0x808d9534,(u32)afterCupUpdate);
    // Match Pulsar's movie activation patches and suppress the virtual
    // activation callback on both pages.
    _directWrite32((void*)0x808404f8,0x60000000);
    _directWrite32((void*)0x808412b0,0x60000000);
    _directWrite32((void*)0x808412e8,0x60000000);
    _directWrite32((void*)0x80841fb0,0x60000000);
    _directWrite32((void*)0x808d957c,(u32)noMovies);
    CALL(0x80841248,installNavigation);
    CALL(0x807e59e8,cupName);
    _directWrite32((void*)0x808d3190,(u32)courseIcons);
    extern void ApplyHybrid(void);
    ApplyHybrid();
    CALL(0x807e5afc,initIcon);
    CALL(0x807e608c,preview);
    CALL(0x807e6188,preview);
    CALL(0x807e5244,courseLabel);
    CALL(0x8083cc90,initArenaPage);
    // Skip movie loading and activation as on CourseSelect. Leave the
    // native button's black_base pane and focus animations intact.
    _directWrite32((void*)0x8083cd94,0x60000000);
    _directWrite32((void*)0x808d92bc,(u32)noMovies);
    _directWrite32((void*)0x808d92b0,(u32)createArenaControl);
    _directWrite32((void*)0x808d9258,(u32)activateArena);
    _directWrite32((void*)0x808d9564,(u32)arenaStart);
    _directWrite32((void*)0x808d92a4,(u32)arenaStart);
    CALL(0x807e1f94,arenaLabel);
#ifdef HNS_SOLO
    _directWriteBranch((void*)0x8083cfe8,driveArena,false);
#else
    extern void ApplyCombo(void);
    ApplyCombo();
    extern void DrawShowdown(void *, u32);
    _directWrite32((void*)0x808d3974,(u32)DrawShowdown);
    CALL(0x8083d0b0,arenaVote);
    // Extended room start flags require matching clients for series length.
#ifdef HNS_SETTINGS
    _directWrite8((void*)0x800003b0,HNS_VERSION ^ 1);
#else
    _directWrite8((void*)0x800003b0,HNS_VERSION);
#endif
    CALL(0x80840848,activeState);
    _directWrite32((void*)0x8084084c,0x2c030004); // cmpwi r3,4
    CALL(0x8084099c,choose);
    // Only the -1 branch, after selection of the winning player.
    _directWrite32((void*)0x80661f18,0x7fe3fb78); // mr r3,r31
    CALL(0x80661f1c,resolveRandom);
    _directWriteBranch((void*)0x80661f20,(void*)0x80662010,false);
#ifdef HNS_SETTINGS
    CALL(0x80643b58,votePageTick);
    CALL(0x80661490,decideWhenReady);
    _directWrite32((void*)0x80661498,0x60000000); // allocation now follows decision above
#endif
    CALL(0x80661040,exportVote);
    CALL(0x80661130,CupReceive);
    CALL(0x806440a0,getVote);
    CALL(0x80644104,CupVoteLabel);
    CALL(0x80644118,getVote);
    CALL(0x80644160,CupVoteLabel);
    CALL(0x80644340,CupWinningLabel);
    CALL(0x8064435c,CupWinningLabel);
    _directWriteBranch((void*)0x80660450,result,false);
    _directWriteBranch((void*)0x8065ffa4,CupReset,false);
#endif
    CALL(0x80540820,coursePath);
    CALL(0x80540870,coursePath);
    CALL(0x80541bc4,coursePath);
    _directWrite32((void*)0x805407d4,0x48000020);
}
#endif


