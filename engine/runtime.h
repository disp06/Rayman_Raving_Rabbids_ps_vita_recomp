// Synthetic 32-bit test environment. Nothing maps to a native host pointer.
typedef struct {
    uint32_t r[8],ip,fault,fuel,depth,expected;
    unsigned char low[65536],pages[32][4096];
    uint32_t tag[32],count;
} Guest;
typedef struct {uint32_t va;void (*run)(Guest *);} Target;
static Guest guest;
static unsigned char *map_byte(Guest *g,uint32_t a){
    if(a>=0x1000 && a<65536)return g->low+a;
    if(a<0x834000 || a>=0x1a5b000){g->fault=1;return NULL;}
    unsigned i=0;
    while(i<g->count && g->tag[i]!=a>>12)i++;
    if(i==32){g->fault=1;return NULL;}
    if(i==g->count){
        g->tag[i]=a>>12;
        memset(g->pages[i],0,4096);
        g->count++;
    }
    return g->pages[i]+(a&4095);
}
static uint32_t rd(Guest *g,uint32_t a,int bytes){
    uint32_t x=0;
    for(int j=0;j<bytes;j++){
        unsigned char *p=map_byte(g,a+j);
        if(!p)return 0;
        x|=(uint32_t)*p<<(8*j);
    }
    return x;
}
static void wr(Guest *g,uint32_t a,uint32_t x){
    for(int j=0;j<4;j++){
        unsigned char *p=map_byte(g,a+j);
        if(!p)return;
        *p=x>>(8*j);
    }
}
static int nested(Guest *,uint32_t,uint32_t);
#include "../generated/guest.inc"
enum { TARGET_COUNT=sizeof targets/sizeof *targets };
static void prepare_guest(Guest *g,uint32_t input){
    g->count=g->ip=g->fault=0;
    memset(g->low,0,sizeof g->low);
    for(int i=0;i<8;i++)g->r[i]=0x4000;
    g->r[4]=0xc000;
    wr(g,0xc000,0xdeadbeef);
    for(int i=1;i<=16;i++)wr(g,0xc000+4*i,input);
}
static int dispatch_guest(Guest *g,uint32_t va){
    if(!g->depth){g->fuel=2048;g->expected=0xdeadbeef;}
    int lo=0,hi=TARGET_COUNT;
    while(lo<hi){
        int mid=(lo+hi)/2;
        if(targets[mid].va<va)lo=mid+1;else hi=mid;
    }
    if(lo==TARGET_COUNT || targets[lo].va!=va)return 0;
    targets[lo].run(g);
    return !g->fault && g->ip==g->expected;
}
static int nested(Guest *g,uint32_t va,uint32_t ret){
    if(g->fault || !g->fuel || g->depth>=12){g->fault=1;return 0;}
    g->fuel--;g->depth++;
    uint32_t saved=g->expected;
    g->expected=ret;g->r[4]-=4;wr(g,g->r[4],ret);
    int ok=dispatch_guest(g,va);
    g->expected=saved;g->depth--;
    if(!ok)g->fault=1;
    return ok;
}
static int guest_length(const char *s,unsigned n){
    Guest *g=&guest;
    if(n>64)return 0;
    g->fault=g->ip=0;g->r[4]=0xc000;
    wr(g,0xc000,0xdeadbeef);wr(g,0xc004,0x4000);
    memcpy(g->low+0x4000,s,n+1);
    return dispatch_guest(g,0x428580) && g->r[0]==n && g->r[4]==0xc004;
}
static int probe_guest(unsigned *returned){
    Guest *g=&guest;
    *returned=0;
    for(unsigned i=0;i<TARGET_COUNT;i++){
        prepare_guest(g,0x4000);
        *returned+=dispatch_guest(g,targets[i].va);
    }
    prepare_guest(g,0x4000);
    if(!dispatch_guest(g,0x4036b0) || rd(g,0x4000,4)!=1 || g->r[0])return 0;
    prepare_guest(g,0);
    if(dispatch_guest(g,0x4036b0) || !g->fault || dispatch_guest(g,0))return 0;
    // 41c9f0 -> 704040 -> 705b50. Traverse two nodes, then force a cycle.
    prepare_guest(g,0x4000);
    wr(g,0x4018,0x4100);wr(g,0x411c,0x4200);
    wr(g,0x4200,0x4300);wr(g,0x420c,0x4400);
    wr(g,0x4400,0x4500);wr(g,0x4500,4);
    wr(g,0x4408,0x4600);wr(g,0x460c,0x12345678);
    if(!dispatch_guest(g,0x41c9f0) || g->r[0]!=0x12345678 || g->r[4]!=0xc004)return 0;
    wr(g,0x420c,0x4200);g->r[4]=0xc000;
    if(dispatch_guest(g,0x41c9f0) || !g->fault || g->fuel)return 0;
    prepare_guest(g,0);
    char name[65];
    memset(name,'a',64);
    for(int n=64;n>=0;n--){name[n]=0;if(!guest_length(name,n))return 0;}
    static const unsigned va[]={0x4258a0,0x425a20,0x7a8010,0x7a8020,0x7ba6d0,0x7ba6e0,0x7ba6f0};
    uint32_t x=UINT32_MAX;
    for(unsigned i=0;i<4096;i++,x=x*1664525u+1013904223u){
        const uint32_t expected[]={x%256,x/16777216,x+232,x+248,x%2,x&4,x&16};
        for(int j=0;j<7;j++){
            g->fault=g->ip=0;g->r[4]=0xc000;
            wr(g,0xc004,x);
            if(!dispatch_guest(g,va[j]) || g->r[0]!=expected[j] || g->r[4]!=0xc004)return 0;
        }
    }
    return 1;
}
