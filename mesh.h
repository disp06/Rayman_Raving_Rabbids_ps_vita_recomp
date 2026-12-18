#include <math.h>
enum { MW=544,MH=464,MODELS=7 };
typedef struct { float x,y,z; } Point;
typedef struct { float u,v; } UV;
typedef struct { unsigned short v[3],uv[3],group; } Face;
typedef struct {unsigned short vertex,bone;float weight;} Influence;
typedef struct {
    Influence weights[2400];
    Point pivot[23];
    float basis[23][3][3];
    unsigned links;
    int nv,nu,nf,bones;
    Point v[1200];
    UV uv[1000];
    Face f[2048];
} Mesh;
static Mesh meshes[MODELS+1];
static unsigned short word(const Byte *p) {return p[0]+256*p[1];}
static float real32(const Byte *p) {float x;memcpy(&x,p,4);return x;}

// Seven verified bind-pose records in the Steam credits world.
static int parse_mesh(Mesh *m,const Byte *t,unsigned size) {
    if(size<48 || le(t)!=1 || le(t+4)!=0xc0de2002 || le(t+36)!=0xc0de2002 ||
       le(t+size-4)!=0xc0de2009) return 0;
    unsigned n=le(t+12),colors=le(t+20),u=le(t+24),groups=le(t+28);
    if(!n || n>1200 || colors>n || !u || u>1000 || !groups || groups>3) return 0;
    m->nv=n;m->nu=u;m->nf=0;m->bones=word(t+42);
    unsigned p=44,seen=0;
    float sums[1200]={0};
    m->links=0;
    if(m->bones!=22 && m->bones!=1) return 0;
    for(int j=0;j<m->bones;j++) {
        if(size-p<72) return 0;
        unsigned span=72+4*word(t+p+2);
        if(span>size-p) return 0;
        unsigned bone=word(t+p),count=word(t+p+2);
        if(bone>=23 || (seen&(1u<<bone)) || count>2400-m->links) return 0;
        seen|=1u<<bone;
        for(int row=0;row<3;row++) for(int col=0;col<3;col++) {
            float v=real32(t+p+4+16*row+4*col);
            if(!(fabsf(v)<1.01f)) return 0;
            m->basis[bone][row][col]=v;
        }
        // Row-vector inverse bind: pivot = -translation * transpose(rotation).
        float pivot[3]={0};
        for(int k=0;k<3;k++) {
            for(int l=0;l<3;l++)
                pivot[k]-=real32(t+p+52+4*l)*real32(t+p+4+k*16+l*4);
            if(!(fabsf(pivot[k])<4)) return 0;
        }
        m->pivot[bone]=(Point){pivot[0],pivot[1],pivot[2]};
        for(unsigned k=0;k<count;k++) {
            const Byte *link=t+p+72+4*k;
            unsigned v=word(link);
            uint32_t bits=(uint32_t)word(link+2)<<16;
            float w; memcpy(&w,&bits,4);
            if(v>=n || !(w>0 && w<=1)) return 0;
            sums[v]+=w;
            m->weights[m->links++]=(Influence){v,bone,w};
        }
        p+=span;
    }
    for(unsigned k=0;k<n;k++) if(sums[k]<.99f || sums[k]>1.01f) return 0;
    for(unsigned k=0;k<m->links;k++) m->weights[k].weight/=sums[m->weights[k].vertex];
    if(size-p<12*n+4*colors+8*u+16*groups) return 0;
    for(unsigned j=0;j<n;j++,p+=12) {
        Point v={real32(t+p),real32(t+p+4),real32(t+p+8)};
        if(!(fabsf(v.x)<2 && fabsf(v.y)<2 && fabsf(v.z)<2)) return 0;
        m->v[j]=v;
    }
    p+=4*colors;
    for(unsigned j=0;j<u;j++,p+=8) {
        UV v={real32(t+p),real32(t+p+4)};
        if(!(fabsf(v.u)<32 && fabsf(v.v)<32)) return 0;
        m->uv[j]=v;
    }
    unsigned table=p;p+=16*groups;
    for(unsigned g=0;g<groups;g++) {
        unsigned count=le(t+table+16*g);
        if(count>2048u-m->nf || count*20>size-p) return 0;
        for(unsigned j=0;j<count;j++,p+=20) {
            Face *f=&m->f[m->nf++];
            f->group=g;
            for(int k=0;k<3;k++) {
                f->v[k]=word(t+p+2*k);f->uv[k]=word(t+p+6+2*k);
                if(f->v[k]>=n || f->uv[k]>=u) return 0;
            }
        }
    }
    return m->nf>0;
}
#include "clips.h"
static int load_models(void) {
    const unsigned offsets[]={0x8b7bf,0x97eb7,0x118b04,0x13edc9,0x1549d1,0x228f78,0x350fd0,0xa48db};
    unsigned bytes=inflate_bank(171);
    int ok=1;
    for(int i=0;i<=MODELS;i++) {
        unsigned p=offsets[i];
        if(bytes<p+4 || le(bank+p)>bytes-p-4 || !parse_mesh(&meshes[i],bank+p+4,le(bank+p))) {
            say("Invalid mesh %d\n",i);ok=0;break;
        }
    }
    if(ok && !read_clips(bytes)) {say("Invalid clips\n");ok=0;}
    free(bank);bank=NULL;
    if(!ok || !load_bank(185)) return 0;
    if(ni<170) {free(bank);bank=NULL;return 0;}
    return 1;
}
// World-space joint deltas about the rest pivots. Parent links and angles
// are preview choreography, independent of Jade's animation clip format.
typedef struct {float m[3][3];Point d;} Rigid;
static Point transform(Rigid a,Point v) {
    return (Point){
        a.d.x+a.m[0][0]*v.x+a.m[0][1]*v.y+a.m[0][2]*v.z,
        a.d.y+a.m[1][0]*v.x+a.m[1][1]*v.y+a.m[1][2]*v.z,
        a.d.z+a.m[2][0]*v.x+a.m[2][1]*v.y+a.m[2][2]*v.z};
}
static Rigid bend(Rigid parent,Point p,int axis,float angle) {
    Rigid out=parent;
    int a=(axis+1)%3,b=(axis+2)%3;
    float c=cosf(angle),s=sinf(angle);
    for(int k=0;k<3;k++){
        out.m[k][a]=parent.m[k][a]*c+parent.m[k][b]*s;
        out.m[k][b]=parent.m[k][b]*c-parent.m[k][a]*s;
    }
    Point old=transform(parent,p),now=transform(out,p);
    out.d.x+=old.x-now.x;out.d.y+=old.y-now.y;out.d.z+=old.z-now.z;
    return out;
}
static Point posed[MODELS+1][1200];
static int active_pose=-1;
static void deform(int id,Rigid *joint) {
    Mesh *m=&meshes[id];
    Point *out=posed[id];
    memset(out,0,m->nv*sizeof(Point));
    for(unsigned j=0;j<m->links;j++) {
        Influence w=m->weights[j];
        Point v=transform(joint[id==MODELS?18:w.bone],m->v[w.vertex]);
        out[w.vertex].x+=v.x*w.weight;
        out[w.vertex].y+=v.y*w.weight;
        out[w.vertex].z+=v.z*w.weight;
    }
}
static Rigid compose_rotation(Rigid a,Rigid b) {
    Rigid v={0};
    for(int i=0;i<3;i++) for(int j=0;j<3;j++)
        for(int k=0;k<3;k++) v.m[i][j]+=a.m[i][k]*b.m[k][j];
    return v;
}
static Rigid rotation(Quaternion q) {
    float x=q.x,y=q.y,z=q.z,w=q.w;
    return (Rigid){.m={{1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)},
        {2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)},
        {2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)}}};
}
static void run_clip(int id,int clip,float tick) {
    const Clip *c=clips+clip;
    Mesh *m=&meshes[id];
    Rigid joint[23]={0},world[23]={0};
    const int target[]={0,4,-1,17,18,5,6,7,8,11,12,13,14};
    const int parent[]={-1,0,4,4,17,4,5,6,7,4,11,12,13};
    Quaternion move=sample_key(&c->track[13],tick,1);
    Rigid belly={0};
    for(int a=0;a<13;a++) {
        int b=target[a],p=parent[a];
        Rigid local=rotation(sample_key(&c->track[a],tick,0));
        if(a==1) {belly=compose_rotation(world[0],local);continue;}
        if(a==2) {b=4;p=0;}
        world[b]=a==0?local:compose_rotation(a==2?belly:world[p],local);
        Rigid inv={0};
        for(int j=0;j<3;j++) for(int k=0;k<3;k++) inv.m[j][k]=m->basis[b][k][j];
        joint[b]=compose_rotation(world[b],inv);
        Point base=m->pivot[b];
        Point to=b?transform(joint[p],base):(Point){move.x,move.y,move.z-.46f};
        Point from=transform(joint[b],base);
        joint[b].d=(Point){to.x-from.x,to.y-from.y,to.z-from.z};
    }
    joint[1]=joint[2]=joint[0];
    joint[9]=joint[10]=joint[8];
    joint[15]=joint[16]=joint[14];
    for(int k=19;k<=22;k++) joint[k]=joint[18];
    active_pose=id;
    deform(id,joint);deform(MODELS,joint);
}

