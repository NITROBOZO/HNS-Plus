#include "loose_meta.h"
extern u8 HnsMyStuff;
static void *moduleHeap;
void *HnsSoundCache;
static void (*patchLoose)(void*,u32,void*,void*,u32,void*,void*);
static void patchArchive(void *file,const char *path,void *heap,void *info){
    F(0x80519508,void,void*,const char*,void*,void*)(file,path,heap,info);
    patchLoose(file,(u32)path,0,0,0,heap,HnsSoundCache);
}
static void *patchGroup(void *loader,u32 id,void *allocator,void **waves,u32 block){
    void *data=F(0x8009fa10,void*,void*,u32,void*,void**,u32)(loader,id,allocator,waves,block);
    if(data)patchLoose(loader,id,data,waves?*waves:0,HnsMyStuff,moduleHeap,HnsSoundCache);
    return data;
}
static void startLoose(void *heap){
    DVDHandle fd;
    if(patchLoose||!heap||!F(0x8015e2bc,int,const char*,DVDHandle*)("/hns/loose.bin",&fd))return;
    u8 *buf=fd.length==LOOSE_SIZE?F(0x80229814,void*,u32,int,void*)(LOOSE_SIZE+8192+32,32,heap):0;
    int ok=buf && discChunk(&fd,buf,0,LOOSE_SIZE);
    F(0x8015e568,int,DVDHandle*)(&fd);
    if(!buf)return;
    if(ok){
        u8 digest[32];SHA256_CTX ctx;
        sha256_init(&ctx);sha256_update(&ctx,buf,LOOSE_SIZE);sha256_final(&ctx,digest);
        if(same(digest,looseHash,32)){
            for(u32 i=LOOSE_GOT;i<LOOSE_END;i+=4)
                if(*(u32*)(buf+i)<LOOSE_SIZE)*(u32*)(buf+i)+=(u32)buf;
            HnsSoundCache=buf+LOOSE_SIZE;
            memset(HnsSoundCache,0,8192+32);
            F(0x801a162c,void,void*,u32)(buf,LOOSE_SIZE);
            F(0x801a1710,void,void*,u32)(buf,LOOSE_SIZE);
            moduleHeap=heap;
            extern void HnsSoundFile(void),HnsSoundWave(void);
            _directWriteBranch((void*)0x800a1560,HnsSoundFile,0);
            _directWriteBranch((void*)0x800a16b0,HnsSoundWave,0);
            patchLoose=(void*)(buf+LOOSE_ENTRY);
            _directWriteBranch((void*)0x80518f0c,patchArchive,1);
            _directWriteBranch((void*)0x800a2994,patchGroup,1);
            return;
        }
    }
    F(0x80229ee0,void,void*)(buf);
}
