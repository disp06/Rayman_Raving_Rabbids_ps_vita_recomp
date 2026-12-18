#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lifted.h"
#include "engine/runtime.h"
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

#include <stdlib.h>
#ifdef VITA_TEST
#include <psp2/audioout.h>
unsigned int _newlib_heap_size_user = 16 * 1024 * 1024;
#endif

enum { COUNT=2535, FIRST_SOUND=2068, TOTAL=852037632 };
typedef unsigned char Byte;
typedef struct { uint32_t pos,key; char name[65]; } Entry;
static Entry entries[COUNT+1];
static FILE *archive;
static unsigned le(const Byte *b) {
    return b[0]|b[1]<<8|b[2]<<16|(uint32_t)b[3]<<24;
}
static unsigned field(const Byte *b) { return le(b)^0x66cc98b3u; }
static int readat(unsigned pos,void *buf,unsigned n) {
    return pos<=TOTAL && n<=TOTAL-pos && !fseek(archive,pos,SEEK_SET)
        && fread(buf,1,n,archive)==n;
}
static int index_archive(void) {
    Byte b[88];
    if(!archive || fseek(archive,0,SEEK_END) || ftell(archive)!=TOTAL ||
       !readat(0,b,68) || memcmp(b,"BUG",4) || field(b+4)!=36 ||
       field(b+8)!=COUNT || field(b+32)!=0x321b || field(b+52)!=68) return 0;
    for(int i=0;i<COUNT;i++) {
        Entry *e=entries+i;
        if(!readat(68+i*8,b,8)) return 0;
        e->pos=field(b);
        e->key=field(b+4);
        if(e->pos<0x234000 || e->pos>=TOTAL || e->pos%2048 ||
           (i && e->pos<=entries[i-1].pos)) return 0;
    }
    entries[COUNT].pos=TOTAL;
    for(int i=0;i<COUNT;i++) {
        Entry *e=entries+i;
        if(i<7) { snprintf(e->name,65,"Entry %d (partial metadata)",i); continue; }
        if(!readat(0x1911c+88*i,b,88)) return 0;
        for(int j=0;j<64;j++) {
            int c=b[20+j] ^ (0x66cc98b3u>>(8*(j%4)) & 255);
            if(!c) break;
            e->name[j]=(c>=32 && c<127)?c:'?';
        }
        if(!guest_length(e->name,strlen(e->name)) || fn_428580(e->name)!=strlen(e->name)) return 0;
    }
    return 1;
}
static unsigned inspect(int i,Byte *b) {
    unsigned p=entries[i].pos;
    if(!readat(p,b,84) || le(b)<80 || le(b)>entries[i+1].pos-p-4) return 0;
    if(memcmp(b+4,"RIFF",4) || memcmp(b+12,"WAVEfmt ",8) ||
       le(b+20)!=20 || b[24]!=105 || b[25] || b[27] ||
       (b[26]!=1 && b[26]!=2) || le(b+28)!=24000 ||
       b[36]!=36*b[26] || b[40]!=2 || b[42]!=64 ||
       memcmp(b+44,"data",4) || le(b+48)>le(b)-48 ||
       le(b+48)%(36*b[26])) return 1;
    return 2;
}

// Xbox IMA ADPCM. Each channel has one predictor and 63 additional
// samples. Stereo packets interleave groups of eight nibbles.
static int decode(const Byte *src,int channels,int16_t *out) {
    static const int step[]={
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
        50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
        253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
        1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
        3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
        10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
        27086,29794,32767};
    static const int adjust[]={-1,-1,-1,-1,2,4,6,8};
    for(int c=0;c<channels;c++) {
        int v=(int16_t)le(src+4*c), idx=src[4*c+2];
        if(idx>88) return 0;
        out[c]=v;
        for(int n=0;n<63;n++) {
            int byte=src[4*(channels*(1+n/8)+c)+(n%8)/2];
            int code=(byte>>(4*(n%2)))&15;
            int diff=((2*(code&7)+1)*step[idx])>>3;
            v+=(code&8)?-diff:diff;
            v=v>32767?32767:v< -32768?-32768:v;
            idx+=adjust[code&7];
            idx=idx>88?88:idx<0?0:idx;
            out[(n+1)*channels+c]=v;
        }
    }
    return 1;
}

// 2x interpolation. Keep the last 32 input frames across packet boundaries.
// One phase is a delayed original, the other a Kaiser-windowed sinc at +0.5.
typedef struct { int16_t ring[32][2]; unsigned next; } Filter;
static void render(Filter *s,const int16_t *pcm,int ch,int16_t *out) {
    static const int h[16]={-4,14,-32,63,-112,183,-286,428,
        -622,885,-1246,1754,-2521,3833,-6746,20793};
    for(int t=0;t<64;t++) {
        unsigned n=s->next;
        s->ring[n][0]=pcm[t*ch];
        s->ring[n][1]=pcm[t*ch+ch-1];
        n=s->next=(n+1)&31;
        for(int c=0;c<2;c++) {
            int64_t acc=0;
            for(unsigned k=0;k<16;k++)
                acc+=(int64_t)h[k]*(s->ring[(n+k)&31][c]+s->ring[(n+31-k)&31][c]);
            // Gain 3/8 keeps even worst-case interpolation below full scale.
            out[t*4+c]=s->ring[(n+15)&31][c]*3/8;
            out[t*4+2+c]=(int16_t)(acc*3/262144);
        }
    }
}