static void animate(int id,int mode,float time) {
    active_pose=mode==3?-1:id;
    if(active_pose<0) return;
    Point *p=meshes[id].pivot;
    Rigid root={.m={{1,0,0},{0,1,0},{0,0,1}}},joint[23];
    float cycle=time*3.14159265f,breath=sinf(cycle);
    float wave=mode==1?1.f:0.f;
    float hop=mode==2?fabsf(sinf(cycle)):0;
    root.d.z=.28f*hop;
    for(int j=0;j<23;j++) joint[j]=root;
    joint[4]=bend(root,p[4],1,.045f*breath);
    joint[17]=bend(joint[4],p[17],0,.055f*breath-.18f*hop);
    joint[18]=bend(joint[17],p[18],2,.20f*sinf(cycle*.5f));
    for(int side=0;side<2;side++) {
        int arm=5+side*6,ear=19+side*2;
        float sign=side?-1:1;
        joint[ear]=bend(joint[18],p[ear],1,sign*(.16f*breath+.21f*hop));
        joint[ear+1]=bend(joint[ear],p[ear+1],0,.23f*sinf(cycle-.8f));
        joint[arm]=joint[17];
        float raise=(side?0:wave*1.14f)+hop*.85f+.07f*breath;
        joint[arm+1]=bend(joint[arm],p[arm+1],1,-sign*raise);
        float elbow=side?0:wave*(.67f+.34f*sinf(3*cycle));
        joint[arm+2]=bend(joint[arm+1],p[arm+2],1,-sign*elbow);
        for(int j=3;j<6;j++) joint[arm+j]=joint[arm+2];
        joint[side+1]=bend(root,p[side+1],0,.38f*hop);
    }
    deform(id,joint);
    deform(MODELS,joint);
}

