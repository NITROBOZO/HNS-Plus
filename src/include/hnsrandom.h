#pragma once
#include "common.h"

// Each menu keeps its own stream. Mix the full time base on each action
// so frame-aligned inputs don't select from just a few low-bit residues.
static u32 hnsDraw(u32 count) {
    static u32 state;
    u32 tick,x;
    asm volatile("mftb %0":"=r"(tick));
    state ^= tick;
    do {
        state += 0x9e3779b9u;
        x = state;
        x = (x ^ (x >> 16)) * 0x85ebca6bu;
        x = (x ^ (x >> 13)) * 0xc2b2ae35u;
        x ^= x >> 16;
    } while(x < (0u-count)%count);
    return x%count;
}
