#define main browser_main
#include "main.c"
#undef main
#include <assert.h>
int main(void){
    archive=fopen("Rayman4.bf","rb");
    assert(archive && index_archive() && load_models());
    unsigned total=0;
    for(int s=0;s<SONGS;s++){
        Byte h[84],packet[72];
        int id=songs[s];
        assert(inspect(id,h)==2 && le(h+48)<=5600000 && !(le(h+48)%72));
        Filter filter={0};
        int16_t pcm[128],out[256];
        for(unsigned j=0;j<le(h+48);j+=72){
            assert(readat(entries[id].pos+52+j,packet,72) && decode(packet,2,pcm));
            render(&filter,pcm,2,out);
        }
        for(int d=0;d<2;d++){
            Round r;
            assert(chart(&r,s,d));
            song_menu(s,d,100,-150,0);
            playfield(&r,r.ms[0]-100,s);
            for(int i=0;i<r.count;i++){
                assert(!i || r.ms[i]-r.ms[i-1]>2*WINDOW);
                judge(&r,r.ms[i],r.lane[i]);
            }
            assert(percent(&r)==100 && r.longest==r.count);
            results(&r,s,1);
            total+=r.count;
            assert(chart(&r,s,d));
            judge(&r,r.ms[0]-156,1);
            assert(!r.next && !r.score);
            judge(&r,r.ms[0]+100,r.lane[0]);
            judge(&r,r.ms[1],3-r.lane[1]);
            assert(r.good==1 && r.score==60 && !r.combo && r.miss==1);
            judge(&r,r.end,0);
            assert(r.miss==r.count-1);
        }
    }
    printf("%u notes passed\n",total);
    free(bank);fclose(archive);
}