static uint32_t frame[MH][MW];
static float depth[MH][MW];
static Point projected[1200];
static int bound(int x,int max) {return x<0?0:x>max?max:x;}
static int iris=1, scale=1, cached=-1;
static uint32_t texels[512*512];
static void cache_skin(int skin) {
    if(cached==skin) return;
    Image im=images[skin];
    cached=-1;
    if(im.w>512 || im.h>512) return;
    for(int y=0;y<im.h;y++) for(int x=0;x<im.w;x++)
        texels[y*im.w+x]=pixel(im,x,y,2);
    cached=skin;
}
static inline float wrap_uv(float x) {
    if(x>=0 && x<1) return x;
    x-=(int)x;
    return x<0?x+1:x;
}
static inline float smaller(float a,float b) {return a<b?a:b;}
static inline float larger(float a,float b) {return a>b?a:b;}
static void draw_mesh(int id,float yaw,float pitch,float zoom,int skin,int flip) {
    Mesh *m=&meshes[id];
    const Point *verts=(active_pose>=0 && (id==active_pose || id==MODELS))?posed[id]:m->v;
    int width=(MW+scale-1)/scale,height=(MH+scale-1)/scale;
    if(id!=MODELS) cache_skin(skin);
    if(id!=MODELS) for(int y=0;y<height;y++) {
        memset(depth[y],0,width*sizeof(float));
        unsigned shade=18+18*y/height;
        for(int x=0;x<width;x++) frame[y][x]=0xff100800+shade*0x010101;
    }
    float ca=cosf(yaw),sa=sinf(yaw),cb=cosf(pitch),sb=sinf(pitch);
    for(int i=0;i<m->nv;i++) {
        Point v=verts[i];v.z-=.38f;
        float x=v.x*ca-v.y*sa,d=v.x*sa+v.y*ca;
        float z=v.z*cb-d*sb,dist=4+d*cb+v.z*sb;
        float inv=1.f/larger(1,dist);
        projected[i]=(Point){width*.5f+x*(zoom/scale)*inv,height*.5f-z*(zoom/scale)*inv,inv};
    }
    for(int f=0;f<m->nf;f++) {
        Face tri=m->f[f];
        Point a=projected[tri.v[0]],b=projected[tri.v[1]],c=projected[tri.v[2]];
        UV s=m->uv[tri.uv[0]],t=m->uv[tri.uv[1]],r=m->uv[tri.uv[2]];
        float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
        float area=bx*cy-cx*by;
        if((scale>1 && id<3 && area>0) || fabsf(area)<.001f) continue;
        // Sort edges for half-open scanlines through pixel centers.
        Point top=a,mid=b,bot=c;
        if(top.y>mid.y) {Point tmp=top;top=mid;mid=tmp;}
        if(mid.y>bot.y) {Point tmp=bot;bot=mid;mid=tmp;}
        if(top.y>mid.y) {Point tmp=top;top=mid;mid=tmp;}
        int y0=bound((int)(top.y+.5f),height),y1=bound((int)(bot.y+.5f),height);
        if(y0>=y1) continue;
        float slope=(bot.x-top.x)/(bot.y-top.y);
        float upper=mid.y>top.y?(mid.x-top.x)/(mid.y-top.y):0;
        float lower=bot.y>mid.y?(bot.x-mid.x)/(bot.y-mid.y):0;
        float inv=1.f/area;
        Image im=images[skin];
        // Unresolved costume materials use a two-sided matte preview.
        int matte=id==5 || ((id==3 || id==4) && tri.group!=1) || (id==6 && tri.group==1);
        unsigned paint=0;
        if(matte) {
            Point A=verts[tri.v[0]],B=verts[tri.v[1]],C=verts[tri.v[2]];
            float l=B.x-A.x,h=B.y-A.y,d=B.z-A.z;
            float e=C.x-A.x,fv=C.y-A.y,g=C.z-A.z;
            float nx=h*g-d*fv,ny=d*e-l*g,nz=l*fv-h*e;
            float light=fabsf(.34f*nx-.74f*ny+.57f*nz)/sqrtf(nx*nx+ny*ny+nz*nz+1e-18f);
            unsigned tone=65+(unsigned)(light*145);
            paint=0xff000000u|(tone<<16)|((tone*4/5)<<8)|(tone*3/5);
        }
        // Interpolate reciprocal depth and UV/depth along the covered span.
        float dj=cy*inv,dk=-by*inv;
        float dq=dj*(b.z-a.z)+dk*(c.z-a.z);
        float au=s.u*a.z,av=s.v*a.z;
        float bu=t.u*b.z-au,cu=r.u*c.z-au,bv=t.v*b.z-av,cv=r.v*c.z-av;
        float dux=dj*bu+dk*cu,dvx=dj*bv+dk*cv;
        for(int y=y0;y<y1;y++) {
            float fy=y+.5f;
            float left=top.x+(fy-top.y)*slope;
            float right=fy<=mid.y?top.x+(fy-top.y)*upper:mid.x+(fy-mid.y)*lower;
            int x0=bound((int)(smaller(left,right)+.5f),width);
            int x1=bound((int)(larger(left,right)+.5f),width);
            if(x0>=x1) continue;
            float dx=x0+.5f-a.x,dy=fy-a.y;
            float j=(dx*cy-dy*cx)*inv,k=(dy*bx-dx*by)*inv;
            float q=a.z+j*(b.z-a.z)+k*(c.z-a.z);
            float su=au+j*bu+k*cu,sv=av+j*bv+k*cv;
            for(int x=x0;x<x1;x++,q+=dq,su+=dux,sv+=dvx) {
            if(q<=depth[y][x]) continue;
            if(matte) {frame[y][x]=paint;depth[y][x]=q;continue;}
            float reciprocal=1.f/q;
            float u=wrap_uv(su*reciprocal),v=wrap_uv(sv*reciprocal);
            int tx=bound(u*im.w,im.w-1),ty=bound(v*im.h,im.h-1);
            if(flip) ty=im.h-1-ty;
            frame[y][x]=cached==skin?texels[ty*im.w+tx]:pixel(im,tx,ty,2);
            if(id==MODELS && tri.group && iris) {
                float du=(u-.107f)*30,dv=(v-.111f)*30;
                float rr=du*du+dv*dv;
                if(rr<1) frame[y][x]=rr<.42f?0xff211710:rr<.77f?0xffc28c39:0xff543722;
                if((du+.28f)*(du+.28f)+(dv+.32f)*(dv+.32f)<.035f) frame[y][x]=0xffffffff;
            }
            depth[y][x]=q;
            }
        }
    }
    if(id!=MODELS) draw_mesh(MODELS,yaw,pitch,zoom,skin,flip);
}

