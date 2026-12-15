#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lifted.h"
#ifdef VITA_TEST
#include <psp2/ctrl.h>
#include <psp2/kernel/threadmgr.h>
#include "debugScreen.h"
#define say psvDebugScreenPrintf
#define ROOT "ux0:data/rrr_data/"
#else
#define say printf
#define ROOT "./"
#endif

static int test(uint32_t x) {
    return fn_4052c0(x)==x+8 && fn_4258a0(x)==x%256 &&
           fn_425a20(x)==x/16777216 && fn_7a8010(x)==x+232 &&
           fn_7a8020(x)==x+248 && fn_7ba6d0(x)==x%2 &&
           fn_7ba6e0(x)==(x&4) && fn_7ba6f0(x)==(x&16);
}

static int check(const char *path, long size, const char *magic, int len) {
    FILE *f=fopen(path,"rb");
    if (!f) { say("Missing or unreadable  %s\n",path); return 0; }
    char header[4];
    int ok=fread(header,1,len,f)==(size_t)len && !memcmp(header,magic,len)
        && !fseek(f,0,SEEK_END) && ftell(f)==size;
    fclose(f);
    say("%s  %s\n",ok?"OK":"Wrong size or header",path);
    return ok;
}

int main(void) {
#ifdef VITA_TEST
    psvDebugScreenInit();
#endif
    say("RRR  /  Static translation test  0.01\n\n");
    int ok=1;
    volatile uint32_t x=UINT32_MAX;
    for(int i=0;i<4096;i++) {
        ok &= test(x);
        x=x*1664525u+1013904223u;
    }
    say("8 translated functions, 4096 inputs each  %s\n\n",ok?"PASS":"FAIL");
    ok &= check(ROOT "Rayman4.bf",852037632,"BUG",4);
    say("\nOptional movie\n");
    check(ROOT "video/intro.bik",6230056,"BIK",3);
    say("\nDiagnostic only. Gameplay unavailable.\n");
#ifdef VITA_TEST
    say("Press START to exit.\n");
    SceCtrlData pad={0};
    do {
        sceKernelDelayThread(50000);
        sceCtrlPeekBufferPositive(0,&pad,1);
    } while(!(pad.buttons&SCE_CTRL_START));
#endif
    return !ok;
}
