#define main browser_main
#include "main.c"
#undef main
#include <time.h>
#include <assert.h>
int main(int argc,char **argv){
    archive=fopen("Rayman4.bf","rb");
    assert(archive && index_archive() && load_cell() && actor_ready);
    FILE *out=argc>1?fopen(argv[1],"wb"):NULL;
    assert(argc==1 || out);
    unsigned sum=0;
    clock_t begin=clock();
    for(int i=0;i<768;i++){
        float t=i*.03125f;
        Walker w={-1+sinf(t),cosf(t)*2,0,t*2,.15f*sinf(t)};
        assert(ground(w.x,w.y,&w.z));
        show_actor=1;
        Walker cam=follow_player(w);
        if(show_actor)pose_player(w,t,t*6,1);
        draw_cell(cam);
        sum+=stage[128][240];
        if(out)fwrite(stage,1,sizeof stage,out);
    }
    printf("768 frames %.3f seconds, checksum %x\n",(double)(clock()-begin)/CLOCKS_PER_SEC,sum);
    if(out)fclose(out);
    fclose(archive);
}
