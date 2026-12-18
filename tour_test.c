#define main browser_main
#include "main.c"
#undef main
#include <assert.h>
int main(void){
    FILE *f=tmpfile();
    assert(f);
    Tour t={0};
    for(int i=0;i<SONGS;i++){
        assert(!advance_tour(&t,69) && t.stage==i);
        assert(advance_tour(&t,70+i));
        assert(record_stage(f,i,70+i));
        rewind(f);
        Tour copy;
        read_tour(f,&copy);
        assert(copy.stage==i+1 && copy.sum==t.sum);
    }
    assert(t.sum==588 && !advance_tour(&t,100));
    fseek(f,9,SEEK_SET);fputc(0,f);rewind(f);
    read_tour(f,&t);assert(t.stage==4);
    fclose(f);
    puts("Progression, resume and corruption checks passed");
    archive=fopen("Rayman4.bf","rb");
    assert(archive && index_archive() && load_cell());
    for(int i=0;i<SONGS;i++){
        Walker w={-1,-1,0,0,0};
        assert(ground(w.x,w.y,&w.z));
        for(int j=0;j<120;j++){
            walk_to(&w,w.x+(gates[i][0]-w.x)*.05f,w.y);
            walk_to(&w,w.x,w.y+(gates[i][1]-w.y)*.05f);
        }
        assert(at_gate(w,i));
        Round r;
        assert(chart(&r,i,0));
        for(int k=0;k<r.count;k++)judge(&r,r.ms[k],r.lane[k]);
        assert(percent(&r)==100);
    }
    fclose(archive);
    puts("All checkpoints and charts passed");
}
