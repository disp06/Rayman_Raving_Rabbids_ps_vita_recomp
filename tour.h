// A separate Vita challenge. Save each completed stage independently.
typedef struct {int stage;unsigned sum;} Tour;
static Tour tour;
static const float gates[SONGS][2]={{-1,2},{1,0},{-3,-1},{-1,3},{1,-2},{-3,1},{0,2},{-1,4}};
static int at_gate(Walker w,int i){
    float x=w.x-gates[i][0],y=w.y-gates[i][1];
    return x*x+y*y<.81f;
}
static int advance_tour(Tour *t,int score){
    if(t->stage>=SONGS || score<70 || score>100)return 0;
    t->sum+=score;t->stage++;return 1;
}
static void read_tour(FILE *f,Tour *t){
    *t=(Tour){0};
    while(f && t->stage<SONGS){
        int score=fgetc(f),check=fgetc(f);
        if(check!=(score^0xa5) || !advance_tour(t,score))break;
    }
}
static int record_stage(FILE *f,int stage,int score){
    return f && !fseek(f,2*stage,SEEK_SET) && fputc(score,f)!=EOF &&
        fputc(score^0xa5,f)!=EOF && !fflush(f);
}
#ifdef VITA_TEST
static void tour_map(Walker w){
    int i=tour.stage;
    if(i>=SONGS)return;
    box(405,23,66,74,INK);
    for(int y=0;y<13;y++)for(int x=0;x<12;x++){
        float z;
        if(ground(x-7,7-y,&z))box(409+x*5,27+y*5,5,5,0xff463d39);
    }
    disc(446+5*gates[i][0],64-5*gates[i][1],4,GOLD);
    int x=446+5*w.x,y=64-5*w.y;
    disc(x,y,2,ICE);disc(x+5*sinf(w.yaw),y-5*cosf(w.yaw),1,WHITE);
    char label[80];
    snprintf(label,sizeof label,"%d/8  %s   %s",i+1,titles[i],at_gate(w,i)?"X PLAY":"REACH GOLD   START SKIP WALK");
    box(0,0,DW,16,INK);caption(-1,4,1,GOLD,label);
}
static unsigned tour_key(void){
    unsigned prev=buttons();
    for(;;){
        sceKernelDelayThread(12000);
        unsigned b=buttons(),k=b&~prev;prev=b;
        if(k&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE))return k;
    }
}
static void tour_round(void){
    int i=tour.stage;
    if(i>=SONGS || !load_models())return;
    cached=-1;iris=1;
    Round r;
    for(;;){
        backdrop(0);caption(-1,36,2,ICE,titles[i]);
        caption(-1,100,2,WHITE,"L LEFT     R RIGHT");
        caption(-1,138,1,GOLD,"HIT THE RINGS ON THE BEAT   CLEAR WITH 70%");
        caption(-1,202,1,WHITE,"X BEGIN    O CELL    START PAUSES DURING PLAY");
        present(&cell_fb);
        if(tour_key()&SCE_CTRL_CIRCLE)break;
        int status=round_game(&cell_fb,&r,i,0,0);
        if(status<=0){
            if(status<0){caption(-1,240,1,PINK,"AUDIO ERROR");present(&cell_fb);sceKernelDelayThread(1500000);}
            break;
        }
        int score=percent(&r),saved=1;
        if(advance_tour(&tour,score)){
            FILE *f=fopen(ROOT "tour-v1.sav",i?"r+b":"wb");
            saved=record_stage(f,i,score);
            if(f && fclose(f))saved=0;
        }
        results(&r,i,saved);
        box(0,230,DW,42,INK);
        caption(-1,242,1,WHITE,score>=70?"X CONTINUE":"X RETRY    O CELL");
        present(&cell_fb);
        unsigned key=tour_key();
        if(score>=70 || (key&SCE_CTRL_CIRCLE))break;
    }
    free(bank);bank=NULL;cached=-1;scale=1;active_pose=-1;
    if(tour.stage==SONGS){
        char final[48];snprintf(final,sizeof final,"TOTAL %u / 800",tour.sum);
        backdrop(0);caption(-1,70,3,GOLD,"TOUR COMPLETE");
        caption(-1,125,2,WHITE,final);caption(-1,204,1,ICE,"X CELL   O CELL");
        present(&cell_fb);tour_key();
    }
}
#endif
