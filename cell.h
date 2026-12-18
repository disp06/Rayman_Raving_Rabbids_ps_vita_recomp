// Steam GLADIATOR_CACHOT. Offsets below are local to the two static mesh records.
enum { CW=240, CH=136 };
typedef struct {Point v[1250];unsigned rgb[1250];unsigned short tri[2400][3];UV tex[2400][3];Byte mat[2400];int n,f;} RoomPart;
static RoomPart room[5];
static int textured,part_count,have_tiles;
static unsigned tiles[4][128][128];
// Palette-based preview. Slot and palette selections remain provisional.
static int cache_tiles(void){
    if(load_bank(1016)<264){free(bank);bank=NULL;return 0;}
    int ids[]={224,70,3,129};
    for(int j=0;j<4;j++){
        Image im=images[ids[j]];
        for(int y=0;y<128;y++)for(int x=0;x<128;x++){
            unsigned sum[3]={0},samples=0;
            int x0=x*im.w/128,y0=y*im.h/128;
            int x1=larger(x0+1,(x+1)*im.w/128),y1=larger(y0+1,(y+1)*im.h/128);
            for(int sy=y0;sy<y1;sy++)for(int sx=x0;sx<x1;sx++){
                unsigned sample=pixel(im,sx,sy,3);
                for(int c=0;c<3;c++)sum[c]+=(sample>>(8*c))&255;
                samples++;
            }
            // Cache channel gains to preserve baked light in dark areas.
            unsigned gain=0;
            for(int ch=0;ch<24;ch+=8)
                gain|=(125+sum[ch/8]*130/(255*samples))<<ch;
            tiles[j][y][x]=gain;
        }
    }
    free(bank);bank=NULL;return 1;
}
static int read_part(RoomPart *m,const Byte *t,unsigned len,unsigned p,int n,int nf){
    if(len<p+12*n || le(t)!=1 || le(t+4)!=0xc0de2002 || le(t+12)!=n ||
       le(t+20) || le(t+24)>4096 || le(t+28)>64 || le(t+len-4)!=0xc0de2009)return 0;
    unsigned q=p+12*n+8*le(t+24),g=le(t+28);
    if(q+16*g+20*nf>len)return 0;
    unsigned total=0;
    for(unsigned j=0;j<g;j++){
        unsigned span=le(t+q+16*j);
        if(span>nf-total)return 0;
        unsigned slot=le(t+q+16*j+4);
        memset(m->mat+total,slot==16?0:slot==20?1:slot==30?3:2,span);
        total+=span;
    }
    const Byte *light=t+len+4;
    if(total!=nf || le(light)!=0x494c5280 || le(light+4)!=n)return 0;
    m->n=n;m->f=nf;
    for(int i=0;i<n;i++,p+=12){
        Point a={real32(t+p),real32(t+p+4),real32(t+p+8)};
        if(!(fabsf(a.x)<64 && fabsf(a.y)<64 && fabsf(a.z)<64))return 0;
        m->v[i]=a;m->rgb[i]=le(light+8+i*4);
    }
    q+=16*g;
    for(int i=0;i<nf;i++,q+=20)for(int j=0;j<3;j++){
        unsigned k=word(t+q+2*j);
        if(k>=n)return 0;
        m->tri[i][j]=k;
        unsigned ix=word(t+q+6+2*j);
        if(ix>=le(t+24))return 0;
        UV v={real32(t+p+8*ix),real32(t+p+8*ix+4)};
        if(!(fabsf(v.u)<64 && fabsf(v.v)<64))return 0;
        m->tex[i][j]=v;
    }
    return 1;
}
typedef struct {float x,y,z,yaw,pitch;} Walker;
// Normal costume candidates in the Steam basic world. Record order is inferred.
static RoomPart actor;
static Point rest_pose[1250];
static Byte limb[1250];
static unsigned paint[2400];
static int actor_ready,show_actor;
static int piece(const Byte *t,unsigned len,int part){
    static const unsigned offsets[]={728,676,676,1388,1888,1564,1404,1620};
    static const unsigned colors[][3]={
        {0xb04475,0xffffff},{0xffffff,0x208bff,0x294092},{0xffffff,0x208bff,0x294092},
        {0x3021cf,0x3429eb},{0x198bff},{0xfffaff},{0xffffff,0x80b6ff,0x35205e},{0xfffaff}};
    unsigned p=offsets[part];
    if(len<p || le(t)!=1 || le(t+4)!=0xc0de2002 || le(t+36)!=0xc0de2002 ||
       le(t+len-4)!=0xc0de2009 || le(t+20))return 0;
    unsigned n=le(t+12),u=le(t+24),groups=le(t+28),base=actor.n;
    if(!n || n>1250-base || u>1024 || !groups || groups>3 || p+12*n+8*u+16*groups>len)return 0;
    for(unsigned i=0;i<n;i++,p+=12){
        Point v={real32(t+p),real32(t+p+4),real32(t+p+8)};
        if(!(fabsf(v.x)<2 && fabsf(v.y)<2 && fabsf(v.z)<2))return 0;
        if(part==2)v.x=-v.x;
        rest_pose[base+i]=v;limb[base+i]=part;
    }
    unsigned table=p+8*u;
    p=table+16*groups;
    for(unsigned g=0;g<groups;g++){
        unsigned nf=le(t+table+16*g);
        if(nf>2400-actor.f || nf*20>len-p)return 0;
        for(unsigned j=0;j<nf;j++,p+=20){
            unsigned short *f=actor.tri[actor.f];
            for(int k=0;k<3;k++){
                unsigned v=word(t+p+2*k);
                if(v>=n)return 0;
                f[k]=base+v;
            }
            Point a=rest_pose[f[0]],b=rest_pose[f[1]],c=rest_pose[f[2]];
            float x=(b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y);
            float y=(b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z);
            float z=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
            float shade=.58f+.42f*fabsf(.36f*x-.48f*y+.8f*z)/sqrtf(x*x+y*y+z*z+1e-14f);
            unsigned color=0xff000000;
            for(int h=0;h<24;h+=8)color|=(unsigned)(((colors[part][g]>>h)&255)*shade)<<h;
            paint[actor.f++]=color;
        }
    }
    actor.n+=n;return 1;
}
static void pose_player(Walker w,float facing,float phase,float speed){
    float s=sinf(facing),c=cosf(facing),stride=sinf(phase)*speed,lift=cosf(phase)*speed;
    for(int i=0;i<actor.n;i++){
        Point a=rest_pose[i];int k=limb[i];
        if(k==1 || k==2){
            float sign=k==1?1:-1;
            a.x+=sign*.135f;a.y+=sign*.22f*stride+.10f;a.z+=-.30f+.16f*larger(0,sign*lift);
        }else{
            a.z+=.04f*fabsf(lift);
            if(k==5 || k==7){
                float sign=k==5?1:-1;
                a.x+=sign*.35f;a.y-=sign*.18f*stride;a.z+=.27f;
            }
        }
        actor.v[i]=(Point){w.x-1.1f*(a.x*c+a.y*s),w.y+1.1f*(a.x*s-a.y*c),w.z+1.1f*(a.z+.44f)};
    }
}
static Walker shots[3];
static int shot_count;
typedef struct {float left,right,bottom,top;} Bounds;
static Bounds walls[5][2400];
// One-unit XY buckets. Overflow or out-of-range queries use the full scan.
static int heads[24][24],next_wall[32768],wall_id[32768],links_used;
static void wall_bounds(void){
    links_used=0;
    memset(heads,0,sizeof heads);
    for(int j=1;j<part_count;j++){
        RoomPart *m=room+j;
        for(int i=0;i<m->f;i++){
            unsigned short *f=m->tri[i];
            Point a=m->v[f[0]],b=m->v[f[1]],c=m->v[f[2]];
            walls[j][i]=(Bounds){smaller(a.x,smaller(b.x,c.x))-.21f,larger(a.x,larger(b.x,c.x))+.21f,
                smaller(a.y,smaller(b.y,c.y))-.21f,larger(a.y,larger(b.y,c.y))+.21f};
            if(j!=1 && j!=3)continue;
            Bounds box=walls[j][i];
            int x0=bound((int)floorf(box.left)+12,24),x1=bound((int)floorf(box.right)+13,24);
            int y0=bound((int)floorf(box.bottom)+12,24),y1=bound((int)floorf(box.top)+13,24);
            for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
                if(links_used>=32767)continue;
                int k=++links_used;
                wall_id[k]=j*2400+i;
                next_wall[k]=heads[y][x];heads[y][x]=k;
            }
        }
    }
}
static int load_cell(void){
    shot_count=0;actor_ready=show_actor=actor.n=actor.f=0;
    const int pieces[]={956,973,973,989,1010,1029,1042,1141};
    int loaded_parts=0;
    Byte h[84],refs[88];
    if(entries[1001].key!=0xdb001435 || entries[1002].key!=0xff001435 ||
       !inspect(1001,h) || le(h)<88 || !readat(entries[1001].pos+4,refs,88))return 0;
    unsigned used=inflate_bank(1002),p=0;
    const int objects[]={2683,2686,2687,2689,2690};
    const int models[]={2896,2903,2906,2909,2912};
    const int verts[]={123,903,20,121,36},faces[]={191,1645,21,196,39};
    float matrix[5][16]={0};
    int loaded=0;
    for(int i=0;i<=3618;i++){
        if(used-p<4)break;
        unsigned len=le(bank+p);p+=4;
        if(len>used-p)break;
        if(!i && (len!=88 || memcmp(refs,bank+p,88)))break;
        while(loaded_parts<8 && i==pieces[loaded_parts]){
            if(!piece(bank+p,len,loaded_parts))break;
            loaded_parts++;
        }
        for(int j=0;j<5;j++)if(i==objects[j]){
            if(len<86 || memcmp(bank+p,".gao",4))goto finish;
            for(int k=0;k<16;k++){
                matrix[j][k]=real32(bank+p+22+4*k);
                if(!(fabsf(matrix[j][k])<100))goto finish;
            }
        }
        if(i==3174 || i==3527 || i==3618){
            if(len<86 || memcmp(bank+p,".gao",4))break;
            float pos[3]={0},dir[3]={0};
            for(int h=0;h<3;h++)for(int l=0;l<3;l++){
                float b=matrix[1][4*h+l];
                pos[h]+=(real32(bank+p+70+4*l)-matrix[1][12+l])*b;
                dir[h]+=real32(bank+p+38+4*l)*b;
            }
            if(fabsf(pos[0])<50 && fabsf(pos[1])<50 && fabsf(pos[2])<50 &&
               fabsf(dir[0])<1.01f && fabsf(dir[1])<1.01f && fabsf(dir[2])<=1)
                shots[shot_count++]=(Walker){pos[0],pos[1],pos[2]-1.6f,atan2f(dir[0],dir[1]),asinf(dir[2])};
        }
        if(loaded<5 && i==models[loaded]){
            int j=loaded,n=verts[j];
            if(used-p-len<12+n*4 || le(bank+p+len)!=8+n*4 ||
               !read_part(room+j,bank+p,len,j==0?1612:j==1?11108:40,n,faces[j]))break;
            // Row-vector local transform followed by inverse orthogonal shell basis.
            if(j>=2)for(int k=0;k<n;k++){
                Point a=room[j].v[k];float world[3],local[3]={0};
                float *o=matrix[j],*base=matrix[1];
                for(int h=0;h<3;h++)
                    world[h]=a.x*o[h]+a.y*o[4+h]+a.z*o[8+h]+o[12+h]-base[12+h];
                for(int h=0;h<3;h++)for(int l=0;l<3;l++)local[h]+=world[l]*base[4*h+l];
                if(!(fabsf(local[0])<64 && fabsf(local[1])<64 && fabsf(local[2])<64))goto finish;
                room[j].v[k]=(Point){local[0],local[1],local[2]};
            }
            loaded++;
        }
        p+=len;
    }
finish:
    free(bank);bank=NULL;
    actor_ready=loaded_parts==8;part_count=loaded;wall_bounds();have_tiles=textured=loaded>=2 && cache_tiles();
    return loaded>=2;
}
static int ground(float x,float y,float *z){
    RoomPart *m=room;
    for(int i=0;i<m->f;i++){
        unsigned short *f=m->tri[i];
        Point a=m->v[f[0]],b=m->v[f[1]],c=m->v[f[2]];
        float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if(det<.00001f)continue;
        float u=(x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x);
        float v=(y-a.y)*(b.x-a.x)-(x-a.x)*(b.y-a.y);
        if(u>=0 && v>=0 && u+v<=det){
            *z=a.z+((b.z-a.z)*u+(c.z-a.z)*v)/det;
            return 1;
        }
    }
    return 0;
}
// Intersect the shell with a horizontal plane at torso height.
static inline int hits_wall(int part,int i,float x,float y,float z){
        RoomPart *m=room+part;
        Bounds bnd=walls[part][i];
        if(x<bnd.left || x>bnd.right || y<bnd.bottom || y>bnd.top)return 0;
        unsigned short *f=m->tri[i];
        Point cut[2];int count=0;
        for(int j=0;j<3;j++){
            Point a=m->v[f[j]],b=m->v[f[(j+1)%3]];
            if((a.z>z)==(b.z>z))continue;
            float t=(z-a.z)/(b.z-a.z);
            cut[count++]=(Point){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),z};
        }
        if(count!=2)return 0;
        float dx=cut[1].x-cut[0].x,dy=cut[1].y-cut[0].y;
        float u=x-cut[0].x,v=y-cut[0].y;
        float t=smaller(1,larger(0,(u*dx+v*dy)/(dx*dx+dy*dy+.000001f)));
        u-=t*dx;v-=t*dy;
        if(u*u+v*v<.04f)return 1;
        return 0;
}
static int blocked(float x,float y,float z){
    if(links_used<32767 && x>=-12 && x<12 && y>=-12 && y<12){
        for(int k=heads[12+(int)floorf(y)][12+(int)floorf(x)];k;k=next_wall[k]){
            int id=wall_id[k];
            if(hits_wall(id/2400,id%2400,x,y,z))return 1;
        }
    }else{
        for(int j=1;j<part_count;j+=2)for(int i=0;i<room[j].f;i++)
            if(hits_wall(j,i,x,y,z))return 1;
    }
    return 0;
}
static void walk_to(Walker *w,float x,float y){
    float z,tmp;
    if(ground(x,y,&z) && fabsf(z-w->z)<.38f && ground(x+.2f,y,&tmp) &&
       ground(x-.2f,y,&tmp) && ground(x,y+.2f,&tmp) && ground(x,y-.2f,&tmp) && !blocked(x,y,z+1)){
        w->x=x;w->y=y;w->z=z;
    }
}
static float cell_depth[CH][CW];
static unsigned cell_pixel[CH][CW];
static float actor_depth[CH][CW];
static unsigned actor_pixel[CH][CW];
static inline Point project_cell(Point v){
    v.z=1/v.z;
    v.x=120+135*v.x*v.z;
    v.y=68-135*v.y*v.z;
    return v;
}
static inline void fill_tri(Point a,Point b,Point c,unsigned color,UV *uv,int mat){
    float (*depth_out)[CW]=mat==255?actor_depth:cell_depth;
    unsigned (*pixel_out)[CW]=mat==255?actor_pixel:cell_pixel;
    float dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y,d=dx*ey-dy*ex;
    if(fabsf(d)<.0001f)return;
    int x0=bound(smaller(a.x,smaller(b.x,c.x)),CW),x1=bound(larger(a.x,larger(b.x,c.x))+1,CW);
    int y0=bound(smaller(a.y,smaller(b.y,c.y)),CH),y1=bound(larger(a.y,larger(b.y,c.y))+1,CH);
    float inv=1/d;
    float ua=uv[0].u*a.z,ub=uv[1].u*b.z-ua,uc=uv[2].u*c.z-ua;
    float va=uv[0].v*a.z,vb=uv[1].v*b.z-va,vc=uv[2].v*c.z-va;
    for(int y=y0;y<y1;y++){
        float u=((x0-a.x)*ey-(y-a.y)*ex)*inv,v=((y-a.y)*dx-(x0-a.x)*dy)*inv;
        for(int x=x0;x<x1;x++,u+=ey*inv,v-=dy*inv){
            if(u<-.00001f || v<-.00001f || u+v>1.00001f)continue;
            float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
            if(z>depth_out[y][x]){depth_out[y][x]=z;unsigned col=color;
                if(textured && mat!=255){
                    float scale_uv=128.f/z;
                    int tx=(int)((ua+u*ub+v*uc)*scale_uv+8192)&127;
                    int ty=(int)((va+u*vb+v*vc)*scale_uv+8192)&127;
                    unsigned light=tiles[mat][ty][tx];
                    col=0xff000000;
                    for(int ch=0;ch<24;ch+=8){
                        unsigned c=(color>>ch)&255,l=(light>>ch)&255;
                        col|=(unsigned)bound((c*l+96)/192,255)<<ch;
                    }
                }
                pixel_out[y][x]=col;}
        }
    }
}
static void draw_layer(Walker w,int layer){
    memset(layer?actor_depth:cell_depth,0,sizeof cell_depth);
    float s=sinf(w.yaw),c=cosf(w.yaw),sp=sinf(w.pitch),cp=cosf(w.pitch);
    for(int j=layer?part_count:0;j<part_count+layer;j++){
        int player=j==part_count;
        RoomPart *m=player?&actor:room+j;
        static Point views[2][1250],screens[2][1250];
        static Byte masks[2][1250];
        Point *view=views[layer],*screen=screens[layer];
        Byte *mask=masks[layer];
        for(int i=0;i<m->n;i++){
            Point p=m->v[i];
            float x=p.x-w.x,y=p.y-w.y,z=p.z-w.z-1.6f,f=x*s+y*c;
            Point v={x*c-y*s,z*cp-f*sp,f*cp+z*sp};
            view[i]=v;
            mask[i]=(v.z<.08f) | ((v.x < -v.z)<<1) | ((v.x > v.z)<<2) |
                ((v.y < -.55f*v.z)<<3) | ((v.y > .55f*v.z)<<4);
            if(v.z>=.08f)screen[i]=project_cell(v);
        }
        for(int i=0;i<m->f;i++){
            unsigned short *f=m->tri[i];
            int a0=f[0],a1=f[1],a2=f[2];
            if(mask[a0]&mask[a1]&mask[a2])continue;
            int clip=(mask[a0]|mask[a1]|mask[a2])&1;
            if(player && !clip){
                fill_tri(screen[a0],screen[a1],screen[a2],paint[i],m->tex[i],255);
                continue;
            }
            Point poly[4];UV uv[4];int k=0;
            if(!clip){
                k=3;
                for(int h=0;h<3;h++){poly[h]=screen[f[h]];uv[h]=m->tex[i][h];}
            }else
            for(int h=0;h<3;h++){
                Point a=view[f[h]],b=view[f[(h+1)%3]];
                UV ta=m->tex[i][h],tb=m->tex[i][(h+1)%3];
                if(a.z>=.08f){uv[k]=ta;poly[k++]=screen[f[h]];}
                if((a.z>=.08f)!=(b.z>=.08f)){
                    float t=(.08f-a.z)/(b.z-a.z);
                    uv[k]=(UV){ta.u+t*(tb.u-ta.u),ta.v+t*(tb.v-ta.v)};
                    poly[k++]=project_cell((Point){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),.08f});
                }
            }
            if(k<3)continue;
            unsigned color=0xff000000;
            if(player)color=paint[i];else for(int ch=0;ch<24;ch+=8){
                int sum=0;
                for(int h=0;h<3;h++)sum+=(m->rgb[f[h]]>>ch)&255;
                color|=bound(10+sum/2,255)<<ch;
            }
            fill_tri(poly[0],poly[1],poly[2],color,uv,player?255:m->mat[i]);
            if(k==4)fill_tri(poly[0],poly[2],poly[3],color,(UV[]){uv[0],uv[2],uv[3]},player?255:m->mat[i]);
        }
    }
 }
