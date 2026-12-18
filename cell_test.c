#define main browser_main
#include "main.c"
#undef main
#include <assert.h>
int main(void){
    archive=fopen("Rayman4.bf","rb");
    assert(archive && index_archive() && load_cell());
    assert(part_count==5 && textured && shot_count==3);
    for(int i=0;i<shot_count;i++)draw_cell(shots[i]);
    Walker w={-1,-3,0,0,0};
    assert(ground(w.x,w.y,&w.z));
    assert(!blocked(w.x,w.y,w.z+1));
    int walls=0;
    for(int y=-50;y<90;y++)for(int x=-70;x<38;x++)walls+=blocked(x*.1f,y*.1f,.6f);
    assert(walls>0);
    for(int i=0;i<64;i++){
        textured=i<32;
        w.yaw=i*.19635f;
        draw_cell(w);
        int pixels=0;
        for(int y=0;y<CH;y++)for(int x=0;x<CW;x++)pixels+=cell_depth[y][x]>0;
        assert(pixels>1000);
        if(!i){printf("P6\n480 272\n255\n");for(int y=0;y<DH;y++)for(int x=0;x<DW;x++)fwrite(&stage[y][x],1,3,stdout);}
    }
    for(int i=0;i<200;i++)walk_to(&w,w.x,w.y+.1f);
    assert(w.y>0 && w.y<9.31f);
    fclose(archive);
}
