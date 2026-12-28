// Only cache slots written and verified during this boot can replace a kart.
// Store a literal Yaz0 stream so the game's normal decompressor still runs.
static u32 slotSize[12];
static u8 slotHash[12][32];
static int saveSlot(Work*w,int slot,int size){
    if((u32)slot>=12||size<=0||size>LIMIT||size%32)return 0;
    char name[16];u32 file[35];
    snprintf(name,sizeof name,"hns%d.tmp",slot);
    slotSize[slot]=0;
    if(cacheOpen(file,name,1))return 0;
    u8 *out=w->block;
    memset(out,0,32);copy(out,"Yaz0",4);put32(out+4,size);
    SHA256_CTX ctx;sha256_init(&ctx);
    int ok=1,used=16,total=0;
    for(int i=0;i<size;i+=8){
        out[used++]=255;copy(out+used,w->raw+i,8);used+=8;
        if(used+9>sizeof w->block||i+8==size){
            sha256_update(&ctx,out,used);
            if(!alive(w)||F(0x8019b884,int,void*,void*,u32)(file,out,used)!=used){ok=0;break;}
            total+=used;used=0;
        }
    }
    if(closeCache(file)||!ok||!alive(w))return 0;
    sha256_final(&ctx,slotHash[slot]);slotSize[slot]=total;
    return 1;
}
static void *readSlot(int slot,void *heap,int direction,u32 *size){
    u32 len=slotSize[slot],file[35];
    if(!len||len>608*1024)return 0;
    char name[16];snprintf(name,sizeof name,"hns%d.tmp",slot);
    if(cacheOpen(file,name,0))return 0;
    u8 *out=F(0x80229814,u8*,u32,int,void*)((len+31)&~31u,direction==2?-32:32,heap);
    int got=0;
    while(out&&got<len){
        int n=len-got>16384?16384:len-got;
        int r=F(0x8019b7a4,int,void*,void*,u32)(file,out+got,n);
        if(r!=n)break;
        got+=n;
    }
    int rc=closeCache(file);
    if(!out)return 0;
    if(!rc&&got==len){
        SHA256_CTX ctx;u8 hash[32];
        sha256_init(&ctx);sha256_update(&ctx,out,len);sha256_final(&ctx,hash);
        if(same(hash,slotHash[slot],32)){
            *size=len;
            return out;
        }
    }
    F(0x80229ee0,void,void*)(out);
    return 0;
}
static void *loadSkinFile(const char *path,void *dst,void *heap,int dir,u32 offset,u32 *bytes,u32 *size){
    char fallback[64];
    const char *s=path;
    if(s&&*s=='/')s++;
    if(s&&!dst&&!offset&&!bytes&&size&&s[0]=='h'&&length(s)>=13&&same(s,"hns/wii/",8)){
        int i=s[8]-'0',j=9;
        if(i==1&&s[j]>='0'&&s[j]<='1')i=10+s[j++]-'0';
        if((u32)i<12&&same(s+j,".szs",5)&&validName(ready[i].name)){
            if(mask&(1u<<i)){
                void *result=readSlot(i,heap,dir,size);
                if(result)return result;
            }
            snprintf(fallback,sizeof fallback,"/Race/Kart/%s",ready[i].name);
            path=fallback;
        }
    }
    return F(0x802226d8,void*,const char*,void*,void*,int,u32,u32*,u32*)(path,dst,heap,dir,offset,bytes,size);
}