#ifdef VITA_TEST
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr/semaphore.h>
// Single outstanding job per lane. The next producer waits before reusing its data.
typedef struct {
    SceUID thread,ready,done;
    int pending,stop;
    void (*run)(void);
} Lane;
static Lane display_lane,actor_lane;
static Walker actor_cam;
static SceDisplayFrameBuf cell_fb;
static unsigned copy_us,wait_us;
static void actor_job(void){draw_layer(actor_cam,1);}
static void display_job(void){
    static uint32_t line[960];
    unsigned begin=sceKernelGetProcessTimeLow();
    sceDisplayWaitVblankStart();
    unsigned start=sceKernelGetProcessTimeLow();
    for(int y=0;y<DH;y++){
        for(int x=0;x<DW;x++)line[2*x]=line[2*x+1]=stage[y][x];
        uint32_t *p=(uint32_t*)cell_fb.base+2*y*cell_fb.pitch;
        memcpy(p,line,sizeof line);memcpy(p+cell_fb.pitch,line,sizeof line);
    }
    copy_us+=sceKernelGetProcessTimeLow()-start;
    wait_us+=start-begin;
}
static int lane_main(SceSize size,void *arg){
    Lane *lane;
    memcpy(&lane,arg,sizeof lane);
    for(;;){
        if(sceKernelWaitSema(lane->ready,1,NULL)<0)return 1;
        if(lane->stop)return 0;
        lane->run();
        sceKernelSignalSema(lane->done,1);
    }
}
static void lane_wait(Lane *l){
    if(l->pending){sceKernelWaitSema(l->done,1,NULL);l->pending=0;}
}
static void lane_close(Lane *l){
    lane_wait(l);
    if(l->thread>=0){
        l->stop=1;sceKernelSignalSema(l->ready,1);
        sceKernelWaitThreadEnd(l->thread,NULL,NULL);sceKernelDeleteThread(l->thread);
    }
    if(l->ready>=0)sceKernelDeleteSema(l->ready);
    if(l->done>=0)sceKernelDeleteSema(l->done);
    l->thread=l->ready=l->done=-1;
}
static void lane_open(Lane *l,void (*run)(void),int cpu,const char *name){
    *l=(Lane){-1,-1,-1,0,0,run};
    l->ready=sceKernelCreateSema("cell_ready",0,0,1,NULL);
    l->done=sceKernelCreateSema("cell_done",0,0,1,NULL);
    if(l->ready<0 || l->done<0){lane_close(l);return;}
    l->thread=sceKernelCreateThread(name,lane_main,0x10000100,65536,0,cpu,NULL);
    if(l->thread<0){lane_close(l);return;}
    if(sceKernelStartThread(l->thread,sizeof l,&l)<0){
        sceKernelDeleteThread(l->thread);l->thread=-1;lane_close(l);
    }
}
static void lane_submit(Lane *l){
    if(l->thread>=0 && sceKernelSignalSema(l->ready,1)>=0)l->pending=1;
    else l->run();
}
#endif

