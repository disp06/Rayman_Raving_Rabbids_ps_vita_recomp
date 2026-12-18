// Original Vita timing game. Read cue positions from the user's audio files.
enum { SONGS=8, MAX_NOTES=400, WINDOW=155 };
static const int songs[]={2142,2430,2431,2432,2433,2434,2464,2186};
static const char *titles[]={"PULP FICTION","GOOD TIMES","CINDY LAUPER","HIP HOP HOORAY","LA BAMBA","ROOT OF ALL BUNNIES","THE BUTCHER DJ","CHORALE"};
typedef struct {
    int ms[MAX_NOTES],lane[MAX_NOTES],count,end;
    int next,score,combo,longest,perfect,good,miss,feedback,until;
} Round;
static int compare_time(const void *a,const void *b) {
    return *(const int*)a-*(const int*)b;
}
static int chart(Round *r,int song,int hard) {
    if(song<0 || song>=SONGS) return 0;
    memset(r,0,sizeof *r);
    Byte h[84],cue[24];
    int id=songs[song];
    if(inspect(id,h)!=2 || h[26]!=2) return 0;
    unsigned size=le(h+48),pos=entries[id].pos+52+size;
    if(le(h)-48-size<12 || !readat(pos,cue,12) || memcmp(cue,"cue ",4)) return 0;
    unsigned n=le(cue+8);
    if(!n || n>MAX_NOTES || le(cue+4)!=4+24*n || 12+24*n>le(h)-48-size) return 0;
    int beats[MAX_NOTES],used=0;
    for(unsigned i=0;i<n;i++) {
        if(!readat(pos+12+24*i,cue,24) || memcmp(cue+8,"data",4)) return 0;
        unsigned sample=le(cue+20);
        if(sample<size/72*64) beats[used++]=sample/24;
    }
    qsort(beats,used,sizeof(int),compare_time);
    int last=-1000;
    for(int i=0;i<used;i++) {
        int at=beats[i];
        if(at<2300 || at-last<(hard?325:750)) continue;
        int k=r->count++;
        r->ms[k]=at;
        // A short repeating phrase reverses sides every eight cues.
        r->lane[k]=1+(((0x69>>(k%8))&1)^((k/8+song)&1));
        if(hard && k%12==11) r->lane[k]=3;
        last=at;
    }
    if(!r->count) return 0;
    r->end=last+850;
    return 1;
}
static void judge(Round *r,int now,int hit) {
    while(r->next<r->count && now>r->ms[r->next]+WINDOW) {
        r->miss++;r->combo=0;r->feedback=1;r->until=now+260;r->next++;
    }
    if(!hit || r->next==r->count || now<r->ms[r->next]-WINDOW) return;
    int i=r->next++,error=abs(now-r->ms[i]);
    if(hit!=r->lane[i]) {r->miss++;r->feedback=1;r->combo=0;}
    else {
        r->combo++;
        if(r->combo>r->longest) r->longest=r->combo;
        if(error<=75) {r->perfect++;r->feedback=3;r->score+=100;}
        else {r->good++;r->feedback=2;r->score+=60;}
    }
    r->until=now+260;
}
static int percent(const Round *r) {return r->score/r->count;}

