#include "Physics2D/GP020Terrain/PngArchive32.h"
#include "WorldField/Visual/SceneMode.h"
#include <fstream>
#include <chrono>
#include <iostream>
namespace V=d32::terrain::viewport;namespace S=pwg::field::visual;
#define CHECK(...) do{if(!(__VA_ARGS__)){std::cerr<<"FAIL line "<<__LINE__<<'\n';return 2;}}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);
    unsigned count=0;
    for(unsigned m=0;m<512;++m){
        auto bit=[&](unsigned n){return bool(m&(1u<<n));};
        S::SceneSelection v{bit(0),bit(1),bit(2),bit(3),bit(4),bit(5),bit(6),bit(7),bit(8)};
        const bool ok=(m&31)==31&&!(m&32),disabled=m&192,explicitV=m&256;
        const auto expected=explicitV&&(!ok||disabled)?S::SceneMode::Invalid:
            ok&&!disabled?S::SceneMode::Showcase:S::SceneMode::Diagnostic;
        CHECK(S::selectScene(v)==expected);++count;
    }
    CHECK(!V::rgbPng(0,540,{}));CHECK(!V::rgbPng(880,0,{}));
    CHECK(!V::rgbPng(4096,4096,{}));CHECK(!V::rgbPng(880,540,{}));
    constexpr int W=880,H=540,Pitch=896;
    for(unsigned i=0;i<3;++i){
        std::vector<uint8_t> in(size_t(Pitch)*H*4,0xcc);
        std::vector<V::Rgb> expected(size_t(W)*H),actual(expected.size());
        for(int y=0;y<H;++y)for(int x=0;x<W;++x){
            auto& c=expected[size_t(y)*W+x];c={uint8_t(x*7+y),uint8_t(x+y*11),uint8_t(x*3+y*17)};
            auto* p=&in[(size_t(y)*Pitch+x)*4];
            if(i==2){auto q=[](uint8_t n){return (uint32_t(n)*1023+127)/255;};
                uint32_t v=q(c.r)|(q(c.g)<<10)|(q(c.b)<<20)|(3u<<30);
                for(unsigned j=0;j<4;++j)p[j]=uint8_t(v>>(8*j));}
            else {p[0]=i==1?c.r:c.b;p[1]=c.g;p[2]=i==1?c.b:c.r;p[3]=255;}
        }
        CHECK(V::copySdrRows(W,H,Pitch,H,static_cast<V::SdrFormat>(i),in,actual));
        CHECK(actual==expected);
        const auto start=std::chrono::steady_clock::now();auto png=V::rgbPng(W,H,actual);CHECK(png);
        const auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
        std::ofstream out(std::string(argv[1])+"/format"+std::to_string(i)+".png",std::ios::binary);
        CHECK(bool(out.write(reinterpret_cast<const char*>(png->data()),png->size())));out.close();CHECK(out);
        std::cout<<"PNG format="<<i<<" bytes="<<png->size()<<" encode_us="<<us<<'\n';
    }
    std::cout<<"MODE_POLICY "<<count<<"/512 PASS\n";return 0;
}
