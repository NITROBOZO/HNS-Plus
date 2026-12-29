#include "common.h"
#include "monocypher.h"
#include "os.h"
#include "dvd.h"
#include "sha256.h"
#define F(a,r,...) ((r(*)(__VA_ARGS__))(a))
#define AL __attribute__((aligned(32)))
#define MAX (448*1024)
#define LIMIT (512*1024)
#define ROW 72
#define TICKS 60750000u
extern int snprintf(char*,u32,const char*,...);
static u32 tick(void){return F(0x801aad74,u32,void)();}
static void pauseMs(u32 ms){F(0x801aaca8,void,u64)((u64)ms*60750);}
static void copy(void*d,const void*s,u32 n){_directWriteArray(d,(void*)s,n);}
static u32 read32(const u8*p){return ((u32)p[0]<<24)|(p[1]<<16)|(p[2]<<8)|p[3];}
static void put32(u8*p,u32 v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static int same(const void*a,const void*b,int n){
    for(int i=0;i<n;i++)if(((u8*)a)[i]!=((u8*)b)[i])return 0;
    return 1;
}
static int length(const char*s){int i=0;while(i<32&&s[i])i++;return i;}
#ifdef HNS_DOLPHIN_DIRECT
#include "cache.h"
#else
static int sd(const char*path,u8*data,int size,int write){
    int fd=F(0x801938f8,int,const char*,int)(path,write);
    if(fd<0)return -1;
    int n=F(write?0x80193e88:0x80193c80,int,int,void*,int)(fd,data,size);
    if(F(0x80193ad8,int,int)(fd)<0)return -1;
    return n;
}
#endif
typedef struct {
    u8 key[96],wire[MAX+2048],raw[LIMIT],block[18432];
#ifdef HNS_DOLPHIN_DIRECT
    // A second My Stuff overlay can also replace the reference archive.
    u8 disc[256*1024];
#else
    u8 disc[192*1024];
#endif
    u8 rows[11][ROW],ad[36];
    u32 serial,started;
} Work;
typedef struct {u8 fc[8];char name[32];u8 hash[32];} Entry;
static Entry ready[12],cached[12];
static volatile u32 generation,selection,mask,waiting,requested,scan,confirmed,progress;
u32 WiiProgress(void){return progress;}
static u32 owner[2],login[2];
// Prove the active profile without sending the game save or its account ID.
static int decimal(char *dst,u64 v){
    char rev[20];int n=0;
    do{rev[n++]='0'+v%10;v/=10;}while(v);
    for(int i=0;i<n;i++)dst[i]=rev[n-1-i];
    return n;
}
static void profileProof(u8 *out,const u8 *ad,u32 pid){
    static const char digits[]="0123456789abcdef";
    char value[128]="bozo-skins-v1/";
    int n=sizeof("bozo-skins-v1/")-1;
    for(int i=0;i<36;i++){
        if(i>=24&&i<28)continue;
        value[n++]=digits[ad[i]>>4];value[n++]=digits[ad[i]&15];
    }
    value[n++]='/';n+=decimal(value+n,pid);
    value[n++]='/';n+=decimal(value+n,((u64)login[0]<<32)|login[1]);
    SHA256_CTX ctx;
    sha256_init(&ctx);sha256_update(&ctx,(u8*)value,n);sha256_final(&ctx,out);
    crypto_wipe(&ctx,sizeof ctx);crypto_wipe(value,sizeof value);
}
static u8 *thread;
static int alive(Work*w){return w->serial==generation && tick()-w->started<65*TICKS;}
static int sendAll(Work*w,int s,void*data,int len){
    int pos=0;
    while(alive(w)&&pos<len){
        int n=F(0x801ed4c8,int,int,void*,int,int)(s,(u8*)data+pos,len-pos,0);
        if(n==-6){pauseMs(5);continue;}
        if(n<=0)return 0;
        pos+=n;
    }
    return pos==len;
}
// One HTTP/1.0 transaction at a time. Never use a WFC session socket.
static int transfer(Work*w,int count){
    u8*b=w->wire;
    char head[196];
    int h=snprintf(head,sizeof head,"POST /wii-transfer HTTP/1.0\r\nHost: 92.4.165.203\r\nConnection: close\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\n\r\n",count);
    u32 addr[2] AL={0x08020050,0x5c04a5cb};
    int s=F(0x801ecff4,int,int,int,int)(2,1,0);
    if(s<0)return -1;
    int size=-1;
    if(F(0x801ed4ec,int,int,int,int)(s,4,4)<0)goto done;
    u32 begin=tick();
    while(alive(w)){
        int rc=F(0x801ed270,int,int,void*)(s,addr);
        if(!rc||rc==-30)break;
        if((rc!=-26&&rc!=-7&&rc!=-6)||tick()-begin>3*TICKS)goto done;
        pauseMs(8);
    }
    if(!sendAll(w,s,head,h)||!sendAll(w,s,b,count))goto done;
    int have=0;
    begin=tick();
    while(alive(w)&&have<sizeof w->wire){
        int n=F(0x801ed47c,int,int,void*,int,int)(s,b+have,sizeof w->wire-have,0);
        if(n==-6){if(tick()-begin>4*TICKS)goto done;pauseMs(5);continue;}
        if(n<0)goto done;
        if(n==0){
            if(have<52||!same(b,"HTTP/1.",7)||!same(b+8," 200",4))goto done;
            for(int i=12;i+4<=have&&i<1800;i++)if(same(b+i,"\r\n\r\n",4)){
                size=have-i-4;
                memmove(b,b+i+4,size);
                break;
            }
            break;
        }
        begin=tick();have+=n;
    }
done:
    F(0x801ed0e4,int,int)(s);
    return size;
}
static int exchange(Work*w,int len){
    u8*b=w->wire,*ad=w->ad;
    put32(ad+24,read32(ad+24)+1);
    if(!same(ad+20,"USB2",4))put32(ad+28,tick());
    copy(b,ad,36);
    crypto_aead_lock(b+36,b+36+len,w->key,ad+12,ad,12,b+36,len);
    int size=transfer(w,len+52);
    if(size<40||size>MAX+40||!alive(w))return -1;
    if(crypto_aead_unlock(b+24,b+size-16,w->key+32,b,ad,36,b+24,size-40))return -1;
    return size-40;
}
static int validName(const char*s){
    int n=length(s);
    if(n<10||n>29||!same(s+n-4,".szs",4))return 0;
    for(int i=0;i<n-4;i++){
        char c=s[i];
        if(!(c>='a'&&c<='z')&&!(c>='0'&&c<='9')&&c!='_'&&c!='-')return 0;
    }
    return 1;
}
#include "mystuff.h"
// Keep the original directory tree. Stage only non-model members and
// relocate the one retained stock model before writing the incoming model.
static int merge(Work*w,u8*raw,int size,const char*name,u8*p,int len){
    RacePart base[2];
    if(size>LIMIT||!raceParts(raw,size,base))return 0;
    u32 root=read32(raw+4),nodes=read32(raw+root+8);
    u32 start=read32(raw+12),pos=start;
    u8 *part[2]={base[0].data,base[1].data};
    u32 bytes[2]={base[0].size,base[1].size},seen=0;
    for(u32 i=1;i<nodes;i++){
        u8 *node=raw+root+i*12;
        if(node[0]||node==base[0].node||node==base[1].node)continue;
        u32 off=read32(node+4),n=read32(node+8);
        if(off<start||off>size||n>size-off||pos-start+n>sizeof w->disc)return 0;
        copy(w->disc+pos-start,raw+off,n);
        put32(node+4,pos);pos+=(n+31)&~31u;
        if(pos-start>sizeof w->disc)return 0;
        memset(w->disc+pos-start-((32-n%32)%32),0,(32-n%32)%32);
    }
    while(len){
        int n=*p++;
        if(n!=length(name)||len<n+6||!same(p,name,n))return 0;
        int kind=p[n];u32 amount=read32(p+n+1);
        p+=n+5;len-=n+6;
        if(kind>1||seen&(1<<kind)||amount<32||amount>len||!same(p,"bres\xfe\xff",6)
            ||read32(p+8)!=amount||!same(p+16,"root",4))return 0;
        part[kind]=p;bytes[kind]=amount;seen|=1<<kind;
        p+=amount;len-=amount;
    }
    if(!seen)return 0;
    // Move the stock kart first when a larger driver would overlap it.
    u32 tail=pos+((bytes[0]+31)&~31u);
    u32 end=tail+((bytes[1]+31)&~31u);
    if(end>LIMIT)return 0;
    if(!(seen&1))memmove(raw+pos,part[0],bytes[0]);
    if(!(seen&2))memmove(raw+tail,part[1],bytes[1]);
    copy(raw+start,w->disc,pos-start);
    if(seen&2)copy(raw+tail,part[1],bytes[1]);
    if(seen&1)copy(raw+pos,part[0],bytes[0]);
    memset(raw+pos+bytes[0],0,tail-pos-bytes[0]);
    memset(raw+tail+bytes[1],0,end-tail-bytes[1]);
    put32(base[0].node+4,pos);put32(base[0].node+8,bytes[0]);
    put32(base[1].node+4,tail);put32(base[1].node+8,bytes[1]);
    return end;
}
#ifdef HNS_DOLPHIN_DIRECT
#include "slots.h"
#else
static int saveSlot(Work*w,int slot,int size){
    char path[64] AL;
    snprintf(path,64,"file/hns/Wii/%d.szs",slot);
    int fd=F(0x801938f8,int,const char*,int)(path,1);
    if(fd<0)return 0;
    u8*out=w->block;
    memset(out,0,32);copy(out,"Yaz0",4);put32(out+4,size);
    int used=16,ok=1;
    for(int i=0;i<size;i+=8){
        out[used++]=255;copy(out+used,w->raw+i,8);used+=8;
        if(used+9>sizeof w->block||i+8==size){
            if(!alive(w)||F(0x80193e88,int,int,void*,int)(fd,out,used)!=used){ok=0;break;}
            used=0;
        }
    }
    return F(0x80193ad8,int,int)(fd)==0&&ok;
}
#endif
static void slotName(char*name,u32 code){
    static const char *ids[]={"mr","bpc","wl","kp","bds","ka","bmr","lg","ko","dk","ys","wr","blg","kk","nk","ds","pc","ca","dd","kt","jr","bk","fk","rs"};
    static const char *variants[]={"df","a","b","c","d","e"};
    u32 d=code>>8&255,k=code&255;
    char mii[16];
    if(d>=24)snprintf(mii,16,"%c%c_mii_%c","sml"[(d-24)/6],"abc"[d%6/2],"mf"[d%2]);
    snprintf(name,32,"%c%s_%s-%s.szs","sml"[k%3],variants[(k%18)/3],k<18?"kart":"bike",d<24?ids[d]:mii);
}
static int mount(Work*w,Entry*e,int slot,int len){
    int size=readBase(w,e->name,w->raw,LIMIT);
    int out=merge(w,w->raw,size,e->name,w->wire+24,len);
    if(!out)return 0;
    memset(&cached[slot],0,sizeof(Entry));
    if(!saveSlot(w,slot,out))return 0;
    copy(&cached[slot],e,sizeof(Entry));
    return 1;
}
static void publish(Work*w,Entry*e,int slot){
    int irq=OSDisableInterrupts();
    if(w->serial==generation){
        copy(&ready[slot],e,sizeof(Entry));
        mask|=1u<<slot;
    }
    OSRestoreInterrupts(irq);
}
static void *allocSys(u32 n){
    u8*r=F(0x80008e84,u8*,void)();
    return r&&*(void**)(r+0x24)?F(0x80229814,void*,u32,int,void*)(n,32,*(void**)(r+0x24)):0;
}
// Reserve once on the persistent PAL RootScene MEM2 heap before menu
// scenes claim its remaining space. Only one transfer thread runs at a time.
#include "loose_bridge.h"
static Work *workspace;
static void rootEnter(u8 *root){
    void *heap=*(void**)(root+0x34);
    if(heap&&!workspace)
        workspace=F(0x80229814,void*,u32,int,void*)(sizeof(Work),32,heap);
    F(0x801a25d0,void,const char*,...)("HNS-SD workspace %d\n",workspace!=0);
    startLoose(heap);
    F(0x80543b84,void,u8*)(root);
#ifdef HNS_DOLPHIN_DIRECT
    if(workspace&&F(0x8015df4c,int,const char*)("/hns/io-test.bin")>=0){
        Work*w=workspace;
        u32 results[8] AL={0},file[35];
        Entry e;memset(&e,0,sizeof e);
        slotName(e.name,0x11717);
        w->serial=generation;w->started=tick();
        results[0]=F(0x8015df4c,int,const char*)("/hns/share-local.bin")>=0;
        results[1]=myStuff(w,e.name,0);
        if((int)results[1]>0&&mount(w,&e,11,results[1])){
            publish(w,&e,11);
            results[2]=slotSize[11];
            results[5]=mask;
            u8 *sys=F(0x80008e84,u8*,void)();
            void *pool=sys?*(void**)(sys+0x24):0;
            if(pool){
                void *out=loadSkinFile("/hns/wii/11.szs",0,pool,2,0,0,&results[3]);
                results[6]=out!=0;
                if(out)F(0x80229ee0,void,void*)(out);
            }
            mask=0;slotSize[11]=0;memset(&cached[11],0,sizeof e);
        }
        results[4]=sd("file/hns/Wii/auto.bin",w->key,96,0);
        crypto_wipe(w->key,96);
        if(!cacheOpen(file,"hnsprobe.bin",1)){
            F(0x8019b884,int,void*,void*,u32)(file,results,32);
            closeCache(file);
        }
    }
#endif
}
void WiiInstall(void){
#ifdef HNS_DOLPHIN_DIRECT
    // PAL ArchiveFile::Load / Dump / TryDump, path overload only.
    _directWriteBranch((void*)0x80518e94,loadSkinFile,true);
    _directWriteBranch((void*)0x8051913c,loadSkinFile,true);
    _directWriteBranch((void*)0x805191f0,loadSkinFile,true);
#endif
    if(*(u32*)0x808b3c5c==0x80543b84)
        _directWrite32((void*)0x808b3c5c,(u32)rootEnter);
}

// First-use enrollment for a public archive. The private IOS signature
// never leaves this worker. Use libsodium crypto_kx client receive format.
static const u8 serverPublic[32]={162,233,79,171,30,167,178,189,121,217,66,214,119,128,88,206,215,191,179,189,233,0,239,182,215,37,124,30,17,102,220,80};
static int enroll(Work*w){
    typedef struct {void *data;u32 len;} Vec;
    Vec v[3] AL;
    u8 msg[32] AL,sig[64] AL,cert[384] AL;
    u8 seed[32],input[96],keys[64],request[36],zero[64];
    int ok=0;
    memset(zero,0,64);memset(sig,0,64);
    memset(msg,0,32);copy(msg,"HNS-Plus enrollment v1",22);
    put32(msg+24,w->started);put32(msg+28,tick());
    int fd=F(0x801938f8,int,const char*,int)("/dev/es",0);
    if(fd<0)return 0;
    v[0]=(Vec){msg,32};v[1]=(Vec){sig,60};v[2]=(Vec){cert,384};
    int rc=F(0x801945e0,int,int,int,int,int,Vec*)(fd,0x30,1,2,v);
    F(0x80193ad8,int,int)(fd);
    if(rc||same(sig,zero,60)||!alive(w))goto done;
    crypto_blake2b(seed,32,sig,60);
    static const u8 basePoint[32]={9};crypto_x25519(input+32,seed,basePoint);
    copy(input+64,serverPublic,32);
    crypto_x25519(input,seed,input+64);
    if(same(input,zero,32))goto done;
    crypto_blake2b(keys,64,input,96);
    copy(request,"HNK1",4);copy(request+4,input+32,32);
    copy(w->wire,request,36);
    if(transfer(w,36)!=136||!alive(w))goto done;
    if(crypto_aead_unlock(w->key,w->wire+120,keys,w->wire,request,36,w->wire+24,96))goto done;
    ok=!same(w->key,zero,64)&&same(w->key+64,zero,8)&&same(w->key+80,zero,16);
done:
    crypto_wipe(sig,sizeof sig);crypto_wipe(cert,sizeof cert);
    crypto_wipe(seed,sizeof seed);crypto_wipe(input,sizeof input);crypto_wipe(keys,sizeof keys);
    return ok;
}
static volatile int localResult;
const char *HnsUploadStatus(void){
    static const char *reasons[]={"Stock","Missing","Too large","Read failed","Invalid SZS","Disc error"};
    int r=localResult;
    return r>=0&&r<6?reasons[r]:0;
}
void HnsUploadName(char *out){slotName(out,selection);}
static void syncRound(Work*w,u32 combo){
    char path[64] AL;
    u32 hi=owner[0],lo=owner[1];
    if(!lo||hi>255)return;
    snprintf(path,64,"file/hns/Wii/install.key");
    int automatic=sd(path,w->key,96,0)==96;
    if(!automatic&&F(0x8015df4c,int,const char*)("/hns/enroll.bin")>=0){
        if(!(login[0]|login[1]))return;
        snprintf(path,64,"file/hns/Wii/auto.bin");
        if(sd(path,w->key,96,0)!=96)return;
        u8 empty[96];memset(empty,0,96);
        if(same(w->key,empty,96)&&!enroll(w))return;
        automatic=1;
    }
    if(automatic){
        if(!(login[0]|login[1]))return;
    }else{
        snprintf(path,64,"file/hns/Wii/%08x%08x.key",hi,lo);
        if(sd(path,w->key,96,0)!=96)return;
    }
    u8*ad=w->ad;
    memset(ad,0,36);
    u64 fc=((u64)hi<<32)|lo;
    for(int i=11;i>=0;i--){ad[i]='0'+fc%10;fc/=10;}
    u64 now=F(0x801aad5c,u64,void)();
    u64 prior=*(u64*)(w->key+64);
    if(now<=prior)now=prior+1;
    *(u64*)(w->key+64)=now;
    if(sd(path,w->key,96,1)!=96)return;
    copy(ad+12,w->key+64,8);
    if(automatic){
        copy(ad+20,"USB2",4);
        copy(ad+28,w->key+72,8);
    }else put32(ad+20,w->serial);
    Entry me;memset(&me,0,sizeof me);put32(me.fc,hi);put32(me.fc+4,lo);
    slotName(me.name,combo);
    int usb=F(0x8015df4c,int,const char*)("/hns/share-usb.bin")>=0;
    int upload;
    if(usb||F(0x8015df4c,int,const char*)("/hns/share-local.bin")>=0){
        upload=myStuff(w,me.name,usb);
        if(upload<=0){
            if(w->serial==generation)localResult=-upload;
            F(0x801a25d0,void,const char*,...)("HNS skin %s local result %d\n",me.name,upload);
            upload=0;
        }
    }else if(F(0x8015df4c,int,const char*)("/hns/disc-base.bin")>=0){
        // Base may receive skins but must never read disabled My Stuff files.
        upload=0;
    }else{
        snprintf(path,64,"file/hns/Wii/send/%s",me.name);
        upload=sd(path,w->raw,MAX+1,0);
        if(upload<0||upload>MAX)upload=0;
        if(upload)copy(w->wire+24,w->raw,upload);
    }
    u8*p=w->wire+36;
    if(upload){
        if(!mount(w,&me,11,upload))return;
        publish(w,&me,11);
        memmove(p+33,w->wire+24,upload);
    }
    p[0]='U';copy(p+1,me.name,32);
    if(automatic)profileProof(p+33+upload,ad,lo);
    if(!alive(w)||exchange(w,33+upload+(automatic?32:0))!=0)return;
    u32 previous=0,downloads=0;
    while(alive(w)){
        u32 pass=scan;
        if(previous!=pass){w->started=tick();previous=pass;}
        p[0]='R';int n=exchange(w,1);
        if(n<1){pauseMs(950);continue;}
        int complete=w->wire[24]==1;n--;
        if(n<0||n>11*ROW||n%ROW)break;
        copy(w->rows,w->wire+25,n);
        // A stock switch removes the old model immediately. Retain cached
        // files for unchanged players even in a full twelve-player room.
        u32 keep=0,done=0,total=n/ROW;
        for(int j=0;j<11;j++)if(mask&(1u<<j)){
            for(int i=0;i<total;i++)if(same(w->rows[i],ready+j,ROW)){
                keep|=1u<<j;done++;break;
            }
        }
        int irq=OSDisableInterrupts();
        if(alive(w)){
            mask&=keep|(1u<<11);
            progress=(downloads<<8)|(downloads+total-done);
            waiting=!complete||done!=total;
        }
        OSRestoreInterrupts(irq);
        for(int i=0;i<total&&alive(w);i++){
            Entry*e=(Entry*)w->rows[i];
            if(!validName(e->name))continue;
            int slot=-1,found=0;
            for(int j=0;j<11;j++){
                if(mask&(1u<<j)){
                    if(same(e,ready+j,ROW))found=1;
                }else if(slot<0||same(e,cached+j,ROW))slot=j;
            }
            if(found||slot<0)continue;
            if(!same(e,cached+slot,ROW)){
                p[0]='G';copy(p+1,e->fc,8);copy(p+9,e->hash,32);
                int len=exchange(w,41);
                if(len<=0||!alive(w)||!mount(w,e,slot,len))continue;
            }
            publish(w,e,slot);
            if(alive(w)){
                done++;downloads++;
                progress=(downloads<<8)|(downloads+total-done);
            }
        }
        irq=OSDisableInterrupts();
        if(alive(w)&&complete&&done==total&&pass==scan){
            confirmed=pass;waiting=0;
        }
        OSRestoreInterrupts(irq);
        pauseMs(950);
    }
}
static void*worker(void*arg){
    u32 serial=(u32)arg,combo=selection;
    Work*w=workspace;
    if(w){
        w->serial=serial;w->started=tick();
        if(alive(w))syncRound(w,combo);
        crypto_wipe(w->key,sizeof w->key);
    }
    // An unsuccessful transfer must never acknowledge a new selection.
    return 0;
}
int WiiPending(void){return waiting||confirmed!=scan;}
void WiiReset(void){generation++;localResult=-1;mask=selection=waiting=requested=scan=confirmed=progress=0;}
void WiiSelect(u32 d,u32 k){
    u32 combo=0x10000|(d<<8)|k;
#ifdef HNS_DOLPHIN_DIRECT
    if(!selection&&!requested&&F(0x8015df4c,int,const char*)("/hns/disc-base.bin")<0)return;
#endif
    if(!workspace||selection==combo||d>=42||k>=36)return;
    if(requested!=combo){
        generation++;localResult=-1;requested=combo;waiting=1;mask=selection=progress=0;
    }
    u8*users=*(u8**)0x809c2108;
    if(!users||!users[0])return;
    if(!thread){
        thread=allocSys(0x4400);
        if(!thread)return;
        memset(thread,0,0x400);
    }
    if(*(volatile u16*)(thread+0x2c8))return;
    owner[0]=*(u32*)(users+0xb0);owner[1]=*(u32*)(users+0xb4);
    if(!owner[1]||owner[0]>255)return;
    login[0]=login[1]=0;
    u8 *save=*(u8**)0x809bd748;
    if(save){
        u32 slot=*(u16*)(save+0x36);
        if(slot<4){
            u8 *dwc=save+0x38+slot*0x93f0+0x8fb8;
            if(read32(dwc+0x1c)==owner[1]){
                login[0]=read32(dwc+0x10)&0x7ff;
                login[1]=read32(dwc+0x14);
            }
        }
    }
    selection=combo;waiting=1;
    if(F(0x801a9e84,int,void*,void*,void*,void*,u32,int,int)(thread,worker,(void*)generation,thread+0x4400,0x4000,20,1))
        F(0x801aa58c,int,void*)(thread);
    else selection=0;
}
void WiiPoll(int refresh){
    if(!requested)return;
    if(refresh)scan++;
    if(selection!=requested)WiiSelect((requested>>8)&255,requested&255);
    else if(WiiPending()&&thread&&!*(volatile u16*)(thread+0x2c8)){
        // A slow vote may outlive the background worker.
        if(refresh){selection=0;WiiSelect((requested>>8)&255,requested&255);}
    }
}
int WiiLookup(char*path){
    // Freeze the table before the game opens its first kart archive.
    generation++;
    for(int i=0;i<12;i++)if(mask&(1u<<i)){
        Entry*e=ready+i;int j;
        for(j=0;j<16;j++)if("0123456789abcdef"[e->fc[j/2]>>(j%2?0:4)&15]!=path[11+j])break;
        int n=length(e->name)-4;
        if(j==16&&n>0&&same(path+28,e->name,n)&&!path[28+n]){
            snprintf(path,64,"/hns/wii/%d.szs",i);return 1;
        }
    }
    return 0;
}