static const int skins[]={124,144,156,169};
#ifdef VITA_TEST
#include <psp2/kernel/processmgr.h>
static float axis(int raw) {
    int delta=raw-128;
    if(abs(delta)<24) return 0;
    return (delta-(delta<0?-24:24))/104.f;
}
static void model_view(void) {
    say("\033[2J\033[1;1HLoading meshes from 171 and textures from 185...\n");
    if(!load_models()) {say("Model data unavailable\n");sceKernelDelayThread(1500000);return;}
    SceDisplayFrameBuf fb={0};fb.size=sizeof(fb);
    if(sceDisplayGetFrameBuf(&fb,SCE_DISPLAY_SETBUF_IMMEDIATE)<0 || !fb.base ||
       fb.width!=960 || fb.height!=544 || fb.pitch<960 || fb.pixelformat!=0) {
        free(bank);bank=NULL;return;
    }
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    unsigned prev=buttons();
    int id=0,skin=0,dirty=1,label=1,fast=1;
    unsigned last=sceKernelGetProcessTimeLow(),window=last,frames=0;
    const char *names[]={"Idle","Wave","Hop","Rest","BF 271","BF 275","BF 288","BF 291","BF 294"};
    int mode=4,paused=0,rate=30;
    float clock_s=0;
    int was_moving=0,level=2,slow=0,quick=0;
    cached=-1;scale=1;
    float yaw=.18f,pitch=0,zoom=1000;
    for(;;) {
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<=0) {sceKernelDelayThread(16000);continue;}
        unsigned key=pad.buttons&~prev;prev=pad.buttons;
        if(key&SCE_CTRL_CIRCLE) break;
        if(key&SCE_CTRL_LEFT) id=(id+MODELS-1)%MODELS;
        if(key&SCE_CTRL_RIGHT) id=(id+1)%MODELS;
        if(key&SCE_CTRL_SQUARE) skin=(skin+1)%4;
        if(key&SCE_CTRL_TRIANGLE) iris=!iris;
        if(key&SCE_CTRL_CROSS) {yaw=pitch=0;zoom=1000;}
        if(key&SCE_CTRL_RTRIGGER) {mode=(mode+1)%(4+CLIPS);clock_s=0;paused=0;}
        if(key&SCE_CTRL_LTRIGGER) paused=!paused;
        if((key&SCE_CTRL_START) && mode>=4) rate=rate==30?15:rate==15?60:30;
        if(mode>=4 && (key&(SCE_CTRL_UP|SCE_CTRL_DOWN))) {
            paused=1;
            float duration=clips[mode-4].duration;
            clock_s=floorf(clock_s)+((key&SCE_CTRL_UP)?1:-1);
            if(clock_s>=duration) clock_s=0;
            if(clock_s<0) clock_s=duration-1;
        }
        if(key) dirty=label=1;
        float dx=axis(pad.lx),dy=axis(pad.ly),dz=axis(pad.ry);
        if(key&SCE_CTRL_SELECT) fast=!fast;
        unsigned now=sceKernelGetProcessTimeLow();
        int playing=!paused && mode!=3;
        int moving=dx || dy || dz || playing;
        if(!was_moving || (key&SCE_CTRL_SELECT)) {
            level=zoom>1350?3:2;
            slow=quick=0;
        }
        if(zoom>1450 && level<3) level=3;
        int target=(fast && moving)?level:1;
        if(target!=scale || key&SCE_CTRL_SELECT) {
            scale=target; dirty=1; if(key&SCE_CTRL_SELECT) was_moving=0;
        }
        float dt=smaller((now-last)*.000001f,.10f);
        last=now;
        if(moving) {
            if(!was_moving) {window=now;frames=0;dt=1.f/60;}

            if(playing) {
                float duration=mode>=4?clips[mode-4].duration:4;
                clock_s+=dt*(mode>=4?rate:1);
                if(clock_s>=duration) clock_s-=duration;
            }
            yaw+=dx*2.7f*dt;
            pitch=smaller(1.5f,larger(-1.5f,pitch+dy*2.2f*dt));
            zoom=smaller(1850,larger(520,zoom-1200*dz*dt));
            dirty=1;
        }
        if(label) {
            say("\033[2J\033[1;1H\033[36mRRR  /  MODEL VIEWER   0.15\033[0m    Body %d/7    %d triangles    Skin %d/4    Iris %s\n",
                id+1,meshes[id].nf,skin+1,iris?"preview":"off");
            say("Sticks orbit/zoom   X reset   Left/Right mesh   L pause   R motion\n");
            say("Square skin  Triangle iris  O archive  Select %s  %s %s\n",fast?"Adaptive":"Full",names[mode],paused?"paused":"");
            if(mode>=4) {
                say("START %d ticks/s   Up/Down step   Tick %d/%u\n",rate,(int)clock_s,clips[mode-4].duration);
            }
            label=0;
        }
        if(dirty) {
            unsigned begin=sceKernelGetProcessTimeLow();
            if(mode>=4) run_clip(id,mode-4,clock_s);
            else animate(id,mode,clock_s);
            draw_mesh(id,yaw,pitch,(mode>=4 || mode==2)?zoom*.80f:zoom,skins[skin],1);
            unsigned cost=sceKernelGetProcessTimeLow()-begin;
            if(fast && moving) {
                slow=cost>28000?slow+1:0;
                quick=cost<12000?quick+1:0;
                if(slow>=2 && level<4) {level++;slow=quick=0;}
                if(quick>=12 && level>(zoom>1350?3:2)) {level--;slow=quick=0;}
            }
            sceDisplayWaitVblankStart();
            uint32_t *dst=(uint32_t*)fb.base+68*fb.pitch+(960-MW)/2;
            if(scale==1) {
                for(int y=0;y<MH;y++) memcpy(dst+y*fb.pitch,frame[y],MW*4);
            } else {
                static uint32_t line[MW+3];
                for(int y=0;y*scale<MH;y++) {
                    int k=0;
                    for(int x=0;k<MW;x++) {
                        uint32_t v=frame[y][x];
                        line[k++]=v;line[k++]=v;
                        if(scale>=3) line[k++]=v;
                        if(scale==4) line[k++]=v;
                    }
                    for(int row=y*scale;row<(y+1)*scale && row<MH;row++)
                        memcpy(dst+row*fb.pitch,line,MW*4);
                }
            }
            if(moving) {
                unsigned end=sceKernelGetProcessTimeLow(),elapsed=end-window;
                frames++;
                if(elapsed>=500000) {
                    unsigned fps=(frames*10000000u+elapsed/2)/elapsed;
                    say("\033[4;1H%u.%u FPS  %dx%d   ",fps/10,fps%10,(MW+scale-1)/scale,(MH+scale-1)/scale);
                    if(mode>=4) say("START %d ticks/s  Up/Down step  Tick %d/%u    ",rate,(int)clock_s,clips[mode-4].duration);
                    window=end;frames=0;
                }
            }
            dirty=0;
        } else sceKernelDelayThread(8000);
        was_moving=moving;
    }
    free(bank);bank=NULL;
}
#else
static int export_model(int id,const char *path) {
    if(id<0 || id>=MODELS || !load_models()) return 1;
    FILE *out=fopen(path,"wx");
    if(!out) {free(bank);return 2;}
    int vo=1,to=1;
    for(int part=0;part<2;part++) {
        Mesh *m=&meshes[part?MODELS:id];
        fprintf(out,"o %s\n",part?"Eyes":"Body");
        for(int i=0;i<m->nv;i++) {
            Point v=m->v[i];fprintf(out,"v %.9g %.9g %.9g\n",v.x,v.y,v.z);
        }
        for(int i=0;i<m->nu;i++) fprintf(out,"vt %.9g %.9g\n",m->uv[i].u,m->uv[i].v);
        for(int i=0;i<m->nf;i++) {
            Face f=m->f[i];
            if(!i || f.group!=m->f[i-1].group) fprintf(out,"g part%d_%d\n",part,f.group);
            fprintf(out,"f %d/%d %d/%d %d/%d\n",vo+f.v[0],to+f.uv[0],vo+f.v[1],to+f.uv[1],vo+f.v[2],to+f.uv[2]);
        }
        vo+=m->nv;to+=m->nu;
    }
    free(bank);bank=NULL;return fclose(out)!=0;
}
#endif
