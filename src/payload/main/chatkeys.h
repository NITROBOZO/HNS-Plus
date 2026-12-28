static void closePanel(Settings *s);
static void chatTitle(Settings *s){
    if(!s->length){setMessage(s->inputLine,22602);return;}
    for(int i=0;i<=s->length;i++)s->line[i]=s->draftChat[i];
    chatLabel(s->inputLine,s->line,0);
}
static void chatLabels(Settings *s){
    for(int i=0;i<CHAT_KEYS;i++)setMessage(s->keys[i],22610+i+50*s->shift);
}
static void chatKey(Settings *s,int key){
    if(s->page[0xc])return;
    if(key==27){closePanel(s);return;}
    if(key==13){
        if(chatSend(s->draftChat))closePanel(s);
        else setMessage(s->inputLine,!chat.peers?22603:!s->length?22602:22604);
        return;
    }
    if(key==1){s->shift^=1;chatLabels(s);return;}
    if(key==8 && s->length)s->length--;
    if(key>=32 && key<=126 && s->length<CHAT_MAX)s->draftChat[s->length++]=key;
    s->draftChat[s->length]=0;
    chatTitle(s);
}
static void chatClick(Settings *s,u32 i){
    static const char keys[]="1234567890qwertyuiopasdfghjkl!zxcvbnm,.?\001 '-:/@\010\033\015";
    if(i>=CHAT_KEYS)return;
    int k=keys[i];
    if(s->shift && k>='a' && k<='z')k-=32;
    chatKey(s,k);
}
