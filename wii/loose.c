/* PAL loose patches. Compiled separately as position-independent PowerPC code.
 * The boot file table is immutable after Riivolution builds it. No directory
 * enumeration on IOS and no dependency on a desktop patch generator. */
typedef unsigned int U;
typedef unsigned char B;
typedef struct {U name,off,size;} Node;
typedef struct {void *v,*mount; B *data; U size; void *heap;} Archive;
typedef struct {U id,off,size,wave,ws;} Item;
typedef struct {U count,path,off,size,wave,ws;} Group;
#define FN(a,r,...) ((r(*)(__VA_ARGS__))(a))
#define FST (*(Node * volatile *)0x80000038)
#define UP(n) (((n)+31u)&~31u)
#define MAXFILE (8u<<20)
#define DIR(n) ((n).name>>24)
#define NAME(n) ((n).name&0xffffff)
static void *alloc(U n,void *heap){return FN(0x80229814,void*,U,int,void*)(n,32,heap);}
static void release(void *p){if(p)FN(0x80229ee0,void,void*)(p);}
static void copy(void *d,const void *s,U n){FN(0x80005f34,void,void*,const void*,U)(d,s,n);}
static void flush(void *d,U n){FN(0x801a162c,void,void*,U)(d,n);}
static int readFile(U id,B *out,U n){
    U fd[16];
    if(!FN(0x8015e254,int,U,void*)(id,fd))return 0;
    int ok=fd[13]==n && FN(0x8015e834,int,void*,void*,U,U,int)(fd,out,UP(n),0,2)>=(int)n;
    FN(0x8015e568,int,void*)(fd);
    return ok;
}
static U lower(U c){return c>='A'&&c<='Z'?c+32:c;}
static int eq(const char *a,const char *b){
    while(*a && lower(*a)==lower(*b)){a++;b++;}
    return !*a&&!*b;
}
static const char *after(const char *s,char c){
    const char *r=s;
    while(*s)if(*s++==c)r=s;
    return r;
}
static int num(const char **s){
    const char *p=*s;
    U n=0;
    while(*p>='0'&&*p<='9'){if(n>99999)return -1;n=n*10+*p++-'0';}
    if(p==*s)return -1;
    *s=p;return n;
}
static int priority(const char **s){
    const char *t=*s;
    int n=num(&t);
    if(n<0||*t!='.')return 1000;
    *s=t+1;return n>1000?1000:n;
}
static U be(const B *p){return (U)p[0]<<24|(U)p[1]<<16|(U)p[2]<<8|p[3];}
static void put(B *p,U x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static U len(const char *s){U n=0;while(s[n])n++;return n;}
static int folder(const char *path){
    int i=FN(0x8015df4c,int,const char*)(path);
    Node *fs=FST;
    return fs&&i>0&&(U)i<fs->size&&DIR(fs[i])&&fs[i].size<=fs->size?i:0;
}
typedef struct {U id,size;const B *mem;} Source;
typedef struct {Source src;int rank,del;char name[192];} Edit;
typedef struct Bundle {struct Bundle *next;U size;B bytes[0];} Bundle;
typedef struct {void *heap;Bundle *list;Edit *ed;U count,used;int bad;} Mods;
#define MAXED 1024
#define MAXBUNDLE (4u<<20)
static int load(Source f,B *p){
    if(f.mem){copy(p,f.mem,f.size);return 1;}
    return readFile(f.id,p,f.size);
}
static void drop(Mods *m){
    while(m->list){Bundle *b=m->list;m->list=b->next;release(b);}
    release(m->ed);
}
static int yaz(const B *s,U size,B *out,U n){
    U p=16,j=0;
    while(j<n){
        if(p>=size)return 0;
        U bits=s[p++];
        for(U mask=128;mask&&j<n;mask>>=1){
            if(p>=size)return 0;
            if(bits&mask){out[j++]=s[p++];continue;}
            if(size-p<2)return 0;
            U a=s[p++],dist=((a&15)<<8)+s[p++]+1,k=a>>4;
            if(!k){if(p>=size)return 0;k=18+s[p++];}else k+=2;
            if(dist>j||k>n-j)return 0;
            while(k--){out[j]=out[j-dist];j++;}
        }
    }
    return 1;
}
static int safe(const char *s){
    U k=0;
    for(;;s++){
        if(*s==':'||*s==92)return 0;
        if(!*s||*s=='/'){
            if(!k||(k==1&&s[-1]=='.')||(k==2&&s[-1]=='.'&&s[-2]=='.'))return 0;
            if(!*s)return 1;
            k=0;
        }else k++;
    }
}
static void add(Mods *m,const char *path,Source src,int rank,int sound){
    U n=len(path);if(!n||n>=192)return;
    int del=!sound&&n>7&&eq(path+n-7,".delete");
    if(del)n-=7;
    if(!n||(!src.size&&!del))return;
    if(m->count==MAXED){m->bad=1;return;}
    if(!m->count||(m->count>=32&&!(m->count&(m->count-1)))){
        Edit *ed=alloc((m->count?m->count*2:32)*sizeof(Edit),m->heap);
        if(!ed){m->bad=1;return;}
        if(m->count)copy(ed,m->ed,m->count*sizeof(Edit));
        release(m->ed);m->ed=ed;
    }
    Edit *e=m->ed+m->count;
    copy(e->name,path,n);e->name[n]=0;
    const char *x=after(e->name,'.');
    if(!safe(e->name)||eq(x,"kcl")||eq(x,"kmp")||eq(x,"slt"))return;
    e->src=src;e->rank=rank;e->del=del;m->count++;
}
typedef struct {Node *t;U n;char *str;U size;} Tree;
static int parse(Tree *a,B *data,U size){
    if(size<44||size>(32u<<20)||be(data)!=0x55aa382d)return 0;
    U offset=be(data+4),start=be(data+12);
    if(offset<32||(offset&3)||start>size||offset>start||start-offset<12)return 0;
    Node *t=(Node*)(data+offset);U n=t->size;
    if(!DIR(*t)||!n||n>16384||n>(start-offset)/12)return 0;
    char *str=(char*)(t+n);
    U bytes=start-offset-n*12;
    U stack[24],d=0;
    for(U i=1;i<n;i++){
        while(d&&i>=t[stack[d-1]].size)d--;
        U p=NAME(t[i]),j=p;
        if(p>=bytes)return 0;
        while(j<bytes&&str[j]&&j-p<192)j++;
        if(j>=bytes||str[j]||p==j)return 0;
        if(DIR(t[i])){
            if(d==24||t[i].size<=i||t[i].size>(d?t[stack[d-1]].size:n))return 0;
            stack[d++]=i;
        }else if(t[i].off>size||t[i].size>size-t[i].off)return 0;
    }
    *a=(Tree){t,n,str,bytes};return 1;
}
static void bundle(Mods *m,U id,int rank,int sound){
    U n=FST[id].size;
    if(n<44||n>MAXBUNDLE)return;
    B *in=alloc(UP(n),m->heap);
    if(!in){m->bad=1;return;}
    if(!readFile(id,in,n)){m->bad=1;release(in);return;}
    int packed=be(in)==0x59617a30;
    U size=packed?be(in+4):n;
    if(size<44||size>MAXBUNDLE-m->used){release(in);m->bad=1;return;}
    Bundle *b=alloc(sizeof(Bundle)+size,m->heap);
    if(!b){release(in);m->bad=1;return;}
    int ok=1;
    if(packed)ok=yaz(in,n,b->bytes,size);else copy(b->bytes,in,n);
    release(in);
    Tree a;if(!ok||!parse(&a,b->bytes,size)){release(b);return;}
    b->next=m->list;m->list=b;m->used+=size;
    U dirs[24],depth=0;
    for(U i=1;i<a.n&&!m->bad;i++){
        while(depth&&i>=a.t[dirs[depth-1]].size)depth--;
        if(DIR(a.t[i])){dirs[depth++]=i;continue;}
        char path[192];U j=0;
        for(U k=0;k<=depth;k++){
            const char *s=a.str+NAME(a.t[k<depth?dirs[k]:i]);
            if(k<depth&&eq(s,"."))continue;
            while(*s&&j<190)path[j++]=*s++;
            if(j>=190)break;
            if(k<depth)path[j++]='/';
        }
        if(j>=190)continue;
        path[j]=0;
        add(m,path,(Source){0,a.t[i].size,b->bytes+a.t[i].off},rank,sound);
    }
}
static int audioExt(const char *e){
    if(lower(*e)=='b')e++;
    return eq(e,"rwsd")||eq(e,"rbnk")||eq(e,"rseq")||eq(e,"rwav");
}
static void scan(Mods *m,int root,const char *tag,int sound,int base){
    if(!root)return;
    Node *fs=FST;
    const char *names=(const char*)(fs+fs->size);
    U stack[16],depth=0;
    for(U i=root+1;i<fs[root].size&&!m->bad;i++){
        while(depth&&i>=fs[stack[depth-1]].size)depth--;
        if(DIR(fs[i])){
            if(depth==16)return;
            stack[depth++]=i;continue;
        }
        if(fs[i].size>MAXFILE)continue;
        const char *s=names+NAME(fs[i]),*ext=after(s,'.');
        if(ext==s)continue;
        if(eq(ext,"szs")){
            const char *p=ext-1;
            while(p>s&&p[-1]!='.')p--;
            if(p<=s+1)continue;
            const char *t=tag;
            while(p<ext-1&&*t&&lower(*t)==lower(*p)){p++;t++;}
            if(!*t&&p==ext-1)bundle(m,i,base+priority(&s),sound);
            continue;
        }
        if(sound){
            if(audioExt(ext))add(m,s,(Source){i,fs[i].size,0},base+1000,1);
            continue;
        }
        if(!eq(ext,tag))continue;
        int rank=priority(&s);
        char path[192];U j=0;
        for(U d=0;d<depth;d++){
            const char *p=names+NAME(fs[stack[d]]);
            while(*p&&j<190)path[j++]=*p++;
            if(j>=190)break;
            path[j++]='/';
        }
        while(s<ext-1&&j<190){
            char c=*s++;if(c!='[')path[j++]=c==']'?'/':c;
        }
        if(j>=190)continue;
        path[j]=0;add(m,path,(Source){i,fs[i].size,0},rank,0);
    }
}

// The original directory order is preserved. New children are linked to
// their parent and serialized depth-first, so directory end indices stay valid.
typedef struct {const char *name;U parent,child,last,next,idx;Source src;int rank,dir;} Entry;
static void linkNode(Entry *a,U i,U p,const char *name,int dir){
    a[i]=(Entry){name,p,0,0,0,0,{0,0,0},1002,dir};
    if(!i)return;
    if(a[p].last)a[a[p].last].next=i;else a[p].child=i;
    a[p].last=i;
}
static U find(Entry *a,U p,const char *s){
    for(U i=a[p].child;i;i=a[i].next)if(eq(a[i].name,s))return i;
    return 0;
}
static void replace(Entry *node,Edit *e){
    if(node->dir||node->rank<e->rank)return;
    node->rank=e->rank;
    node->src=e->del?(Source){0,0,0}:e->src;
}
static void rebuild(Archive *a,Tree *t,Mods *m){
    U max=t->n+m->count+512;
    Entry *v=alloc(max*sizeof(Entry),a->heap);if(!v)return;
    U parent=0,count=t->n;
    linkNode(v,0,0,"",1);
    for(U i=1;i<count;i++){
        while(parent&&i>=t->t[parent].size)parent=v[parent].parent;
        Node x=t->t[i];
        linkNode(v,i,parent,t->str+NAME(x),DIR(x));
        if(DIR(x))parent=i;
        else v[i].src=(Source){0,x.size,a->data+x.off};
    }
    U root=v[0].child;
    if(!root||!v[root].dir||!eq(v[root].name,"."))root=0;
    for(U j=0;j<m->count;j++){
        Edit *e=m->ed+j;char *s=e->name;U p=root;
        if(after(s,'/')==s){
            int matched=0;
            for(U k=1;k<count;k++)if(!v[k].dir&&eq(v[k].name,s)){
                replace(v+k,e);matched=1;
            }
            if(matched)continue;
        }
        for(;;){
            char *end=s;while(*end&&*end!='/')end++;
            int dir=*end!=0;*end=0;
            U i=find(v,p,s);
            if(!i){
                if(count>=max)goto done;
                if(e->del&&dir)break;
                i=count++;linkNode(v,i,p,s,dir);
            }
            if(!dir){replace(v+i,e);break;}
            if(!v[i].dir)break;
            p=i;s=end+1;
        }
    }
    U nodes=0,strings=0,total=0;
    for(U i=0;i<count;i++){
        if(!v[i].dir&&!v[i].src.id&&!v[i].src.mem)continue;
        nodes++;strings+=len(v[i].name)+1;total+=UP(v[i].src.size);
        if(total>a->size+(2u<<20))goto done;
    }
    U head=nodes*12+strings,pos=UP(32+head),size=pos+total;
    if(size>a->size+(2u<<20)||nodes>16384)goto done;
    B *next=alloc(size+64,a->heap);if(!next)goto done;
    copy(next,a->data,32);
    put(next+4,32);put(next+8,head);put(next+12,pos);
    Node *out=(Node*)(next+32);char *pool=(char*)(out+nodes);
    U i=0,k=0,j=0;
    for(;;){
        Entry *x=v+i;
        if(x->dir||x->src.id||x->src.mem){
            x->idx=k;
            U l=len(x->name)+1;
            copy(pool+j,x->name,l);
            if(x->dir)out[k++]=(Node){0x1000000|j,v[x->parent].idx,0};
            else {
                if(!load(x->src,next+pos)){release(next);goto done;}
                out[k++]=(Node){j,pos,x->src.size};pos+=UP(x->src.size);
            }
            j+=l;
        }
        if(x->child){i=x->child;continue;}
        for(;;){
            if(v[i].dir)out[v[i].idx].size=k;
            if(!i)goto finish;
            if(v[i].next){i=v[i].next;break;}
            i=v[i].parent;
        }
    }
finish:
    if(pos!=size||nodes!=k||strings!=j){release(next);goto done;}
    flush(next,size);
    B *old=a->data;a->data=next;a->size=size;release(old);
done:release(v);
}
static void archive(Archive *a,const char *path){
    int root=folder("/hns/patches");
    if(!root||!path||!a->heap||!a->data)return;
    char tag[80];U j=0;
    const char *s=after(path,'/');
    while(*s&&*s!='.'&&j<79)tag[j++]=*s++;
    tag[j]=0;if(!j)return;
    Mods m={.heap=a->heap};
    scan(&m,root,tag,0,0);
    Tree t;
    if(!m.bad&&m.count&&parse(&t,a->data,a->size))rebuild(a,&t,&m);
    drop(&m);
}

typedef struct {B *file,*wave;} Slot;
// The DVD table cannot change during a boot. A compact membership filter
// avoids decompressing every revo_kart bundle for unrelated sound groups.
typedef struct {U ids[32],labels[32];U flags;} Filter;
typedef struct {Slot slots[1024];U used;Filter *filter;} Cache;
_Static_assert(sizeof(Cache)<=8192+32,"bridge allocation");
static U labelKey(const char *s){
    U h=0;
    while(*s&&*s!='.')h=h*33+lower(*s++);
    return h&1023;
}
static void remember(Mods *m,Cache *cache,U local){
    if(cache->filter||m->bad||!m->list)return;
    Filter *f=alloc(sizeof(Filter),m->heap);if(!f)return;
    FN(0x80005f84,void,void*,int,U)(f,0,sizeof(Filter));
    f->flags=local;
    for(U i=0;i<m->count;i++){
        const char *s=after(m->ed[i].name,'/');
        int id=num(&s);
        if(id>=0&&id<1024)f->ids[id/32]|=1u<<(id&31);
        else if(id<0){
            U key=labelKey(s);
            f->labels[key/32]|=1u<<(key&31);
        }
    }
    cache->filter=f;
}
static int relevant(Filter *f,U local,void **ar,U group,U count,const char *label){
    if(!f||f->flags!=local)return 1;
    if(label){
        U key=labelKey(label);
        if(f->labels[key/32]&(1u<<(key&31)))return 1;
    }
    for(U i=0;i<count;i++){
        Item it;
        if(FN(0x8009dfd0,int,void*,U,U,Item*)(ar,group,i,&it)&&it.id<1024&&
           (f->ids[it.id/32]&(1u<<(it.id&31))))return 1;
    }
    return 0;
}

// A wave is addressed by its zero-based RWAR entry, not by the sound
// event number. Numeric prefixes on sound files are BRSAR file IDs.
static Edit *choose(Mods *m,const char *label,U id,const char *ext,int index){
    Edit *best=0;int rank=0x7fffffff;
    for(U i=0;i<m->count;i++){
        Edit *e=m->ed+i;
        const char *s=after(e->name,'/'),*x=after(s,'.');
        if(x==s||(!eq(x,ext)&&!eq(x,ext+1)))continue;
        int n=num(&s),r=e->rank*2;
        if(n<0){
            if(!label)continue;
            const char *p=label;
            while(*p&&lower(*s)==lower(*p)){s++;p++;}
            if(*p)continue;
            r++;
        }else if((U)n!=id)continue;
        if(*s!='.'&&*s!=' '&&*s!='_')continue;
        if(index>=0){
            s++;if(num(&s)!=index||(*s!='.'&&*s!=' '&&*s!='_'))continue;
        }else if(*s=='.'&&s+1<x&&s[1]>='0'&&s[1]<='9')continue;
        if(r<=rank){best=e;rank=r;}
    }
    return best;
}
static int validWave(const B *p,U n){
    if(n<32||be(p)!=0x52574156||be(p+8)!=n||p[4]!=254||p[5]!=255)return 0;
    for(U i=16;i<=24;i+=8){
        U off=be(p+i),size=be(p+i+4);
        if(off<32||off>n||size<8||size>n-off||be(p+off)!=(i==16?0x494e464f:0x44415441))return 0;
    }
    return 1;
}
static B *samples(Mods *m,const char *label,U id,const B *src,U limit,U *size){
    if(!src||limit<44||be(src)!=0x52574152)return 0;
    U end=be(src+8),table=be(src+16),data=be(src+24);
    if(end>limit||data>end||data<44||end-data<32||table<32||table>data-12||
       be(src+table)!=0x5441424c||be(src+data)!=0x44415441)return 0;
    if(data&31)return 0;
    U count=be(src+table+8),bytes=data+32;
    if(!count||count>(data-table-12)/12||count>4096)return 0;
    Edit **new=alloc(sizeof(Edit*)*count,m->heap);if(!new)return 0;
    int changed=0;B *dest=0;
    for(U i=0;i<count;i++){
        const B *row=src+table+12+i*12;
        U off=be(row+4),n=be(row+8);
        if(row[0]!=1||off<32||off>end-data||n>end-data-off)goto fail;
        new[i]=choose(m,label,id,"brwav",i);
        if(new[i]){n=new[i]->src.size;changed=1;}
        if(n>MAXBUNDLE||bytes>MAXBUNDLE-UP(n))goto fail;
        bytes+=UP(n);
    }
    if(!changed)goto fail;
    dest=alloc(UP(bytes),m->heap);if(!dest)goto fail;
    copy(dest,src,data+32);put(dest+8,bytes);put(dest+28,bytes-data);put(dest+data+4,bytes-data);
    U pos=data+32;
    for(U i=0;i<count;i++){
        B *row=dest+table+12+i*12;
        U off=be(row+4),n=be(row+8);
        if(new[i]){
            n=new[i]->src.size;
            if((pos&31)||!load(new[i]->src,dest+pos)||!validWave(dest+pos,n))goto fail;
        }else copy(dest+pos,src+data+off,n);
        put(row+4,pos-data);put(row+8,n);pos+=UP(n);
    }
    *size=bytes;release(new);return dest;
fail:release(new);release(dest);return 0;
}
static void sound(void **loader,U group,B *files,B *waves,U local,void *heap,Cache *cache){
    void **ar=loader[6];Group g;
    if(!ar||!FN(0x8009dfc0,int,void*,U,Group*)(ar,group,&g)||g.count>4096)return;
    const char *label=ar[1]?FN(0x8009f260,const char*,void*,U)(ar[1],group):0;
    if(!relevant(cache->filter,local,ar,group,g.count,label))return;
    Mods m={.heap=heap};
    scan(&m,folder("/hns/patches"),"revo_kart",1,0);
    if(local){
        scan(&m,folder("/hns/local"),"revo_kart",1,2000);
        scan(&m,folder("/hns/mystuff"),"revo_kart",1,4000);
    }
    remember(&m,cache,local);
    int hasSamples=0;
    for(U i=0;i<m.count;i++){
        const char *ext=after(m.ed[i].name,'.');
        if(eq(ext,"brwav")||eq(ext,"rwav"))hasSamples=1;
    }
    for(U k=0;k<g.count&&m.count&&!m.bad;k++){
        Item it;
        if(!FN(0x8009dfd0,int,void*,U,U,Item*)(ar,group,k,&it))continue;
        if(it.off>g.size||it.size>g.size-it.off||it.size<32||it.wave>g.ws||it.ws>g.ws-it.wave)continue;
        if(it.id>=1024||cache->slots[it.id].file||cache->slots[it.id].wave)continue;
        B *dst=files+it.off;
        U magic=be(dst);
        const char *ext=magic==0x52575344?"brwsd":magic==0x52424e4b?"brbnk":magic==0x52534551?"brseq":0;
        if(!ext)continue;
        Edit *e=choose(&m,label,it.id,ext,-1);
        B *src=0,*built=0,*wave=0,*orig=waves&&it.ws?waves+it.wave:0;
        U n=0,size=0,ws=0;
        if(e){
            n=e->src.size;if(n<32||n>MAXBUNDLE)continue;
            src=alloc(UP(n),heap);if(!src)continue;
            if(!load(e->src,src)||be(src)!=magic||src[4]!=0xfe||src[5]!=0xff)goto cleanup;
            size=be(src+8);
            if(size<32||size>n)goto cleanup;
            for(U pos=UP(size);pos+32<=n;pos+=32){
                if(be(src+pos)==0x52574152){
                    wave=src+pos;ws=be(wave+8);
                    if(ws<32||ws>n-pos)goto cleanup;
                    break;
                }
            }
            if(n>UP(size)&&!wave)goto cleanup;
        }
        if(hasSamples){
            built=samples(&m,label,it.id,wave?wave:orig,wave?ws:it.ws,&ws);
            if(built)wave=built;
        }
        if(!src&&!built)continue;
        if(size>it.size||(ws&&(!orig||ws>it.ws))){
            U cost=UP(n)+(built?UP(ws):0);
            if(cost>2097152-cache->used)goto cleanup;
            cache->used+=cost;
            if(src)flush(src,n);
            if(built)flush(built,ws);
            cache->slots[it.id].wave=wave;
            cache->slots[it.id].file=src;
            continue;
        }
        if(src){copy(dst,src,size);flush(dst,size);}
        if(ws){copy(orig,wave,ws);flush(orig,ws);}
cleanup:release(built);release(src);
    }
    drop(&m);
}

__attribute__((section(".entry"))) void run(void *obj,U arg,B *data,B *waves,U local,void *heap,Cache *cache){
    if(data)sound(obj,arg,data,waves,local,heap,cache);
    else archive(obj,(const char*)arg);
}

__attribute__((visibility("hidden"))) void *memset(void *dst,int value,U n){
    FN(0x80005f84,void,void*,int,U)(dst,value,n);return dst;
}
