#define main browser_main
#include "main.c"
#undef main
int main(void) {
    archive=fopen("Rayman4.bf","rb");
    if(!archive || !index_archive() || !load_models()) return 1;
    unsigned samples=0;
    for(int id=0;id<MODELS;id++) {
        for(int mode=0;mode<4+CLIPS;mode++) for(int step=0;step<64;step++) {
            if(mode>=4) run_clip(id,mode-4,clips[mode-4].duration*step/64.f);
            else animate(id,mode,step/16.f);
            if(mode==3 && active_pose!=-1) return 2;
            if(mode!=3) for(int part=0;part<2;part++) {
                int m=part?MODELS:id;
                for(int v=0;v<meshes[m].nv;v++) {
                    Point p=posed[m][v];
                    if(!(fabsf(p.x)<3 && fabsf(p.y)<3 && fabsf(p.z)<3)) return 3;
                }
            }
            if(step%16) continue;
            scale=1+step/16;
            draw_mesh(id,step*.08f,0,mode==2?800:1000,skins[mode%4],1);
            int visible=0;
            for(int y=0;y<MH/scale;y++) for(int x=0;x<MW/scale;x++) visible+=depth[y][x]>0;
            if(visible<100) return 4;
            samples++;
        }
    }
    printf("%u rendered views passed\n",samples);
    free(bank);fclose(archive);return 0;
}