static unsigned stalled;
static void draw_cell(Walker w){
#ifdef VITA_TEST
    if(show_actor){actor_cam=w;lane_submit(&actor_lane);}
    draw_layer(w,0);
    lane_wait(&actor_lane);
    // Previous frame owns stage until the display copy completes.
    unsigned before=sceKernelGetProcessTimeLow();
    lane_wait(&display_lane);
    stalled=sceKernelGetProcessTimeLow()-before;
#else
    draw_layer(w,0);
    if(show_actor)draw_layer(w,1);
#endif
    for(int y=0;y<CH;y++)for(int x=0;x<CW;x++){
        unsigned col=cell_depth[y][x]?cell_pixel[y][x]:0xff553526;
        if(show_actor && actor_depth[y][x]>cell_depth[y][x]){cell_depth[y][x]=actor_depth[y][x];col=actor_pixel[y][x];}
        stage[2*y][2*x]=stage[2*y][2*x+1]=stage[2*y+1][2*x]=stage[2*y+1][2*x+1]=col;
    }
}
// Keep the camera inside the sampled floor and shorten its arm near walls.
static Walker follow_player(Walker w){
    Walker cam=w;
    float s=sinf(w.yaw),c=cosf(w.yaw),dist=0;
    for(int i=1;i<=16;i++){
        float d=i*.20f,x=w.x-d*s,y=w.y-d*c,z;
        if(!ground(x,y,&z) || blocked(x,y,w.z+1.35f))break;
        dist=d;
    }
    if(dist<1.0f){show_actor=0;return cam;}
    cam.x-=s*dist;cam.y-=c*dist;
    cam.pitch=smaller(.18f,larger(-.85f,w.pitch-.24f));
    cam.z=w.z-.65f-dist*tanf(cam.pitch);
    return cam;
}
#include "tour.h"
#ifdef VITA_TEST
static int cell_session(void){
    int play_next=0;
    SceDisplayFrameBuf fb={0};fb.size=sizeof fb;
    if(sceDisplayGetFrameBuf(&fb,SCE_DISPLAY_SETBUF_IMMEDIATE)<0 || !fb.base ||
       fb.width!=960 || fb.height!=544 || fb.pitch<960 || fb.pixelformat || !load_cell()){
        say("Cell unavailable\n");sceKernelDelayThread(1200000);return 0;
    }
    textured=have_tiles;
    Walker start={-1,-1,0,0,0};
    if(!ground(start.x,start.y,&start.z))return 0;
    Walker w=start;
    int third=actor_ready;
    float facing=0,phase=0,speed=0;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    unsigned prev=buttons(),last=sceKernelGetProcessTimeLow(),window=last;
    int shot=-1,hud=1,frames=0,fps=0;
    unsigned work=0,avg_ms=0,avg_copy=0,avg_wait=0;
    cell_fb=fb;copy_us=wait_us=0;
    lane_open(&actor_lane,actor_job,SCE_KERNEL_CPU_MASK_USER_1,"rrr_actor");
    lane_open(&display_lane,display_job,SCE_KERNEL_CPU_MASK_USER_2,"rrr_present");
    for(;;){
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<=0){sceKernelDelayThread(10000);continue;}
        unsigned key=pad.buttons&~prev;prev=pad.buttons;
        if(key&SCE_CTRL_CIRCLE)break;
        if(tour.stage<SONGS && ((key&SCE_CTRL_START) ||
           (shot<0 && (key&SCE_CTRL_CROSS) && at_gate(w,tour.stage)))){
            play_next=1;break;
        }
        if(tour.stage==SONGS && (key&SCE_CTRL_START))tour=(Tour){0};
        if((key&SCE_CTRL_RTRIGGER) && actor_ready){third=!third;shot=-1;w.pitch=0;}
        if((key&SCE_CTRL_SQUARE) && have_tiles)textured=!textured;
        if(key&SCE_CTRL_SELECT)hud=(hud+1)%3;
        if(key&SCE_CTRL_TRIANGLE)shot=shot+1>=shot_count?-1:shot+1;
        if(key&SCE_CTRL_CROSS){w=start;shot=-1;facing=phase=speed=0;}
        unsigned now=sceKernelGetProcessTimeLow();
        float dt=smaller(.05f,(now-last)*.000001f);last=now;
        if(shot<0){
        w.yaw+=axis(pad.rx)*dt*2.4f;
        w.pitch=smaller(1.45f,larger(-1.45f,w.pitch-axis(pad.ry)*dt*1.9f));
        float dx=axis(pad.lx),dy=-axis(pad.ly);
        float ox=w.x,oy=w.y;
        if(dx || dy){
            float step=dt*2.8f/larger(1,sqrtf(dx*dx+dy*dy)),s=sinf(w.yaw),c=cosf(w.yaw);
            walk_to(&w,w.x+step*(dx*c+dy*s),w.y);
            walk_to(&w,w.x,w.y+step*(dy*c-dx*s));
        }
        float mx=w.x-ox,my=w.y-oy,d=sqrtf(mx*mx+my*my);
        if(d>.0001f)facing=atan2f(mx,my);
        phase=fmodf(phase+d*5.2f,6.283185f);
        speed=smaller(1,d/larger(.0001f,dt*2.8f));
        }
        show_actor=third && shot<0;
        Walker camera=shot>=0?shots[shot]:show_actor?follow_player(w):w;
        if(show_actor)pose_player(w,facing,phase,speed);
        draw_cell(camera);
        unsigned end=sceKernelGetProcessTimeLow();
        work+=end-now-stalled;
        frames++;
        if(end-window>=1000000){
            fps=(frames*1000000u+(end-window)/2)/(end-window);
            avg_ms=(work+frames*500u)/(frames*1000u);
            avg_copy=(copy_us+frames*500u)/(frames*1000u);
            avg_wait=(wait_us+frames*500u)/(frames*1000u);
            copy_us=wait_us=work=frames=0;window=end;
        }
        if(hud){
            char label[80];
            snprintf(label,sizeof label,"020  %d FPS  DRAW %u  WAIT %u  COPY %u MS  %s  %s  %s",fps,avg_ms,avg_wait,avg_copy,
                actor_lane.thread>=0 && display_lane.thread>=0?"PAR":"SAFE",textured?"TEX":"FLAT",shot>=0?"CAM":show_actor?"THIRD":"FIRST");
            box(0,0,DW,16,INK);caption(-1,4,1,ICE,label);
            box(0,256,DW,16,INK);
            caption(-1,260,1,WHITE,"STICKS MOVE LOOK   R VIEW   X RESET   SQUARE TEX   TRIANGLE CAM   O MENU");
        }
        if(hud==1 && shot<0){
            if(tour.stage<SONGS)tour_map(w);
            else {box(0,0,DW,16,INK);caption(-1,4,1,GOLD,"TOUR COMPLETE   START NEW TOUR   O FREE PLAY");}
        }
        lane_submit(&display_lane);
    }
    lane_close(&display_lane);lane_close(&actor_lane);
    return play_next;
}
static void cell_view(void){
    FILE *f=fopen(ROOT "tour-v1.sav","rb");
    read_tour(f,&tour);
    if(f)fclose(f);
    while(cell_session())tour_round();
}
#endif
