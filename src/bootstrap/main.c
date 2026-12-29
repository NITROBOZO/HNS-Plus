#include "common.h"
#include "loader.h"

// External functions and data (made in ASM to prevent random unnecessary zeroes)
loaderFunctions funcs[4];
extern char filename[];
void* StartFunc;
void ThirtyFPS1();
int regionCheck();

// This function loads all the codes that HNS uses after StaticR has loaded
void readPayload() {

	// Get region
	int region = regionCheck();

	// Compose filename (this is never run again so we can be cheeky and avoid using sprintf)
	filename[14] = funcs[region].letter;

	// Open the file
	DVDHandle fd;
	char *path = filename;
#ifdef HNS_AUTO_PLATFORM
    // PAL standalone Riivolution only. HBC and managed builds keep their own loader.
    if (region == 0) {
        static char device[32] __attribute__((aligned(32))) = "/dev/dolphin";
        int ios = ((int (*)(const char*,int))0x801938f8)(device, 0);
        if (ios >= 0) {
            ((int (*)(int))0x80193ad8)(ios);
            path = "/hns/Dolphin.bin";
        }
    }
#endif
    bool ret = funcs[region].DVDOpen(path, &fd);

	// Failsafe
	if (!ret) {
		u32 fataltextcolor = 0xFFFFFFFF;
		u32 fatalbackcolor = 0;
		funcs[region].OSFatal(&fataltextcolor, &fatalbackcolor, "Could not find Hide and Seek payload.\nPlease check that your installation is correct.");
	}

	// Read the file (destination must be aligned by 32!)
	#ifdef HNS_AUTO_PLATFORM
    if (!ret) return;
    int bytes = fd.length;
    int got = bytes > 0 && bytes <= 0x18000 && !(bytes & 31)
        ? funcs[region].DVDReadPrio(&fd, &StartFunc, bytes, 0, 0) : -1;
#else
    funcs[region].DVDReadPrio(&fd, &StartFunc, fd.length, 0, 0);
#endif

	// Close it
	funcs[region].DVDClose(&fd);

	#ifdef HNS_AUTO_PLATFORM
    if (got < 0 || got != bytes) {
        u32 fg=0xffffffff,bg=0;
        funcs[region].OSFatal(&fg,&bg,"HNS Plus: incomplete game code. Extract the full ZIP again.");
        return;
    }
#endif
    // Run the payload
	((void(*)(void))StartFunc)();
}

// Initial function. This hooks at the end of init_registers
void start() {

	// Get region
	int region = regionCheck();

	// Main Hook
	_directWriteBranch(funcs[region].RelHook, readPayload, false);

	// 30 FPS (by CLF78)
	if (ThirtyFPS == 1) {
		_directWriteBranch(funcs[region].ThirtyFPS1, ThirtyFPS1, true);
		_directWrite8(funcs[region].ThirtyFPS2, 2);
		_directWrite8(funcs[region].ThirtyFPS2+0x1FC, 2);
	}

	// Flush cache
	sync();
	isync();
}