// 480 x 272 canvas doubled onto the Vita display. Colors in ABGR.
enum { DW=480,DH=272 };
#define ICE 0xffecdf4eU
#define PINK 0xff965affU
#define GOLD 0xff55dfffU
#define WHITE 0xfffffaffU
#define INK 0xff281519U
static uint32_t stage[DH][DW];
static void box(int x,int y,int w,int h,uint32_t color) {
    int right=bound(x+w,DW),end=bound(y+h,DH);
    for(int j=bound(y,DH);j<end;j++)
        for(int i=bound(x,DW);i<right;i++) stage[j][i]=color;
}
static void disc(int x,int y,int r,uint32_t color) {
    for(int i=-r;i<=r;i++){
        int dx=(int)sqrtf(r*r-i*i);
        box(x-dx,y+i,2*dx+1,1,color);
    }
}
static const Byte glyph[][5]={
 {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
 {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
 {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
 {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
 {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
 {3,4,120,4,3},{97,81,73,69,67},
 {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
 {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
 {54,73,73,73,54},{38,73,73,73,62},{99,19,8,100,99},{8,8,8,8,8},{64,32,8,2,1},{8,8,62,8,8}
};
static void caption(int x,int y,int size,unsigned color,const char *s) {
    if(x<0) x=(DW-((int)strlen(s)*6-1)*size)/2;
    for(;*s;s++,x+=6*size) {
        const char *k=strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789%-/+",
                             *s);
        if(!k) continue;
        int g=*s>='A'?*s-'A':*s>='0'?26+*s-'0':*s=='%'?36:*s=='-'?37:*s=='/'?38:39;
        for(int i=0;i<5;i++) for(int j=0;j<7;j++)
            if(glyph[g][i]&(1<<j)) box(x+i*size,y+j*size,size,size,color);
    }
}
static void backdrop(int t) {
    for(int y=0;y<DH;y++) box(0,y,DW,1,INK+(unsigned)(y/9)*0x010000);
    for(int i=0;i<32;i++) {
        int h=6+(int)(15*(1+sinf(t*.005f+i*1.72f)));
        box(15*i,232-h,12,h,0xff502439);
    }
}
static void dancer(int t,int song) {
    scale=3;
    int clip=song%CLIPS;
    run_clip(0,clip,fmodf(t*.030f,clips[clip].duration));
    draw_mesh(0,.1f*sinf(t*.003f),0,765,skins[song%4],1);
    for(int y=0;y<155;y++) for(int x=0;x<182;x++)
        if(depth[y][x]>0) stage[49+y][149+x]=frame[y][x];
}
static void playfield(Round *r,int t,int song) {
    backdrop(t);dancer(t,song);
    char str[64];
    caption(16,12,1,ICE,titles[song]);
    snprintf(str,sizeof str,"%05d",r->score);caption(-1,9,2,WHITE,str);
    snprintf(str,sizeof str,"CHAIN %03d",r->combo);caption(397,12,1,GOLD,str);
    box(16,27,448,2,0xff734357);box(16,27,448*bound(t,r->end)/r->end,2,GOLD);
    for(int side=0;side<2;side++) {
        unsigned col=side?PINK:ICE;
        int x=side?393:87;
        box(x-25,37,51,183,0xff3d2334);box(x-1,37,2,183,0xff614052);
        disc(x,200,21,col);disc(x,200,18,INK);
        for(int k=r->next;k<r->count;k++){
            int delta=r->ms[k]-t;
            if(delta>1420)break;
            if(!(r->lane[k]&(1<<side))) continue;
            int y=200-delta*105/1000;
            disc(x,y,13,r->lane[k]==3?GOLD:col);
            caption(x-5,y-7,2,INK,side?"R":"L");
        }
        caption(x-23,239,1,col,side?"R OR X":"L OR LEFT");
    }
    if(t<r->ms[0]-1000) caption(-1,215,2,GOLD,"GET READY");
    else if(t<r->until) caption(-1,215,2,r->feedback==1?PINK:GOLD,
        r->feedback==3?"PERFECT":r->feedback==2?"GOOD":"MISS");
    caption(-1,252,1,WHITE,"START PAUSE");
}
static void song_menu(int song,int hard,int best,int offset,int message) {
    char text[64];
    backdrop(0);
    caption(20,14,1,ICE,"RRR   /   VITA 012");
    caption(20,34,4,WHITE,"DANCE FLOOR");
    caption(22,79,1,GOLD,"CHOOSE A TRACK");
    for(int i=0;i<SONGS;i++) {
        int y=99+i*16;
        if(song==i) box(16,y-4,164,15,ICE);
        snprintf(text,sizeof text,"0%d  %s",i+1,titles[i]);
        caption(22,y,1,song==i?INK:WHITE,text);
    }
    box(198,78,265,146,0xff482235);
    caption(212,91,2,hard?PINK:ICE,hard?"HARD":"NORMAL");
    snprintf(text,sizeof text,"BEST %d%%",best);
    caption(367,96,1,GOLD,text);
    caption(212,120,1,WHITE,"HIT THE RINGS ON THE BEAT");
    caption(212,137,1,ICE,"LEFT    L OR D-PAD LEFT");
    caption(212,151,1,PINK,"RIGHT   R OR CROSS");
    caption(212,165,1,GOLD,"GOLD    BOTH TOGETHER");
    caption(212,183,1,WHITE,"CLEAR WITH 70%   SQUARE DIFFICULTY");
    snprintf(text,sizeof text,"LEFT/RIGHT  OFFSET %+d MS",offset);
    caption(212,202,1,WHITE,text);
    caption(-1,246,1,message?PINK:WHITE,message?"AUDIO OR DATA ERROR   TRY ANOTHER TRACK":"X PLAY     TRIANGLE ARCHIVE     START EXIT");
}
static void results(Round *r,int song,int saved) {
    char t[64];backdrop(0);
    caption(-1,24,2,ICE,titles[song]);
    caption(-1,62,4,percent(r)>=70?GOLD:PINK,percent(r)>=70?"CLEARED":"TRY AGAIN");
    snprintf(t,sizeof t,"%d%%",percent(r));caption(-1,112,3,WHITE,t);
    snprintf(t,sizeof t,"PERFECT %d    GOOD %d    MISSED %d",r->perfect,r->good,r->miss);
    caption(-1,155,1,WHITE,t);
    snprintf(t,sizeof t,"BEST CHAIN %d    SCORE %d",r->longest,r->score);
    caption(-1,174,1,GOLD,t);
    if(!saved) caption(-1,200,1,PINK,"SAVE FAILED");
    caption(-1,242,1,WHITE,"X RETRY     O SONG LIST");
}
#ifdef VITA_TEST
#include <stdatomic.h>
static void present(SceDisplayFrameBuf *fb) {
    static uint32_t line[960];
    sceDisplayWaitVblankStart();
    for(int y=0;y<DH;y++) {
        for(int x=0;x<DW;x++) line[x*2]=line[x*2+1]=stage[y][x];
        uint32_t *p=(uint32_t*)fb->base+2*y*fb->pitch;
        memcpy(p,line,sizeof line);memcpy(p+fb->pitch,line,sizeof line);
    }
}
// Immutable compressed data while the audio thread is active.
static Byte music[5600000];
static unsigned packets;
static atomic_int halt_music,freeze_music,music_ms;
static int music_worker(SceSize size,void *arg) {
    (void)size;(void)arg;
    int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,1024,48000,SCE_AUDIO_OUT_MODE_STEREO);
    if(port<0) {atomic_store(&music_ms,-1);return 1;}
    static int16_t buffers[2][2048] __attribute__((aligned(64)));
    Filter filter={0};
    unsigned base=0,turn=0;
    int error=0;
    while(!atomic_load(&halt_music)) {
        int16_t *out=buffers[(turn++)&1];
        memset(out,0,sizeof buffers[0]);
        int paused=atomic_load(&freeze_music);
        if(!paused) for(unsigned j=0;j<8 && base+j<packets;j++) {
            int16_t pcm[128];
            if(!decode(music+(base+j)*72,2,pcm)) {error=1;break;}
            render(&filter,pcm,2,out+j*256);
        }
        if(error || sceAudioOutOutput(port,out)<0) {error=1;break;}
        if(!paused) {
            atomic_store(&music_ms,(int)(base*64/24));
            base+=8;
        }
    }
    sceAudioOutOutput(port,NULL);
    sceAudioOutReleasePort(port);
    if(error) atomic_store(&music_ms,-1);
    return error;
}
static int round_game(SceDisplayFrameBuf *fb,Round *r,int song,int hard,int offset) {
    Byte h[84];
    int id=songs[song];
    if(!chart(r,song,hard) || inspect(id,h)!=2 || le(h+48)>sizeof music ||
       !readat(entries[id].pos+52,music,le(h+48))) return -1;
    packets=le(h+48)/72;
    atomic_store(&music_ms,0);atomic_store(&halt_music,0);atomic_store(&freeze_music,0);
    SceUID th=sceKernelCreateThread("rrr_audio",music_worker,0x10000100,65536,0,0,NULL);
    if(th<0) return -1;
    if(sceKernelStartThread(th,0,NULL)<0) {sceKernelDeleteThread(th);return -1;}
    unsigned prev=buttons();
    int done=0,paused=0;
    while(1) {
        unsigned now=buttons(),key=now&~prev;prev=now;
        int ms=atomic_load(&music_ms);
        if(ms<0) {done=-1;break;}
        if(key&SCE_CTRL_START) {
            paused=!paused;atomic_store(&freeze_music,paused);
            if(paused) {
                box(80,97,320,78,INK);caption(-1,110,3,WHITE,"PAUSED");
                caption(-1,150,1,GOLD,"START RESUME    O SONG LIST");
                present(fb);
            }
            continue;
        }
        if(paused) {
            if(key&SCE_CTRL_CIRCLE) break;
            sceKernelDelayThread(12000);continue;
        }
        int t=ms-offset;
        if(t<0)t=0;
        unsigned l=SCE_CTRL_LTRIGGER|SCE_CTRL_LEFT,rt=SCE_CTRL_RTRIGGER|SCE_CTRL_CROSS;
        int hit=!!(key&l)+2*!!(key&rt);
        // Permit closely spaced trigger presses for a two-hand note.
        if(hit && r->next<r->count && r->lane[r->next]==3)
            hit=(now&l)&&(now&rt)?3:0;
        judge(r,t,hit);
        if(t>=r->end) {done=1;break;}
        playfield(r,t,song);present(fb);
    }
    atomic_store(&halt_music,1);
    sceKernelWaitThreadEnd(th,NULL,NULL);sceKernelDeleteThread(th);
    return done;
}
static int dance_menu(void) {
    SceDisplayFrameBuf fb={0};fb.size=sizeof(fb);
    if(sceDisplayGetFrameBuf(&fb,SCE_DISPLAY_SETBUF_IMMEDIATE)<0 || !fb.base ||
       fb.width!=960 || fb.height!=544 || fb.pitch<960 || fb.pixelformat!=0) return 1;
    static int song,hard,offset;
    static Byte best[SONGS][2];
    FILE *f=fopen(ROOT "dance-v1.sav","rb");
    if(f) {
        Byte tmp[SONGS][2];
        if(fread(tmp,1,sizeof tmp,f)==sizeof tmp) memcpy(best,tmp,sizeof best);
        fclose(f);
    }
    if(!load_models()) {say("Cannot load dance assets\n");sceKernelDelayThread(1500000);return 1;}
    cached=-1;iris=1;
    int dirty=1,screen=0,message=0,archive_mode=0;
    unsigned prev=buttons();
    Round r;
    for(;;) {
        if(dirty) {song_menu(song,hard,best[song][hard],offset,message);present(&fb);dirty=0;}
        unsigned now=buttons(),key=now&~prev;prev=now;
        if(!key){sceKernelDelayThread(10000);continue;}
        if(screen) {
            if(key&SCE_CTRL_CIRCLE){screen=0;dirty=1;continue;}
            if(!(key&SCE_CTRL_CROSS)) continue;
        }
        message=0;
        if(key&SCE_CTRL_TRIANGLE){archive_mode=1;break;}
        if(key&SCE_CTRL_START) break;
        if(key&SCE_CTRL_UP) song=(song+SONGS-1)%SONGS;
        if(key&SCE_CTRL_DOWN) song=(song+1)%SONGS;
        if(key&SCE_CTRL_SQUARE) hard=!hard;
        if((key&SCE_CTRL_LEFT) && offset>-150)offset-=10;
        if((key&SCE_CTRL_RIGHT) && offset<150)offset+=10;
        dirty=1;
        if(key&SCE_CTRL_CROSS) {
            int status=round_game(&fb,&r,song,hard,offset);
            screen=status==1;message=status<0;
            if(screen) {
                int saved=1;
                if(percent(&r)>best[song][hard]) {
                    best[song][hard]=percent(&r);
                    f=fopen(ROOT "dance-v1.sav","wb");
                    saved=f && fwrite(best,1,sizeof best,f)==sizeof best;
                    if(f && fclose(f))saved=0;
                }
                results(&r,song,saved);present(&fb);dirty=0;
            }
            prev=buttons();
        }
    }
    free(bank);bank=NULL;cached=-1;scale=1;active_pose=-1;
    return archive_mode;
}
#endif
