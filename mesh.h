#include <math.h>
enum { MW=544,MH=464,MODELS=7 };
typedef struct { float x,y,z; } Point;
typedef struct { float u,v; } UV;
typedef struct { unsigned short v[3],uv[3],group; } Face;
typedef struct {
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
    unsigned p=44;
    for(int j=0;j<m->bones;j++) {
        if(size-p<72) return 0;
        unsigned span=72+4*word(t+p+2);
        if(span>size-p) return 0;
        p+=span;
    }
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
    free(bank);bank=NULL;
    if(!ok || !load_bank(185)) return 0;
    if(ni<170) {free(bank);bank=NULL;return 0;}
    return 1;
}
static uint32_t frame[MH][MW];
static float depth[MH][MW];
static Point projected[1200];
static int bound(int x,int max) {return x<0?0:x>max?max:x;}
static int iris=1;
static void draw_mesh(int id,float yaw,float pitch,float zoom,int skin,int flip) {
    Mesh *m=&meshes[id];
    if(id!=MODELS) memset(depth,0,sizeof depth);
    if(id!=MODELS) for(int y=0;y<MH;y++) {
        unsigned shade=18+18*y/MH;
        for(int x=0;x<MW;x++) frame[y][x]=0xff100800+shade*0x010101;
    }
    float ca=cosf(yaw),sa=sinf(yaw),cb=cosf(pitch),sb=sinf(pitch);
    for(int i=0;i<m->nv;i++) {
        Point v=m->v[i];v.z-=.38f;
        float x=v.x*ca-v.y*sa,d=v.x*sa+v.y*ca;
        float z=v.z*cb-d*sb,dist=4+d*cb+v.z*sb;
        float inv=1.f/fmaxf(1,dist);
        projected[i]=(Point){MW*.5f+x*zoom*inv,MH*.5f-z*zoom*inv,inv};
    }
    for(int f=0;f<m->nf;f++) {
        Face tri=m->f[f];
        Point a=projected[tri.v[0]],b=projected[tri.v[1]],c=projected[tri.v[2]];
        UV s=m->uv[tri.uv[0]],t=m->uv[tri.uv[1]],r=m->uv[tri.uv[2]];
        float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
        float area=bx*cy-cx*by;
        if(fabsf(area)<.001f) continue;
        int x0=bound(fminf(a.x,fminf(b.x,c.x)),MW-1),x1=bound(fmaxf(a.x,fmaxf(b.x,c.x)),MW-1);
        int y0=bound(fminf(a.y,fminf(b.y,c.y)),MH-1),y1=bound(fmaxf(a.y,fmaxf(b.y,c.y)),MH-1);
        float inv=1.f/area;
        Image im=images[skin];
        // Unresolved costume materials use a two-sided matte preview.
        int matte=id==5 || ((id==3 || id==4) && tri.group!=1) || (id==6 && tri.group==1);
        unsigned paint=0;
        if(matte) {
            Point A=m->v[tri.v[0]],B=m->v[tri.v[1]],C=m->v[tri.v[2]];
            float l=B.x-A.x,h=B.y-A.y,d=B.z-A.z;
            float e=C.x-A.x,fv=C.y-A.y,g=C.z-A.z;
            float nx=h*g-d*fv,ny=d*e-l*g,nz=l*fv-h*e;
            float light=fabsf(.34f*nx-.74f*ny+.57f*nz)/sqrtf(nx*nx+ny*ny+nz*nz+1e-18f);
            unsigned tone=65+(unsigned)(light*145);
            paint=0xff000000u|(tone<<16)|((tone*4/5)<<8)|(tone*3/5);
        }
        for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
            float dx=x+.5f-a.x,dy=y+.5f-a.y;
            float j=(dx*cy-dy*cx)*inv,k=(dy*bx-dx*by)*inv,i=1-j-k;
            if(i<0 || j<0 || k<0) continue;
            i*=a.z;j*=b.z;k*=c.z;
            float q=i+j+k;
            if(q<=depth[y][x]) continue;
            if(matte) {frame[y][x]=paint;depth[y][x]=q;continue;}
            float u=(s.u*i+t.u*j+r.u*k)/q,v=(s.v*i+t.v*j+r.v*k)/q;
            u-=floorf(u);v-=floorf(v);
            int tx=bound(u*im.w,im.w-1),ty=bound(v*im.h,im.h-1);
            frame[y][x]=pixel(im,tx,flip?im.h-1-ty:ty,2);
            if(id==MODELS && tri.group && iris) {
                float du=(u-.107f)*30,dv=(v-.111f)*30;
                float rr=du*du+dv*dv;
                if(rr<1) frame[y][x]=rr<.42f?0xff211710:rr<.77f?0xffc28c39:0xff543722;
                if((du+.28f)*(du+.28f)+(dv+.32f)*(dv+.32f)<.035f) frame[y][x]=0xffffffff;
            }
            depth[y][x]=q;
        }
    }
    if(id!=MODELS) draw_mesh(MODELS,yaw,pitch,zoom,skin,flip);
}

static const int skins[]={124,144,156,169};
#ifdef VITA_TEST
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
    int id=0,skin=0,dirty=1,label=1;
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
        if(key) dirty=label=1;
        float dx=axis(pad.lx),dy=axis(pad.ly),dz=axis(pad.ry);
        if(dx || dy || dz) {
            yaw+=dx*.075f;
            pitch=fminf(1.5f,fmaxf(-1.5f,pitch+dy*.06f));
            zoom=fminf(1850,fmaxf(520,zoom-35*dz));
            dirty=1;
        }
        if(label) {
            say("\033[2J\033[1;1H\033[36mRRR  /  MODEL VIEWER   0.06\033[0m    Body %d/7    %d triangles    Skin %d/4    Iris %s\n",
                id+1,meshes[id].nf,skin+1,iris?"preview":"off");
            say("Left stick  orbit   Right stick  zoom   X  reset   Left/Right  mesh\n");
            say("Square  skin   Triangle  iris   Circle  archive\n");
            label=0;
        }
        if(dirty) {
            draw_mesh(id,yaw,pitch,zoom,skins[skin],1);
            sceDisplayWaitVblankStart();
            for(int y=0;y<MH;y++)
                memcpy((uint32_t*)fb.base+(y+68)*fb.pitch+(960-MW)/2,frame[y],MW*4);
            dirty=0;
        } else sceKernelDelayThread(16000);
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
