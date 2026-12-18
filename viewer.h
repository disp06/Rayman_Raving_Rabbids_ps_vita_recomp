#include "packed.h"
enum { LIMIT=10*1024*1024, MAXT=2048 };
typedef struct { const Byte *pixels; int w,h,bits,pal; } Image;
typedef struct { const Byte *bytes; int count,stride; } Palette;
static Image images[MAXT];
static Palette palettes[MAXT];
static int ni,np;
static Byte *bank;

static unsigned inflate_bank(int i) {
    ni=np=0;
    Byte head[84],packed_size[8];
    if(!inspect(i,head) || !strstr(entries[i].name,".bin")) return 0;
    unsigned left=le(head), pos=entries[i].pos+4, used=0;
    Byte *tmp=malloc(512000);
    bank=malloc(LIMIT);
    if(!tmp || !bank) goto bad;
    while(left>=8) {
        if(!readat(pos,packed_size,8)) goto bad;
        unsigned n=load_7cb894(packed_size),z=load_7cb8bb(packed_size+4);
        if(!n) break;
        if(n>512000 || n>LIMIT-used || !z || z>n || z>left-8) goto bad;
        if(!readat(pos+8,tmp,z)) goto bad;
        if(n==z) memcpy(bank+used,tmp,n);
        else if(!unpack(tmp,z,bank+used,n)) goto bad;
        used+=n; pos+=z+8; left-=z+8;
    }
    free(tmp);
    return used;
bad:
    free(tmp);free(bank);bank=NULL;return 0;
}
static int load_bank(int i) {
    unsigned used=inflate_bank(i);
    int phase=0;
    for(unsigned p=0;used-p>=4;) {
        unsigned n=le(bank+p); p+=4;
        if(n>used-p) goto bad;
        const Byte *r=bank+p; p+=n;
        int marked=n>=32 && le(r+20)==0xcad01234;
        if(n==32 && marked) {phase=1;continue;}
        if(phase==1 && (n==48 || n==64 || n==768 || n==1024)) {
            if(np==MAXT) goto bad;
            int colors=n>64?256:16;
            palettes[np++]=(Palette){r,colors,n/colors};
        }
        if(marked && n>32 && r[6]!=7) phase=2;
        if(phase!=2 || !marked || r[6]!=6 || (r[7]!=64 && r[7]!=80)) continue;
        int w=r[8]+256*r[9],h=r[10]+256*r[11],bits=r[7]==64?8:4;
        if(!w || !h || w>2048 || h>2048 || n!=32+(unsigned)(w*h*bits+7)/8 || ni>=MAXT) goto bad;
        int best=-1,delta=MAXT+1;
        for(int j=0;j<np;j++) if(palettes[j].count==(1<<bits) && abs(j-ni)<delta) {
            best=j;delta=abs(j-ni);
        }
        if(best<0) goto bad;
        images[ni++]=(Image){r+32,w,h,bits,best};
    }
    if(!ni) goto bad;
    return ni;
bad:
    free(bank);bank=NULL;return 0;
}
static uint32_t pixel(Image im,int x,int y,int mode) {
    int k=(im.h-1-y)*im.w+x;
    int index=im.bits==8?im.pixels[k]:(im.pixels[k/2]>>(4*((k&1)^!(mode&1))))&15;
    Palette pal=palettes[im.pal];
    const Byte *c=pal.bytes+index*pal.stride;
    int a=(pal.stride==4 && !(mode&2))?c[3]:255;
    int bg=((x/12+y/12)&1)?64:36;
    unsigned v=0xff000000;
    for(int j=0;j<3;j++)
        v|=((c[(mode&4)?j:2-j]*a+bg*(255-a)+127)/255)<<(8*j);
    return v;
}
#ifdef VITA_TEST
#include <psp2/display.h>
// Steam archive navigation hints from ./host banks. Contents still validated.
static int next_bank(int i) {
    static const int ids[]={168,185,205,315,378,418,434,452,470,490,509,526,546,566,582,598,615,633,652,668,684,700,716,733,752,769,809,826,858,877,894,910,926,942,958,975,995,1016,1033,1049,1065,1081,1100,1122,1138,1154,1170,1186,1219,1242,1258,1274,1291,1307,1324,1340,1356,1372,1388,1406,1424,1440,1459,1475,1491,1507,1523,1539,1555,1571,1587,1603,1619,1635,1651,1667,1684,1700,1716,1732,1748,1764,1780,1796,1812,1828,1844,1860,1876,1892,1908,1924,1940,2018,2034,2050,2066};
    for(unsigned j=0;j<sizeof(ids)/sizeof(ids[0]);j++) if(ids[j]>i) return ids[j];
    return ids[0];
}
static void view_bank(int i) {
    if(!load_bank(i)) {
        say("No supported texture bank here. Try 168, 185 or 700.\n");
        sceKernelDelayThread(1200000);return;
    }
    int j=0,mode=0;
    unsigned prev=buttons();
    for(;;) {
        Image im=images[j];
        say("\033[2J\033[1;1H\033[36mRRR   /   TEXTURES     0.19\033[0m    BIN %d    %d/%d    %dx%d    %dbpp    Palette %d\n",i,j+1,ni,im.w,im.h,im.bits,im.pal);
        say("Left/Right  image   L/R  +/-10   Up/Down  palette   O  back\n");
        say("X  alpha    Square  nibble order    Triangle  red/blue    Mode %d\n",mode);
        SceDisplayFrameBuf fb={0};fb.size=sizeof(fb);
        if(sceDisplayGetFrameBuf(&fb,SCE_DISPLAY_SETBUF_IMMEDIATE)<0 || !fb.base ||
            fb.width!=960 || fb.height!=544 || fb.pitch<960 || fb.pixelformat!=0) break;
        int w=940,h=w*im.h/im.w;
        if(h>464) {h=464;w=h*im.w/im.h;}
        for(int y=0;y<h;y++) {
            uint32_t *dst=(uint32_t*)fb.base+(72+(464-h)/2+y)*fb.pitch+(960-w)/2;
            for(int x=0;x<w;x++) dst[x]=pixel(im,x*im.w/w,y*im.h/h,mode);
        }
        unsigned key;
        do {
            sceKernelDelayThread(20000);
            unsigned now=buttons();key=now&~prev;prev=now;
        } while(!key);
        if(key&SCE_CTRL_CIRCLE) break;
        if(key&SCE_CTRL_RIGHT) j++;
        if(key&SCE_CTRL_LEFT) j--;
        if(key&SCE_CTRL_RTRIGGER) j+=10;
        if(key&SCE_CTRL_LTRIGGER) j-=10;
        j=(j%ni+ni)%ni;
        if(key&SCE_CTRL_CROSS) mode^=2;
        if(key&SCE_CTRL_SQUARE) mode^=1;
        if(key&SCE_CTRL_TRIANGLE) mode^=4;
        if(key&(SCE_CTRL_UP|SCE_CTRL_DOWN)) {
            int p=images[j].pal;
            do {p=(p+np+((key&SCE_CTRL_UP)?1:-1))%np;}
            while(palettes[p].count!=(1<<images[j].bits));
            images[j].pal=p;
        }
    }
    free(bank);bank=NULL;
}
#endif
