// Bounded LZO1X stream decoder. State is the length class of preceding literals.
static int unpack(const Byte *in,unsigned size,Byte *out,unsigned cap) {
    unsigned p=0,q=0,state=0;
    while(p<size) {
        unsigned code=in[p++],len=0,dist=0,tail=0;
        if(p==1 && code>17) tail=code-17;
        else if(code<16 && state) {
            if(p>=size) return 0;
            len=state==4?3:2;
            dist=(state==4?2049:1)+(code>>2)+4*in[p++];
            tail=code&3;
        } else if(code>=64) {
            if(p>=size) return 0;
            len=1+(code>>5);
            dist=1+((code>>2)&7)+8*in[p++];
            tail=code&3;
        } else {
            unsigned mask=code<16?15:code<32?7:31;
            unsigned n=code&mask;
            if(!n) {
                n=mask;
                while(p<size && !in[p]) { n+=255; p++; }
                if(p>=size) return 0;
                n+=in[p++];
            }
            if(code<16) tail=n+3;
            else {
                if(size-p<2) return 0;
                unsigned pair=in[p]+256*in[p+1];
                p+=2;
                tail=pair&3;
                dist=pair>>2;
                if(code<32) {
                    dist+=(code&8)<<11;
                    if(!dist) return p==size && q==cap && code==17;
                    dist+=16384;
                } else dist++;
                len=n+2;
            }
        }
        if(dist>q || len>cap-q) return 0;
        for(unsigned j=0;j<len;j++,q++) out[q]=out[q-dist];
        if(tail>size-p || tail>cap-q) return 0;
        memcpy(out+q,in+p,tail);
        p+=tail; q+=tail; state=tail>3?4:tail;
    }
    return 0;
}