#ifdef VITA_TEST
static unsigned buttons(void) {
    SceCtrlData pad={0};
    sceCtrlPeekBufferPositive(0,&pad,1);
    return pad.buttons;
}
static void play(int i,const Byte *b) {
    int ch=b[26], packet=36*ch;
    unsigned bytes=le(b+48), blocks=bytes/packet;
    // Preload compressed data to isolate the audio loop from memory card stalls.
    Byte *data=bytes<=12*1024*1024 ? malloc(bytes):NULL;
    say("Buffering...\n");
    if(!data || !readat(entries[i].pos+52,data,bytes)) {
        free(data);
        say("Cannot buffer track. Check memory and archive.\n");
        sceKernelDelayThread(1500000);
        return;
    }
    int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,1024,48000,SCE_AUDIO_OUT_MODE_STEREO);
    if(port<0) { free(data); say("Audio port unavailable\n"); sceKernelDelayThread(1500000); return; }
    say("Filtered 48 kHz   /   Circle stops playback\n");
    Filter filter={0};
    static int16_t buffers[2][2048] __attribute__((aligned(64)));
    int error=0;
    for(unsigned base=0;base<=blocks;base+=8) {
        int stop=!!(buttons()&SCE_CTRL_CIRCLE);
        int16_t *out=buffers[(base/8)&1];
        memset(out,0,sizeof buffers[0]);
        for(unsigned j=0;j<8 && base+j<=blocks;j++) {
            int16_t pcm[128]={0};
            unsigned block=base+j;
            if(block<blocks && !decode(data+block*packet,ch,pcm)) { error=1; break; }
            render(&filter,pcm,ch,out+j*256);
        }
        // Short fades at start, natural end and user stop.
        for(unsigned t=0;t<1024;t++) {
            int pos=(int)(base*128+t)-32;
            int remain=(int)(blocks*128)-pos;
            int gain=pos<remain?pos:remain;
            if(stop && gain>1023-(int)t) gain=1023-t;
            if(gain<0) gain=0;
            if(gain<240) for(int c=0;c<2;c++) out[2*t+c]=out[2*t+c]*gain/240;
        }
        if(error || sceAudioOutOutput(port,out)<0) { error=1; break; }
        if(stop) break;
    }
    sceAudioOutOutput(port,NULL);
    sceAudioOutReleasePort(port);
    free(data);
    if(error) { say("Audio decode or output failed\n"); sceKernelDelayThread(1500000); }
}
#endif

