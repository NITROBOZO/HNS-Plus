static void openChat(u8 *p,u8 *b,u32 hud){
    if(current && current->keys && WORD(b,0x240)==6){
        chat.active=1;
        chatPeers();
        openPanel(p,CHAT);
    }
}
static void roomUpdate(u8 *p){
    // FriendRoom pushes dialog 0x4d immediately on host loss. Defer that
    // push until deactivation has restored the lobby and popped our page.
    Settings *s=current;
    if(s && s->parent==p && s->context==LOBBY && roomClosing(s)){
        dismissRoomPanel(s);
        return;
    }
    FN(0x805d8508,void,u8*)(p);
    if(WORD(p,8)!=4 || p[0xc])return;
    // BOZO WFC may replace OnActivate after the payload is installed.
    if(!chat.active){chat.active=1;previewPending=1;}
    chat.tick++;
    chatPeers();
    if(current && !current->parent && getPage(current,LOBBY)==p)
        chatPump(getPage(current,0x9c));
}
static void roomExit(u8 *p){
    chatClear();
    FN(0x805d84fc,void,u8*)(p);
}
