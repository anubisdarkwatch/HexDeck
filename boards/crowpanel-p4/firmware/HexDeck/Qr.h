#pragma once
// A small QR code writer for the Web UI screen: version 3 (29 x 29), error
// level L, bytes. That holds 53 characters, enough for a Wi-Fi login or a link.
#include <cstdint>
#include <cstdlib>
#include <cstring>
namespace qr {
constexpr int Size=29, Most=53, Data=55, Check=15;
struct Code {
    bool dark[Size][Size]{}, fixed[Size][Size]{};
    void set(int x,int y,bool on) { dark[y][x]=on; fixed[y][x]=true; }
};
inline uint8_t times(uint8_t a,uint8_t b) {          // in GF(256), polynomial 0x11D
    int r=0;
    for (int i=7;i>=0;--i) { r=(r<<1)^((r>>7)*0x11D); r^=((b>>i)&1)*a; }
    return uint8_t(r);
}
inline bool mask(int m,int x,int y) {
    switch (m) {
    case 0: return (x+y)%2==0;
    case 1: return y%2==0;
    case 2: return x%3==0;
    case 3: return (x+y)%3==0;
    case 4: return (x/3+y/2)%2==0;
    case 5: return x*y%2+x*y%3==0;
    case 6: return (x*y%2+x*y%3)%2==0;
    default: return ((x+y)%2+x*y%3)%2==0;
    }
}
inline void format(Code &c,int m) {
    const int data=1<<3|m;                           // level L
    int rest=data;
    for (int i=0;i<10;++i) rest=(rest<<1)^((rest>>9)*0x537);
    const int bits=(data<<10|rest)^0x5412;
    auto bit=[&](int i) { return ((bits>>i)&1)!=0; };
    for (int i=0;i<=5;++i) c.set(8,i,bit(i));
    c.set(8,7,bit(6)); c.set(8,8,bit(7)); c.set(7,8,bit(8));
    for (int i=9;i<15;++i) c.set(14-i,8,bit(i));
    for (int i=0;i<8;++i) c.set(Size-1-i,8,bit(i));
    for (int i=8;i<15;++i) c.set(8,Size-15+i,bit(i));
    c.set(8,Size-8,true);
}
// How hard a code is to read: long runs, blocks, shapes like the corners, too dark or too light.
inline int trouble(const Code &c) {
    int sum=0, darks=0;
    for (int way=0;way<2;++way) for (int a=0;a<Size;++a) {
        auto at=[&](int b) { return way?c.dark[b][a]:c.dark[a][b]; };
        for (int b=0,run=0;b<Size;++b) {
            run=b && at(b)==at(b-1)?run+1:1;
            if (run==5) sum+=3; else if (run>5) ++sum;
        }
        for (int b=0;b+11<=Size;++b) {
            unsigned v=0;
            for (int k=0;k<11;++k) v=v<<1|at(b+k);
            if (v==0x5D0 || v==0x05D) sum+=40;
        }
    }
    for (int y=0;y<Size;++y) for (int x=0;x<Size;++x) {
        darks+=c.dark[y][x];
        if (x && y && c.dark[y][x]==c.dark[y-1][x] && c.dark[y][x]==c.dark[y][x-1] && c.dark[y][x]==c.dark[y-1][x-1]) sum+=3;
    }
    return sum+abs(darks*20-Size*Size*10)/(Size*Size)*10;
}
inline bool write(const char *text,Code &out) {
    const int n=int(strlen(text));
    if (n>Most) return false;
    uint8_t words[Data+Check]{};
    int used=0;
    auto put=[&](int v,int bits) { for (;bits--;++used) words[used/8]|=((v>>bits)&1)<<(7-used%8); };
    put(4,4); put(n,8);
    for (int i=0;i<n;++i) put(uint8_t(text[i]),8);
    used+=4;                                         // the end mark; the rest of the byte stays empty
    for (int i=(used+7)/8,k=0;i<Data;++i,++k) words[i]=k&1?0x11:0xEC;
    uint8_t factor[Check]{}; factor[Check-1]=1;      // the error correction
    for (int i=0,root=1;i<Check;++i,root=times(uint8_t(root),2))
        for (int j=0;j<Check;++j) { factor[j]=times(factor[j],uint8_t(root)); if (j+1<Check) factor[j]^=factor[j+1]; }
    uint8_t *rest=words+Data;
    for (int i=0;i<Data;++i) {
        const uint8_t f=words[i]^rest[0];
        memmove(rest,rest+1,Check-1); rest[Check-1]=0;
        for (int j=0;j<Check;++j) rest[j]^=times(factor[j],f);
    }
    Code base;
    for (int i=0;i<Size;++i) { base.set(6,i,i%2==0); base.set(i,6,i%2==0); }
    const int corners[3][2]={{3,3},{Size-4,3},{3,Size-4}};
    for (auto &p:corners) for (int dy=-4;dy<=4;++dy) for (int dx=-4;dx<=4;++dx) {
        const int x=p[0]+dx, y=p[1]+dy, d=abs(dx)>abs(dy)?abs(dx):abs(dy);
        if (x>=0 && x<Size && y>=0 && y<Size) base.set(x,y,d!=2 && d!=4);
    }
    for (int dy=-2;dy<=2;++dy) for (int dx=-2;dx<=2;++dx) base.set(22+dx,22+dy,(abs(dx)>abs(dy)?abs(dx):abs(dy))!=1);
    format(base,0);
    int i=0;
    for (int right=Size-1;right>=1;right-=2) {
        if (right==6) right=5;
        for (int v=0;v<Size;++v) for (int j=0;j<2;++j) {
            const int x=right-j, y=((right+1)&2)==0?Size-1-v:v;
            if (base.fixed[y][x] || i>=(Data+Check)*8) continue;
            base.dark[y][x]=(words[i/8]>>(7-i%8))&1; ++i;
        }
    }
    int best=-1;
    for (int m=0;m<8;++m) {
        Code c=base;
        for (int y=0;y<Size;++y) for (int x=0;x<Size;++x) if (!base.fixed[y][x]) c.dark[y][x]=base.dark[y][x]!=mask(m,x,y);
        format(c,m);
        const int t=trouble(c);
        if (best<0 || t<best) { best=t; out=c; }
    }
    return true;
}
}
