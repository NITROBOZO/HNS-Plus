/* Included by settings.c. Use the title's own data directory and leave the
 * game's save alone. Alternate records so an interrupted write is recoverable.
 * The byte order below is the on-disk schema. Append only or change version. */
typedef struct {
    u32 magic,generation;
    u8 values[52];
    u32 checksum;
} HnsRecord;
static const char *const paths[]={"hnsplus0.dat","hnsplus1.dat"};
static u8 *const keys[]={
    &autoAccel,&halfRate,&disableBloom,&reservedFlash,&fastMenus,&HnsRememberCups,
    &HnsQuietFinish,&hideRandom,&prediction,&HnsHideTags,&HnsBrake,&HnsMiiColor,
    &HnsAlphabetical,&fov,&voiceVolume,&engineVolume,&menuVolume,&raceVolume,
    HnsRules+1,HnsRules+2,HnsRules+3,HnsRules+4,HnsRules+5,HnsRules+6,HnsRules+7,HnsRules+8,
    &HnsInput,&HnsHeads,&HnsSpeed,&HnsColor,&HnsLanguage,&HnsShortTags,&HnsPrivacy,&startupLicense,&bootOnline,HnsRules+9,HnsRules+10,HnsRules+11,&HnsSkinSharing,&sharingConfigured
#ifdef HNS_WII_TRANSFER
    ,&HnsMyStuff
#endif
};
static const u8 limits[]={2,2,2,2,2,2,2,2,2,2,2,2,2,3,11,11,11,11,2,2,3,3,2,2,2,2,3,2,4,12,6,2,2,5,2,4,2,2,2,2
#ifdef HNS_WII_TRANSFER
    ,2
#endif
};
_Static_assert(sizeof(keys)/sizeof(*keys)==sizeof(limits) && sizeof(limits)<=52 && sizeof(HnsRecord)==64,"settings record");
static u8 loaded,saveFailed;
static HnsRecord saved __attribute__((aligned(32)));
static u32 recordSum(const HnsRecord *record){
    u32 hash=2166136261u;
    for(u32 i=0;i<60;i++)hash=(hash^((const u8*)record)[i])*16777619u;
    return hash;
}
static int transferRecord(HnsRecord *record,u32 slot,int write){
    u32 file[35];
    const char *name=paths[slot];
    int rc=FN(0x8019c800,int,const char*,void*,u32)(name,file,write?2:1);
    if(write && rc==-12){
        if(FN(0x8019b43c,int,const char*,u32,u32)(name,0x30,0))return 0;
        rc=FN(0x8019c800,int,const char*,void*,u32)(name,file,2);
    }
    if(rc)return 0;
    int bytes=FN(write?0x8019b884:0x8019b7a4,int,void*,void*,u32)(file,record,sizeof(*record));
    return FN(0x8019ca80,int,void*)(file)==0 && bytes==sizeof(*record);
}
static HnsRecord *alignedRecord(u8 *buffer){
    return (HnsRecord*)(((u32)buffer+31)&~31u);
}
// Offset 49 is reserved on both builds. Byte 48 stores the standalone
// My Stuff choice, including when a managed client uses the same NAND.
enum { DefaultsV11 = 41 };
static void storePreferences(void);
static void loadPreferences(void){
    if(loaded)return;
    u8 buffer[96];
    HnsRecord *r=alignedRecord(buffer);
    for(u32 slot=0;slot<2;slot++){
        if(!transferRecord(r,slot,0) || r->magic!=0x484e5301 || (r->generation&1)!=slot ||
           r->checksum!=recordSum(r) || (saved.magic && (s32)(r->generation-saved.generation)<=0))continue;
        u32 i=0;
        while(i<sizeof(limits) && r->values[i]<limits[i])i++;
        if(i!=sizeof(limits))continue;
        for(i=0;i<sizeof(*r);i++)((u8*)&saved)[i]=((u8*)r)[i];
    }
    loaded=1;
    if(saved.magic){
        for(u32 i=0;i<sizeof(limits);i++)*keys[i]=saved.values[i];
    }
    if(saved.values[DefaultsV11]!=1){
        HnsSkinSharing=sharingConfigured=1;
#ifdef HNS_WII_TRANSFER
        HnsMyStuff=1;
#endif
        storePreferences();
    }
    if(saved.magic)applyPersonal();
}
static void storePreferences(void){
    u8 buffer[96];
    HnsRecord *r=alignedRecord(buffer);
    int changed=0;
    r->magic=0x484e5301;
    r->generation=saved.generation+1;
    for(u32 i=0;i<sizeof(r->values);i++){
        r->values[i]=i<sizeof(limits)?*keys[i]:saved.values[i];
#ifndef HNS_WII_TRANSFER
        if(i==40 && saved.values[DefaultsV11]!=1)r->values[i]=1;
#endif
        if(i==DefaultsV11)r->values[i]=1;
        changed|=r->values[i]!=saved.values[i];
    }
    if(!changed){saveFailed=0;return;}
    r->checksum=recordSum(r);
    saveFailed=!transferRecord(r,r->generation&1,1);
    if(!saveFailed)for(u32 i=0;i<sizeof(*r);i++)((u8*)&saved)[i]=((u8*)r)[i];
}
