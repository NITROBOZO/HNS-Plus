// Reuse the two transfer buffers. No roster scan, extra heap or network work
// on the menu thread. Only the opt-in Riivolution choice maps this marker.
static int expandRace(u8 *out,const u8 *src,int n){
    if(n<16)return 0;
    if(read32(src)==0x55aa382d){copy(out,src,n);return n;}
    if(!same(src,"Yaz0",4))return 0;
    u32 end=read32(src+4),pos=0;
    if(end>LIMIT)return 0;
    int i=16;
    while(pos<end){
        if(i>=n)return 0;
        int flags=src[i++];
        for(int bit=128;bit&&pos<end;bit>>=1){
            if(i>=n)return 0;
            if(flags&bit){out[pos++]=src[i++];continue;}
            if(i+2>n)return 0;
            int a=src[i++];u32 distance=1+((a&15)<<8)+src[i++];
            u32 run=a>>4;
            if(run)run+=2;
            else{if(i>=n)return 0;run=18+src[i++];}
            if(distance>pos||run>end-pos)return 0;
            while(run--){out[pos]=out[pos-distance];pos++;}
        }
    }
    return pos;
}
typedef struct {u8 *data;u32 size;u8 *node;} RacePart;
static int raceParts(u8 *buf,int n,RacePart *parts){
    if(n<60||read32(buf)!=0x55aa382d)return 0;
    u32 root=read32(buf+4),data=read32(buf+12);
    if(root<32||root>n-12||data>n||data<root+12)return 0;
    u32 count=read32(buf+root+8);
    if(count<3||count>256||count>(data-root)/12)return 0;
    u32 names=root+count*12;
    int found=0;
    for(u32 i=1;i<count;i++){
        u8 *node=buf+root+12*i;
        u32 tag=read32(node),off=read32(node+4),size=read32(node+8);
        if(tag>>24){
            // Some SZS writers encode directory true as 0xff instead of 1.
            if(((tag>>24)!=1&&(tag>>24)!=0xff)||size<=i||size>count)return 0;
            if(i==1&&size==count&&names+(tag&0xffffff)+2<=data&&same(buf+names+(tag&0xffffff),".",2))continue;
            i=size-1;continue;
        }
        if(tag>=data-names||off<data||off>n||size>n-off)return 0;
        const u8 *name=buf+names+tag;
        int kind=-1;
        if(data-names-tag>=sizeof("driver_model.brres")&&same(name,"driver_model.brres",sizeof("driver_model.brres")))kind=0;
        if(data-names-tag>=sizeof("kart_model.brres")&&same(name,"kart_model.brres",sizeof("kart_model.brres")))kind=1;
        if(kind<0)continue;
        if((found&(1<<kind))||size<32||!same(buf+off,"bres\xfe\xff",6)
           ||read32(buf+off+8)!=size||!same(buf+off+16,"root",4))return 0;
        parts[kind]=(RacePart){buf+off,size,node};found|=1<<kind;
    }
    return found==3;
}
// A dedicated XML marker means Race/Kart is unmodified on this mount.
// Never compare a replacement against itself on older My Stuff mounts.
static int readBase(Work*w,const char *name,u8 *out,int limit){
    char path[96] AL;
    if(!validName(name))return 0;
    if(F(0x8015df4c,int,const char*)("/hns/disc-base.bin")<0){
        snprintf(path,sizeof path,"file/hnsWii/base/%s",name);
        return sd(path,out,limit,0);
    }
    snprintf(path,sizeof path,"/Race/Kart/%s",name);
    DVDHandle file;
    if(!F(0x8015e2bc,int,const char*,DVDHandle*)(path,&file))return 0;
    int n=file.length,got=0;
    if(n>=16&&n<=sizeof w->disc)
        got=F(0x8015e834,s32,DVDHandle*,void*,u32,u32,u32)(&file,w->disc,(n+31)&~31u,0,2);
    F(0x8015e568,void,DVDHandle*)(&file);
    if(n<16||got<n||n>limit||n>sizeof w->disc)return 0;
    if(same(w->disc,"Yaz0",4)&&read32(w->disc+4)>limit)return 0;
    return expandRace(out,w->disc,n);
}
static int myStuff(Work*w,const char *name,int usb){
    char path[96] AL;
    const char *folder=usb?"hnsPlusTest":"hns";
    snprintf(path,sizeof path,"file/%s/My Stuff/Race/Kart/%s",folder,name);
    int n=sd(path,w->wire,MAX+32,0);
    if(n==-1){
        snprintf(path,sizeof path,"file/%s/My Stuff/%s",folder,name);
        n=sd(path,w->wire,MAX+32,0);
    }
    if(n==-1)return -1;
    if(n==-2||n>MAX)return -2;
    if(n<16)return -3;
    RacePart mod[2],base[2];
    if(same(w->wire,"Yaz0",4)&&read32(w->wire+4)>LIMIT)return -2;
    if(!raceParts(w->raw,expandRace(w->raw,w->wire,n),mod))return -4;
    int stock=readBase(w,name,w->wire,MAX);
    if(stock<60||stock>MAX||!raceParts(w->wire,stock,base))return -5;
    int changed=0,used=0,len=length(name);
    u32 total=read32(w->wire+12);
    for(int k=0;k<2;k++){
        total+=(mod[k].size+31)&~31u;
        if(mod[k].size!=base[k].size||!same(mod[k].data,base[k].data,mod[k].size))changed|=1<<k;
    }
    if(total>LIMIT)return -2;
    for(int k=0;k<2;k++)if(changed&(1<<k)){
        if(used+len+6+mod[k].size>MAX)return -2;
        u8 *p=w->wire+24+used;
        p[0]=len;copy(p+1,name,len);p[1+len]=k;
        put32(p+len+2,mod[k].size);copy(p+len+6,mod[k].data,mod[k].size);
        used+=len+6+mod[k].size;
    }
    return used;
}
