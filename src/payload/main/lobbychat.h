#pragma once
#include "screentext.h"
enum { CHAT=9, CHAT_MAX=24, CHAT_KEYS=50, CHAT_STRING=22600 };
typedef struct {
    u8 seq,end,done;
    u16 mask;
    u32 last;
    u8 text[CHAT_MAX+2];
} ChatPeer;
enum { CHAT_QUEUE=8, CHAT_LOCAL_EVENT=0x04ffff00 };
typedef struct {
    u8 aid;
    u16 text[CHAT_MAX+1];
} ChatLine;
typedef struct {
    u8 active,seq,parts,left[12],out[CHAT_MAX+2];
    u32 tick,group,peers,cooldown;
    ChatPeer rx[12];
    ChatLine lines[CHAT_QUEUE],pending;
    u16 speech[CHAT_MAX+1];
    u8 head,count,queued;
    u32 lastRoom[12],progress[12];
    u8 repeats[12];
} LobbyChat;
static LobbyChat chat;
static volatile u32 HnsChatInput[35];
static u8 *chatNet(void){
    u8 *net=*(u8**)0x809c20d8;
    if(!net || WORD(net,0x291c)>1)return 0;
    return net+WORD(net,0x291c)*0x58;
}
static void chatClear(void){
    u8 seq=chat.seq;
    for(u32 i=0;i<sizeof(chat);i++)((u8*)&chat)[i]=0;
    chat.seq=seq;
    HnsChatInput[0]=0;
}
static void chatPeers(void){
    u8 *n=chatNet();
    u32 group=n?WORD(n,0x50):0;
    if(chat.group!=group){chatClear();chat.active=1;chat.group=group;}
    chat.peers=n && n[0x59]<12?WORD(n,0x48)&0xfff&~(1u<<n[0x59]):0;
    for(int i=0;i<12;i++)if(!(chat.peers>>i&1)){
        chat.left[i]=0;
        chat.lastRoom[i]=chat.repeats[i]=0;
        chat.rx[i].seq=0;
        chat.rx[i].last=0;
    }
}
static void announce(int aid,const u8 *msg){
    if(aid<0 || aid>=12 || !*msg || chat.count==CHAT_QUEUE)return;
    ChatLine *line=&chat.lines[(chat.head+chat.count++)%CHAT_QUEUE];
    line->aid=aid;
    int i=0;
    for(;i<CHAT_MAX && msg[i];i++)line->text[i]=msg[i];
    line->text[i]=0;
}
// The local FriendRoomManager display queue holds {ROOM word, sender AID,
// local AID, padding}. The marker stays local and never enters ROOM export.
static void chatPump(u8 *mgr){
    if(!mgr || !chat.count || mgr[0x2a40] || mgr[0x2af0] ||
       WORD(mgr,0x2bf8) || WORD(mgr,0x2aec)<180)return;
    u8 *net=chatNet();
    if(!net || net[0x59]>=12)return;
    ChatLine *line=&chat.lines[chat.head];
    chat.head=(chat.head+1)%CHAT_QUEUE;
    chat.count--;
    u8 aid=line->aid;
    if(aid!=net[0x59] && !(chat.peers>>aid&1))return;
    if(!FN(0x805fa930,void*,u8*,u32)(mgr+0x2a44,2*aid))return;
    for(int i=0;i<=CHAT_MAX;i++)chat.pending.text[i]=line->text[i];
    chat.queued=1;
    WORD(mgr,0x2b08)=CHAT_LOCAL_EVENT;
    mgr[0x2b0c]=aid;
    mgr[0x2b0d]=net[0x59];
    WORD(mgr,0x2bf8)=1;
}
static u32 chatBmg(u32 *packet,u32 arg){
    if(*packet!=CHAT_LOCAL_EVENT)return FN(0x805dacb0,u32,u32*,u32)(packet,arg);
    if(!chat.queued)return 22601;
    chat.queued=0;
    for(int i=0;i<=CHAT_MAX;i++)chat.speech[i]=chat.pending.text[i];
    return CHAT_STRING;
}
static void chatBubble(u8 *window,u32 id,screenText *info){
    if(id==CHAT_STRING)info->strings[0]=chat.speech;
    FN(0x8063ddb4,void,u8*,u32,void*)(window,id,info);
}
static int chatSend(const u8 *msg){
    u8 *n=chatNet();
    chatPeers();
    if(!n || !chat.active || chat.tick<chat.cooldown || !chat.peers)return 0;
    while(*msg==' ')msg++;
    if(!*msg)return 0;
    // One disconnected or stalled destination must not lock the composer.
    // Time since the last fragment, not total time for a large room.
    for(int i=0;i<12;i++)
        if(chat.left[i]>chat.parts && chat.tick-chat.progress[i]<600)return 0;
    int len=0;
    while(len<CHAT_MAX && msg[len]){chat.out[len]=msg[len];len++;}
    chat.out[len]=chat.out[len+1]=0;
    chat.parts=len/2+1;
    chat.seq=chat.seq%15+1;
    for(int i=0;i<12;i++){
        chat.left[i]=(chat.peers>>i&1)?chat.parts*2:0;
        chat.progress[i]=chat.tick;
    }
    chat.cooldown=chat.tick+150;
    announce(n[0x59],chat.out);
    return 1;
}
// Two seven-bit glyphs per idle ROOM slot. Never overwrite control traffic.
static int chatAid(void *slot,u32 off){
    u8 *handler=*(u8**)0x809c20e0;
    u32 d=(u32)slot-(u32)handler-off;
    if(!chat.active || !handler || d>=48 || d%4 || !(chat.peers>>(d/4)&1))return -1;
    return d/4;
}
static void chatExport(void *holder,u32 *src,u32 size){
    int i=chatAid(src,8);
    u32 frame;
    // Guests keep broadcasting JOIN (03 00 00 01) until another event.
    // Preserve the first three copies of each new event per destination.
    // Only borrow redundant lobby announcements, never START or unknown types.
    int idle=0;
    if(i>=0 && size==4){
        if(chat.lastRoom[i]!=*src){
            chat.lastRoom[i]=*src;
            chat.repeats[i]=0;
        }
        u32 type=*src>>24;
        idle=!*src || ((type==2 || type==3 || type==4) && chat.repeats[i]>=3);
        if(chat.repeats[i]<3)chat.repeats[i]++;
    }
    if(idle && chat.left[i]){
        chat.progress[i]=chat.tick;
        int j=(2*chat.parts-chat.left[i]--)%chat.parts;
        frame=0x8080|(chat.seq<<20)|(j<<16)|(chat.out[2*j]<<8)|chat.out[2*j+1];
        src=&frame;
    }
    FN(0x8065a34c,void,void*,u32*,u32)(holder,src,size);
}
static void chatReceive(int i,u32 f){
    ChatPeer *r=&chat.rx[i];
    int seq=f>>20,j=f>>16&15,a=f>>8&127,b=f&127;
    if(!seq || j>CHAT_MAX/2 || (!a && b) || (j==CHAT_MAX/2 && a) ||
       (a && (a<32 || a>126)) || (b && (b<32 || b>126)))return;
    if(seq!=r->seq){
        if(r->seq && (seq+15-r->seq)%15>7 && chat.tick-r->last<1800)return;
        r->seq=seq;r->end=0;r->mask=0;r->done=0;
    }
    if(r->done || (r->mask>>j&1))return;
    r->text[2*j]=a;r->text[2*j+1]=b;
    r->mask|=1u<<j;
    if(!b)r->end=j+1;
    if(r->end && (r->mask&((1u<<r->end)-1))==((1u<<r->end)-1)){
        r->done=1;
        if(!r->text[0] || (r->last && chat.tick-r->last<90))return;
        r->last=chat.tick;
        announce(i,r->text);
    }
}
static void *chatImport(u32 *dst,u32 *src,u32 size){
    if(size==4 && (*src&0xff008080)==0x8080 && (*src>>20)){
        int i=chatAid(dst,0x38);
        // The game compares this slot with its last processed ROOM word.
        // Clearing it would replay JOIN or the previous preset after chat.
        if(i>=0)chatReceive(i,*src);
        else *dst=0;
    }else FN(0x80005f34,void,void*,void*,u32)(dst,src,size);
    return dst;
}
static void chatLabel(u8 *target,u16 *str,int title){
    screenText info;
    screenText_construct(&info);
    info.strings[0]=str;
    FN(title?0x807e987c:0x8063ddb4,void,u8*,u32,void*)(target,CHAT_STRING,&info);
}


