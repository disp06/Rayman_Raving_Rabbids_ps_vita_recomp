#define main browser_main
#include "main.c"
#undef main
#include <assert.h>
int main(void){
    archive=fopen("Rayman4.bf","rb");
    assert(archive && index_archive() && load_cell() && have_tiles && textured);
    Walker w={-1,-1,0,0,0};
    assert(ground(w.x,w.y,&w.z));
    static unsigned ref[CH][CW];
    unsigned changed=0;
    for(int i=0;i<16;i++){
        w.yaw=i*.392699f;
        show_actor=1;
        pose_player(w,w.yaw,i*.3f,1);
        Walker cam=follow_player(w);
        textured=0;draw_cell(cam);
        memcpy(ref,cell_pixel,sizeof ref);
        textured=1;draw_cell(cam);
        for(int y=0;y<CH;y++)for(int x=0;x<CW;x++)
            changed+=cell_depth[y][x]>0 && ref[y][x]!=cell_pixel[y][x];
        if(!i){
            printf("P6\n480 272\n255\n");
            for(int y=0;y<DH;y++)for(int x=0;x<DW;x++)fwrite(&stage[y][x],1,3,stdout);
        }
    }
    assert(changed>10000);
    fclose(archive);
}
