#include "common.h"
#ifdef HNS_SETTINGS
// RR UIColor.cpp and Languages.cpp, adapted for the PAL HNS UI archives.
#define FN(a,r,...) ((r(*)(__VA_ARGS__))(a))
u8 HnsColor,HnsLanguage,HnsShortTags,HnsPrivacy;
static const u8 colors[][3]={
    {255,255,255},{60,60,60},{232,46,46},{245,129,47},{243,232,37},{169,255,69},
    {64,99,227},{96,38,158},{255,192,203},{255,0,255},{36,224,255},{0,128,128}
};
static void palette(u32 player,u16 *light,u16 *dark){
    static const u8 local[][6]={{255,255,0,210,170,0},{0,111,255,19,229,255},
        {255,0,0,255,79,255},{0,186,0,76,255,130}};
    int split=player>=1 && player<=4;
    for(int i=0;i<3;i++){
        u8 c=colors[HnsColor][i];
        light[i]=split?local[player-1][i]:c;
        dark[i]=split?local[player-1][3+i]:c>50?c-50:0;
    }
    light[3]=dark[3]=split?255:253;
}
static void menuColor(u8 *manip,u16 *light,u16 *dark){
    extern int HnsComboControl(u8*);
    palette(manip && !HnsComboControl(manip)?*(u32*)(manip+0x78):0,light,dark);
}
static void baseColor(void *self,u16 *color){
    color[0]=color[1]=color[2]=0;
    color[3]=0x46;
}
static void slotColor(u32 slot,u16 *light,u16 *dark){
    palette(0,light,dark);
}
static void raceColor(u32 **pane,u32 vertex,u8 *original){
    u8 color[4];
    for(int i=0;i<3;i++){
        u8 c=colors[HnsColor][i];
        color[i]=vertex<2?c:c>20?c-20:0;
    }
    color[3]=253;
    FN((*pane)[10],void,void*,u32,u8*)(pane,vertex,color);
}

extern int snprintf(char *,u32,const char *,...);
static const char *suffix(const char *original){
    static const char *const pal[]={"_E.szs","_F.szs","_G.szs","_I.szs","_S.szs"};
    return HnsLanguage?pal[HnsLanguage-1]:original;
}
// Restrict overrides to existing PAL UI archives. Unlocalized and course paths
// must pass through unchanged, as must the private server's network language.
static int uiPath(char *dst,u32 size,const char *format,const char *name,const char *ending){
    static const char prefix[]="/Scene/UI/";
    if(HnsLanguage && name && ending && ending[0]=='_' && ending[1] && ending[2]=='.'){
        u32 i=0;
        while(prefix[i] && prefix[i]==name[i])i++;
        if(!prefix[i])ending=suffix(ending);
    }
    return snprintf(dst,size,format,name,ending);
}
int HnsPatchPath(char *dst,u32 size,const char *format,const char *ending){
    return snprintf(dst,size,format,suffix(ending));
}
void InstallAppearance(void){
    _directWriteBranch((void*)0x805f03dc,menuColor,false);
    _directWriteBranch((void*)0x805f04d8,baseColor,false);
    _directWriteBranch((void*)0x805f0440,slotColor,false);
    _directWriteBranch((void*)0x807ec1dc,raceColor,true);
    _directWriteBranch((void*)0x8052a9d0,uiPath,true);
}
#endif
