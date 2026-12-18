// Subset of the credits animation format: FA rotation and pelvis translation.
enum { CLIPS=5, CHANNELS=14, KEYS=128 };
typedef struct { float x,y,z,w; } Quaternion;
typedef struct { unsigned count; unsigned char tick[KEYS]; Quaternion key[KEYS]; } Track;
typedef struct { unsigned duration; Track track[CHANNELS]; } Clip;
static Clip clips[CLIPS];
static const unsigned records[]={271,275,288,291,294};
static int read_track(Track *out,const Byte *p,unsigned size,unsigned duration,int translation) {
    unsigned n=le(p+8),stride=translation?13:7;
    if(n<2 || n>KEYS || size<18+stride*n || le(p+4)!=n*(translation?16:20)) return 0;
    unsigned tick=0;
    for(unsigned i=0;i<n;i++) {
        const Byte *v=p+19+stride*i;
        unsigned span=i?v[-1]:p[12];
        if(tick>duration || (!span && i+1<n)) return 0;
        out->tick[i]=tick;tick+=span;
        Quaternion q;
        if(translation) {
            q=(Quaternion){real32(v),real32(v+4),real32(v+8),0};
            if(!(fabsf(q.x)<2 && fabsf(q.y)<2 && fabsf(q.z)<2)) return 0;
        } else {
            q=(Quaternion){(int16_t)word(v)/32767.f,(int16_t)word(v+2)/32767.f,(int16_t)word(v+4)/32767.f,0};
            float d=1-q.x*q.x-q.y*q.y-q.z*q.z;
            if(d<-.001f) return 0;
            q.w=sqrtf(d>0?d:0);
        }
        out->key[i]=q;
    }
    out->count=n;
    return tick==duration && out->tick[n-1]==duration;
}
static int read_clips(unsigned size) {
    const unsigned offsets[]={0x243b3,0x289ce,0x48ca9,0x4f955,0x5fd7c};
    const int ids[]={0,9,10,35,36,11,12,13,14,23,24,25,26,0};
    for(int k=0;k<CLIPS;k++) {
        unsigned pos=offsets[k];
        if(size<pos+4) return 0;
        unsigned n=le(bank+pos);
        if(n<32 || n>size-pos-4) return 0;
        const Byte *t=bank+pos+4;
        Clip *c=clips+k;
        c->duration=t[16];
        if(!c->duration) return 0;
        unsigned found=0;
        for(unsigned j=4;j+19<=n;j++) {
            const Byte *p=t+j;
            if(word(p)!=0xfa00 || p[13]!=128 || p[14] || p[16] || p[18]) continue;
            for(int a=0;a<CHANNELS;a++) {
                int tr=a==CHANNELS-1;
                if(word(p+2)!=ids[a] || p[15]!=(tr?16:10) || p[17]!=(tr?1:144)) continue;
                if(!read_track(&c->track[a],p,n-j,c->duration,tr)) return 0;
                found|=1u<<a;
            }
        }
        if(found!=(1u<<CHANNELS)-1) return 0;
    }
    return 1;
}
static Quaternion sample_key(const Track *t,float tick,int tr) {
    unsigned j=1;
    while(j+1<t->count && tick>t->tick[j]) j++;
    float f=(tick-t->tick[j-1])/(t->tick[j]-t->tick[j-1]);
    Quaternion a=t->key[j-1],b=t->key[j];
    float g=1-f;
    if(!tr && a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w<0) f=-f;
    Quaternion q={g*a.x+f*b.x,g*a.y+f*b.y,g*a.z+f*b.z,g*a.w+f*b.w};
    if(!tr) {
        float inv=1/sqrtf(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
        q.x*=inv;q.y*=inv;q.z*=inv;q.w*=inv;
    }
    return q;
}
