// Dolphin presents XML mappings as read-only DVD paths. Only selected
// Race/Kart files are read. Keep transient slots private to this game.
static int cacheOpen(u32 *file,const char *name,int writing){
    int rc=F(0x8019c800,int,const char*,void*,u32)(name,file,writing?2:1);
    if(writing&&rc==-12){
        if(F(0x8019b43c,int,const char*,u32,u32)(name,0x30,0))return -1;
        rc=F(0x8019c800,int,const char*,void*,u32)(name,file,2);
    }
    return rc;
}
static int closeCache(u32 *file){return F(0x8019ca80,int,void*)(file);}
static int sd(const char *path,u8 *data,int size,int write){
    if(size==96&&same(path,"file/hns/Wii/auto.bin",22)){
        u32 file[35];
        int rc=cacheOpen(file,"hnsauto.bin",write);
        if(!write&&rc==-12){memset(data,0,96);return 96;}
        if(rc)return -1;
        int n=F(write?0x8019b884:0x8019b7a4,int,void*,void*,u32)(file,data,96);
        return closeCache(file)?-1:n;
    }
    const char prefix[]="file/hns/My Stuff/";
    if(write||size<MAX||!same(path,prefix,sizeof prefix-1))return -1;
    char disc[96] AL;
    snprintf(disc,sizeof disc,"/hns/local/%s",path+sizeof prefix-1);
    DVDHandle file;
    if(!F(0x8015e2bc,int,const char*,DVDHandle*)(disc,&file))return -1;
    int len=file.length,n=-1;
    if(len>=16&&len<=MAX)
        n=F(0x8015e834,int,DVDHandle*,void*,u32,u32,u32)(&file,data,(len+31)&~31u,0,2);
    F(0x8015e568,void,DVDHandle*)(&file);
    return len>MAX?-2:(n>=len&&len>=16?len:-3);
}