#include "viewer.h"
#include "mesh.h"
#include "dance.h"
#include "cell.h"
int main(int argc,char **argv) {
#ifdef VITA_TEST
    psvDebugScreenInit();
#endif
    say("RRR  /  Archive browser  0.18\n");
    volatile uint32_t x=UINT32_MAX;
    unsigned returned;
    int ok=probe_guest(&returned);
    say("JADE 0.18   %u emitted   %u synthetic returns   %u unresolved\n",
        (unsigned)TARGET_COUNT,returned,TARGET_COUNT-returned);
    say("Branch, call and memory checks %s\n",ok?"PASS":"FAIL");
#ifdef VITA_TEST
    sceKernelDelayThread(2500000);
#endif
    for(int i=0;i<4096;i++) { ok &= test(x); x=x*1664525u+1013904223u; }
    archive=fopen(ROOT "Rayman4.bf","rb");
    if(!ok || !index_archive()) {
        say("Check translator tests and " ROOT "Rayman4.bf\nSTART exits\n");
#ifdef VITA_TEST
        while(!(buttons()&SCE_CTRL_START)) sceKernelDelayThread(50000);
#endif
        return 1;
    }
    Byte b[84];
#ifdef VITA_TEST
    int i=171,dirty=1;
    say("2528 archive names PASS   Cross to continue\n");
    while(!(buttons()&SCE_CTRL_CROSS))sceKernelDelayThread(16000);
    cell_view();
    if(!dance_menu()) {fclose(archive);return 0;}
    unsigned previous=buttons(),type=0;
    for(;;) {
        if(dirty) {
            type=inspect(i,b);
            say("\033[2J\033[1;1H\033[36mRRR    /    ARCHIVE EXPLORER      0.18\033[0m\n\n");
            say("Rayman4.bf    |    2535 entries    |    9 legacy tests passed\n\n");
            for(int j=i-3;j<=i+3;j++) {
                if(j<0 || j>=COUNT) {say("\n");continue;}
                say("%s%d   %s\033[0m\n",j==i?"\033[33m> ":"  ",j,entries[j].name);
            }
            say("\nKey %08X     Offset %08X\n",(unsigned)entries[i].key,(unsigned)entries[i].pos);
            if(type==2) say("Xbox ADPCM   24 kHz   %d ch   %u sec    X plays / Circle stops\n",
               b[26],le(b+48)/(36*b[26])*64/24000);
            else if(type) {
                if(i==171) say("X  open 3D model viewer\n"); else if(strstr(entries[i].name,".bin")) say("X  open indexed textures (where present)\n");
                say("Stored bytes %u\n",le(b));
                if(strstr(entries[i].name,".wol")) {
                    say("World references (first 10)\n");
                    for(int t=4;t<84 && le(b+t);t+=8)
                        say("%08X  %c",le(b+t),t==36?'\n':' ');
                    say("\n");
                } else {
                    say("First 4 words   %08X %08X %08X %08X\n",le(b+4),le(b+8),le(b+12),le(b+16));
                }
            } else say("Invalid entry or read error\n");
            say("\nUp/Down  select     Left/Right  jump 10     L/R  jump 100\n");
            say("Triangle  worlds    Square  audio    Select  next bank    START  dance\n");
            dirty=0;
        }
        sceKernelDelayThread(25000);
        unsigned now=buttons(), key=now&~previous;
        previous=now;
        if(!key) continue;
        if(key&SCE_CTRL_START) {if(!dance_menu()) break;previous=buttons();dirty=1;continue;}
        if((key&SCE_CTRL_CROSS) && i==1001) {cell_view();previous=buttons();dirty=1;continue;}
        if(key&SCE_CTRL_DOWN) i++;
        else if(key&SCE_CTRL_UP) i--;
        else if(key&SCE_CTRL_RIGHT) i+=10;
        else if(key&SCE_CTRL_LEFT) i-=10;
        else if(key&SCE_CTRL_RTRIGGER) i+=100;
        else if(key&SCE_CTRL_LTRIGGER) i-=100;
        else if(key&SCE_CTRL_TRIANGLE) i=16;
        else if(key&SCE_CTRL_SQUARE) i=FIRST_SOUND;
        else if(key&SCE_CTRL_SELECT) i=next_bank(i);
        else if((key&SCE_CTRL_CROSS) && i==171) {model_view();previous=buttons();}
        else if((key&SCE_CTRL_CROSS) && type==2) play(i,b);
        else if((key&SCE_CTRL_CROSS) && strstr(entries[i].name,".bin")) view_bank(i);
        i=(i+COUNT)%COUNT;
        dirty=1;
    }
#else
    // Host-only extraction writes to a caller-selected new file.
    if(argc==4 && !strcmp(argv[1],"obj") && strlen(argv[2])==1) return export_model(argv[2][0]-'1',argv[3]);
    if(argc==2 && !strcmp(argv[1],"banks")) {
        int banks=0,total=0;
        for(int i=0;i<COUNT;i++) if(load_bank(i)) {
            printf("%d %d\n",i,ni);banks++;total+=ni;
            free(bank);bank=NULL;
        }
        printf("%d banks, %d images\n",banks,total);
        return 0;
    }
    if(argc==5) {
        char *end;
        long id=strtol(argv[1],&end,10);
        if(!argv[1][0] || *end || id<0 || id>=COUNT || !load_bank(id)) return 9;
        long j=strtol(argv[2],&end,10);
        if(!argv[2][0] || *end || j<1 || j>ni) return 10;
        Image im=images[j-1];
        int mode=strtol(argv[3],&end,10);
        if(*end || mode<0 || mode>7) return 11;
        FILE *out=fopen(argv[4],"wbx");
        if(!out) return 12;
        fprintf(out,"P6\n%d %d\n255\n",im.w,im.h);
        for(int y=0;y<im.h;y++) for(int x=0;x<im.w;x++) {
            unsigned rgb=pixel(im,x,y,mode);
            for(int c=0;c<3;c++) fputc((rgb>>(c*8))&255,out);
        }
        free(bank);
        return fclose(out)!=0;
    }
    if(argc==3) {
        char *end;
        long i=strtol(argv[1],&end,10);
        if(!*argv[1] || *end || i<0 || i>=COUNT) return 2;
        int type=inspect(i,b);
        if(!type || fseek(archive,entries[i].pos+4,SEEK_SET)) return 3;
        FILE *out=fopen(argv[2],"wbx");
        if(!out) return 4;
        unsigned n=type==2?48+le(b+48):le(b);
        Byte tmp[8192];
        while(n) {
            unsigned k=n>sizeof tmp?sizeof tmp:n;
            if(fread(tmp,1,k,archive)!=k || fwrite(tmp,1,k,out)!=k) return 5;
            n-=k;
        }
        return fclose(out)!=0;
    }
    int sounds=0;
    for(int i=0;i<COUNT;i++) {
        int type=inspect(i,b);
        if(!type) {fprintf(stderr,"Invalid %d\n",i);return 6;}
        if(argc==2) printf("%d\t%08x\t%s\n",i,entries[i].key,entries[i].name);
        if(type==2) {
            sounds++;
            Byte raw[72]; int16_t pcm[128];
            if(!readat(entries[i].pos+52,raw,36*b[26]) || !decode(raw,b[26],pcm)) return 7;
        }
    }
    printf("%d entries, %d audio\n",COUNT,sounds);
    if(sounds!=467) return 8;
#endif
    fclose(archive);
    return 0;
}
