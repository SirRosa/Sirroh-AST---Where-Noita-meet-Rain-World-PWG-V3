// CP108 replay of the actual failed SP screenshot and validation controls.
// Synthetic controls below exercise the unchanged gate, not live render proof.
#include "Physics2D/GP020Terrain/ViewportReadback32.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
namespace V=d32::terrain::viewport;
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream in(argv[1],std::ios::binary);
    std::string magic;int w=0,h=0,max=0;
    in>>magic>>w>>h>>max;
    assert(in&&magic=="P6"&&w==1280&&h==720&&max==255&&in.get()=='\n');
    static_assert(sizeof(V::Rgb)==3);
    std::vector<V::Rgb> actual(size_t(w)*h);
    in.read(reinterpret_cast<char*>(actual.data()),std::streamsize(actual.size()*3));
    assert(in&&in.peek()==EOF);
    V::Plan p{w,h,{{{375,471},{453,471},{531,471},{751,471},{829,471},{907,471},
        {617,471},{625,471},{633,471},{649,471},{657,471},{666,471},
        {375,302},{453,302},{907,302}}}};
    assert(V::valid(p));
    auto bad=V::validatePixels(p,false,actual);
    assert(!bad.pass);
    for(const auto& m:bad.medians)assert((m==V::Rgb{0,0,0}));
    // Valid capture may follow a rejection, and must come after submission.
    assert(!V::drawFrameValid(1642,1642,1642));
    assert(!V::drawFrameValid(1642,1646,1645));
    assert(V::drawFrameValid(1642,1646,1646));
    assert(V::drawFrameValid(1642,1646,1650));
    // Exercise actual SDR byte copy (with row padding) and unchanged verifier.
    const int pitch=w+8;
    std::vector<uint8_t> bgra(size_t(pitch)*h*4);
    auto paint=[&](size_t i,V::Rgb c){
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            auto* q=&bgra[(size_t(p.points[i].y+dy)*pitch+p.points[i].x+dx)*4];
            q[0]=c.b;q[1]=c.g;q[2]=c.r;q[3]=255;
        }
    };
    for(size_t i=0;i<12;++i)paint(i,(i<3||(i>=6&&i<9))?V::Rgb{66,58,48}:V::Rgb{137,91,43});
    std::vector<V::Rgb> valid(size_t(w)*h);
    assert(V::copySdrRows(w,h,pitch,h,V::SdrFormat::BGRA8,bgra,valid));
    assert(V::validatePixels(p,false,valid).pass);
    paint(6,{0,0,0});
    assert(V::copySdrRows(w,h,pitch,h,V::SdrFormat::BGRA8,bgra,valid));
    assert(!V::validatePixels(p,false,valid).pass);
    std::puts("GP050_CP108_VIEWPORT_REPLAY PASS actual_black_rejected=15/15 stale_rejected=2 valid_retry=1 padded_sdr=1 corrupted_terrain_rejected=1");
}
