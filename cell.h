// Steam GLADIATOR_CACHOT. Offsets below are local to the two static mesh records.
enum { CW=240, CH=136 };
typedef struct {Point v[904];unsigned rgb[904];unsigned short tri[1650][3];int n,f;} RoomPart;
static RoomPart room[2];
static int read_part(RoomPart *m,const Byte *t,unsigned len,unsigned p,int n,int nf){
    if(len<p+12*n || le(t)!=1 || le(t+4)!=0xc0de2002 || le(t+12)!=n ||
       le(t+20) || le(t+24)>4096 || le(t+28)>64 || le(t+len-4)!=0xc0de2009)return 0;
    unsigned q=p+12*n+8*le(t+24),g=le(t+28);
    if(q+16*g+20*nf>len)return 0;
    unsigned total=0;
    for(unsigned j=0;j<g;j++){
        unsigned span=le(t+q+16*j);
        if(span>nf-total)return 0;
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
    }
    return 1;
}
static int load_cell(void){
    Byte h[84],refs[88];
    if(entries[1001].key!=0xdb001435 || entries[1002].key!=0xff001435 ||
       !inspect(1001,h) || le(h)<88 || !readat(entries[1001].pos+4,refs,88))return 0;
    unsigned used=inflate_bank(1002),p=0;
    int ok=0;
    for(int i=0;i<=2903;i++){
        if(used-p<4)break;
        unsigned len=le(bank+p);p+=4;
        if(len>used-p)break;
        if(!i && (len!=88 || memcmp(refs,bank+p,88)))break;
        if(i==2896 || i==2903){
            int part=i==2903,n=part?903:123;
            if(used-p-len<12+n*4 || le(bank+p+len)!=8+n*4 ||
               !read_part(room+part,bank+p,len,part?11108:1612,n,part?1645:191))break;
            if(part)ok=1;
        }
        p+=len;
    }
    free(bank);bank=NULL;return ok;
}
typedef struct {float x,y,z,yaw,pitch;} Walker;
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
static int blocked(float x,float y,float z){
    RoomPart *m=room+1;
    for(int i=0;i<m->f;i++){
        unsigned short *f=m->tri[i];
        Point cut[2];int count=0;
        for(int j=0;j<3;j++){
            Point a=m->v[f[j]],b=m->v[f[(j+1)%3]];
            if((a.z>z)==(b.z>z))continue;
            float t=(z-a.z)/(b.z-a.z);
            cut[count++]=(Point){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),z};
        }
        if(count!=2)continue;
        float dx=cut[1].x-cut[0].x,dy=cut[1].y-cut[0].y;
        float u=x-cut[0].x,v=y-cut[0].y;
        float t=smaller(1,larger(0,(u*dx+v*dy)/(dx*dx+dy*dy+.000001f)));
        u-=t*dx;v-=t*dy;
        if(u*u+v*v<.04f)return 1;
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
static void fill_tri(Point a,Point b,Point c,unsigned color){
    Point v[]={a,b,c};
    for(int i=0;i<3;i++){
        v[i].z=1/v[i].z;
        v[i].x=120+135*v[i].x*v[i].z;
        v[i].y=68-135*v[i].y*v[i].z;
    }
    a=v[0];b=v[1];c=v[2];
    float dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y,d=dx*ey-dy*ex;
    if(fabsf(d)<.0001f)return;
    int x0=bound(smaller(a.x,smaller(b.x,c.x)),CW),x1=bound(larger(a.x,larger(b.x,c.x))+1,CW);
    int y0=bound(smaller(a.y,smaller(b.y,c.y)),CH),y1=bound(larger(a.y,larger(b.y,c.y))+1,CH);
    for(int y=y0;y<y1;y++){
        float u=((x0-a.x)*ey-(y-a.y)*ex)/d,v=((y-a.y)*dx-(x0-a.x)*dy)/d;
        for(int x=x0;x<x1;x++,u+=ey/d,v-=dy/d){
            if(u<-.00001f || v<-.00001f || u+v>1.00001f)continue;
            float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
            if(z>cell_depth[y][x]){cell_depth[y][x]=z;cell_pixel[y][x]=color;}
        }
    }
}
static void draw_cell(Walker w){
    memset(cell_depth,0,sizeof cell_depth);
    float s=sinf(w.yaw),c=cosf(w.yaw),sp=sinf(w.pitch),cp=cosf(w.pitch);
    for(int j=0;j<2;j++){
        RoomPart *m=room+j;
        static Point view[904];
        for(int i=0;i<m->n;i++){
            Point p=m->v[i];
            float x=p.x-w.x,y=p.y-w.y,z=p.z-w.z-1.6f,f=x*s+y*c;
            view[i]=(Point){x*c-y*s,z*cp-f*sp,f*cp+z*sp};
        }
        for(int i=0;i<m->f;i++){
            unsigned short *f=m->tri[i];
            Point poly[4];int k=0;
            for(int h=0;h<3;h++){
                Point a=view[f[h]],b=view[f[(h+1)%3]];
                if(a.z>=.08f)poly[k++]=a;
                if((a.z>=.08f)!=(b.z>=.08f)){
                    float t=(.08f-a.z)/(b.z-a.z);
                    poly[k++]=(Point){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),.08f};
                }
            }
            if(k<3)continue;
            unsigned color=0xff000000;
            for(int ch=0;ch<24;ch+=8){
                int sum=0;
                for(int h=0;h<3;h++)sum+=(m->rgb[f[h]]>>ch)&255;
                color|=bound(10+sum/2,255)<<ch;
            }
            fill_tri(poly[0],poly[1],poly[2],color);
            if(k==4)fill_tri(poly[0],poly[2],poly[3],color);
        }
    }
    for(int y=0;y<CH;y++)for(int x=0;x<CW;x++){
        unsigned col=cell_depth[y][x]?cell_pixel[y][x]:0xff553526;
        stage[2*y][2*x]=stage[2*y][2*x+1]=stage[2*y+1][2*x]=stage[2*y+1][2*x+1]=col;
    }
}
#ifdef VITA_TEST
static void cell_view(void){
    SceDisplayFrameBuf fb={0};fb.size=sizeof fb;
    if(sceDisplayGetFrameBuf(&fb,SCE_DISPLAY_SETBUF_IMMEDIATE)<0 || !fb.base ||
       fb.width!=960 || fb.height!=544 || fb.pitch<960 || fb.pixelformat || !load_cell()){
        say("Cell unavailable\n");sceKernelDelayThread(1200000);return;
    }
    Walker start={-1,-3,0,0,0};
    if(!ground(start.x,start.y,&start.z))return;
    Walker w=start;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    unsigned prev=buttons(),last=sceKernelGetProcessTimeLow(),window=last;
    int hud=1,frames=0,fps=0;
    for(;;){
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<=0){sceKernelDelayThread(10000);continue;}
        unsigned key=pad.buttons&~prev;prev=pad.buttons;
        if(key&SCE_CTRL_CIRCLE)break;
        if(key&SCE_CTRL_SELECT)hud=!hud;
        if(key&SCE_CTRL_CROSS)w=start;
        unsigned now=sceKernelGetProcessTimeLow();
        float dt=smaller(.05f,(now-last)*.000001f);last=now;
        if(now-window>=1000000){fps=frames*1000000u/(now-window);frames=0;window=now;}
        w.yaw+=axis(pad.rx)*dt*2.4f;
        w.pitch=smaller(1.45f,larger(-1.45f,w.pitch-axis(pad.ry)*dt*1.9f));
        float dx=axis(pad.lx),dy=-axis(pad.ly);
        if(dx || dy){
            float step=dt*2.8f/larger(1,sqrtf(dx*dx+dy*dy)),s=sinf(w.yaw),c=cosf(w.yaw);
            walk_to(&w,w.x+step*(dx*c+dy*s),w.y);
            walk_to(&w,w.x,w.y+step*(dy*c-dx*s));
        }
        draw_cell(w);
        if(hud){
            char label[80];
            snprintf(label,sizeof label,"GLADIATOR CACHOT   /   0.12   /   %d FPS",fps);
            box(0,0,DW,16,INK);caption(-1,4,1,ICE,label);
            box(0,256,DW,16,INK);
            caption(-1,260,1,WHITE,"LEFT MOVE   RIGHT LOOK   X RESET   SELECT HUD   O MENU");
        }
        present(&fb);frames++;
    }
}
#endif
