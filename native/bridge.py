from elftools.elf.elffile import ELFFile
from pathlib import Path
src=Path('C:/HNSP/Stage210/HNS-Plus/runtime/src/friend_code_keyboard.cpp').read_text()
sym=ELFFile(open('chat/qol-native/bin/HideNSeekP.o','rb')).get_section_by_name('.symtab')
addr=sym.get_symbol_by_name('HnsChatInput')[0]['st_value']
src=src.replace('std::atomic_bool g_pageFocused', '''std::atomic_bool g_chatFocused{false};
constexpr uint32_t chatInput = ADDRESS;
static int chatKey(const SDL_KeyboardEvent& e) {
    if (e.mod & (SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI)) return 0;
    if (e.key == SDLK_BACKSPACE) return 8;
    if (e.repeat) return 0;
    if (e.key == SDLK_RETURN || e.key == SDLK_KP_ENTER) return 13;
    if (e.key == SDLK_ESCAPE) return 27;
    int k = e.key;
    bool shift = (e.mod & SDL_KMOD_SHIFT) != 0;
    if (k >= 'a' && k <= 'z' && shift != !!(e.mod & SDL_KMOD_CAPS)) k -= 32;
    if (shift) {
        constexpr char plain[] = "1234567890-=[];,./";
        constexpr char upper[] = "!@#$%^&*()_+{}:<>?";
        for (size_t i=0; i+1<sizeof(plain); ++i) if (k==plain[i]) return upper[i];
    }
    return k>=32 && k<=126 ? k : 0;
}
std::atomic_bool g_pageFocused'''.replace('ADDRESS',hex(addr)))
src=src.replace('if (IsPaste(ev->sdl.key))', '''if (g_chatFocused.load()) {
            if (int c = chatKey(ev->sdl.key)) keys.push_back(256+c);
        } else if (IsPaste(ev->sdl.key))''')
src=src.replace('g_pageFocused.store(focused,','''const bool chat = page && Memory::Read32(chatInput)==0x484e5343 &&
        Memory::Read32(chatInput+4)==page && Memory::Read32(page+kPageStateOffset)==kPageStateActive;
    g_chatFocused.store(chat);
    g_pageFocused.store(focused || chat,''')
src=src.replace('    if (!focused || InputBindings::InputBlocked())','''    if (chat && !InputBindings::InputBlocked()) {
        uint32_t count=Memory::Read32(chatInput+8);
        for (int k : keys) if (k>256 && count<32) {
            Memory::Write32(chatInput+12+4*count,k-256);
            ++count;
        }
        Memory::Write32(chatInput+8,count);
        return;
    }
    if (!focused || InputBindings::InputBlocked())''').replace('        Type(ctx, page, key);','        if (key<256) Type(ctx, page, key);')
Path('chat/friend_code_keyboard.cpp').write_text(src)
