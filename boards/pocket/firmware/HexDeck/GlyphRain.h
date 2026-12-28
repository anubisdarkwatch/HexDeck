#pragma once
// Included inside namespace darkwatch. Hieroglyphs falling behind the menu.
namespace rain {
inline bool enabled=true;
constexpr int cell=assets::glyphSize, columns=W/cell;
inline uint32_t mix(uint32_t n) {
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
// Draws the rain between two rows, over black.
inline void draw(int from,int to,uint32_t now) {
    constexpr int tail=7;
    for (int c=0;c<columns;++c) {
        const uint32_t seed=mix(c+29);
        const int loop=(to-from)+tail*cell+int(seed%120), head=int((now/1000.f)*(18+seed%17)+(seed>>8)%loop)%loop;
        const uint32_t drop=uint32_t((now/1000.f)*(18+seed%17)+(seed>>8)%loop)/loop;
        for (int k=0;k<=tail;++k) {
            int r=head/cell-k, y=from+r*cell;
            if (r<0 || y+cell>to) continue;
            // The first sign appears slowly, then each fades as the drop moves on.
            int into=head%cell, level=k?std::max(0,9-k-(into>cell/2)):into*9/cell;
            const uint16_t ink=blend(black,k<2?ruby:0x6801,level+3);
            const int sign=mix(seed+131*r+drop)%assets::glyphCount*cell*cell;
            for (int v=0;v<cell;++v) for (int u=0;u<cell;++u)
                if (unsigned a=alpha(assets::hieroglyphs,sign+v*cell+u)) panel.fb[(y+v)*W+c*cell+u]=blend(black,ink,a);
        }
    }
}
}
