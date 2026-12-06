#include "Physics2D/GP020Terrain/ViewportReadback32.h"
#include <iostream>
#include <vector>
#include <algorithm>
namespace V=d32::terrain::viewport;
unsigned checks=0;
#define CHECK(...) do{++checks;if(!(__VA_ARGS__)){std::cerr<<"FAIL line "<<__LINE__<<" check "<<checks<<'\n';return 2;}}while(false)
int main(){
    using V::Rgb;using V::SdrFormat;
    CHECK(V::drawFrameValid(1,2,2));
    CHECK(V::drawFrameValid(1,2,3));
    CHECK(!V::drawFrameValid(0,2,3));
    CHECK(!V::drawFrameValid(2,2,3));
    CHECK(!V::drawFrameValid(1,3,2));
    CHECK(!V::drawFrameValid(UINT64_MAX,0,UINT64_MAX));
    for(uint32_t x=0;x<1024;++x)CHECK(V::requantize10(x)==uint8_t((x*255u+511u)/1023u));
    CHECK(V::mappedSdrBytes(880,540,896,540)==size_t(896)*540*4);
    CHECK(!V::mappedSdrBytes(880,540,879,540));
    CHECK(!V::mappedSdrBytes(880,540,896,539));
    CHECK(!V::mappedSdrBytes(-1,540,896,540));
    CHECK(!V::mappedSdrBytes(4096,4096,4096,4096));
    CHECK(!V::mappedSdrBytes(880,540,INT32_MAX,540));
    CHECK(!V::mappedSdrBytes(880,540,-1,540));
    // Full 880x540 real-shaped frame with row padding. Independent color
    // controls use the exact legacy palette, plus distinct corner colors.
    constexpr int W=880,H=540,Pitch=896;
    V::Plan plan;plan.width=W;plan.height=H;
    plan.points={{{241,353},{299,353},{358,353},{523,353},{582,353},{640,353},
        {422,353},{428,353},{434,353},{447,353},{453,353},{459,353},
        {241,227},{299,227},{640,227}}};
    CHECK(V::valid(plan));
    for(auto fmt:{SdrFormat::BGRA8,SdrFormat::RGBA8,SdrFormat::RGB10A2}){
        std::vector<uint8_t> in(size_t(Pitch)*H*4,0xCC);
        std::vector<Rgb> out(size_t(W)*H);
        auto set=[&](int x,int y,Rgb c){
            auto* p=&in[(size_t(y)*Pitch+x)*4];
            if(fmt==SdrFormat::RGB10A2){
                auto q=[](uint8_t n){return (uint32_t(n)*1023+127)/255;};
                const uint32_t v=q(c.r)|(q(c.g)<<10)|(q(c.b)<<20)|(3u<<30);
                for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(i*8));
            }else{
                p[0]=fmt==SdrFormat::RGBA8?c.r:c.b;p[1]=c.g;p[2]=fmt==SdrFormat::RGBA8?c.b:c.r;p[3]=255;
            }
        };
        for(int y=0;y<H;++y)for(int x=0;x<W;++x)set(x,y,{0,0,0});
        set(0,0,{17,129,241});set(W-1,H-1,{235,61,23});
        auto paint=[&](size_t i,Rgb rgb){
            const auto p=plan.points[i];
            for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)set(p.x+x,p.y+y,rgb);
        };
        for(size_t i=0;i<12;++i)paint(i,(i<3||(i>=6&&i<9))?Rgb{68,61,51}:Rgb{136,91,47});
        CHECK(V::copySdrRows(W,H,Pitch,H,fmt,in,out));
        CHECK(out.front()==Rgb{17,129,241});
        CHECK(out.back()==Rgb{235,61,23});
        CHECK(V::validatePixels(plan,false,out).pass);
        CHECK(!V::validatePixels(plan,true,out).pass);
        for(size_t i=6;i<12;++i)paint(i,{0,0,0});
        CHECK(V::copySdrRows(W,H,Pitch,H,fmt,in,out));
        CHECK(V::validatePixels(plan,true,out).pass);
        CHECK(!V::validatePixels(plan,false,out).pass);
        CHECK(!V::copySdrRows(W,H,Pitch,H,fmt,std::span<const uint8_t>(in).first(in.size()-1),out));
        CHECK(!V::copySdrRows(W,H,Pitch,H,fmt,in,std::span<Rgb>(out).first(out.size()-1)));
        CHECK(!V::copySdrRows(W,H,Pitch,H,static_cast<SdrFormat>(99),in,out));
        std::fill(in.begin(),in.end(),uint8_t{0});
        CHECK(V::copySdrRows(W,H,Pitch,H,fmt,in,out));
        CHECK(!V::validatePixels(plan,false,out).pass);
        CHECK(!V::validatePixels(plan,true,out).pass);
        std::cout<<"FORMAT "<<unsigned(fmt)<<" padded full-frame TX1/TX2/black/stale/invalid PASS\n";
    }
    std::cout<<"VIEWPORT_READBACK_CP11_PASS "<<checks<<"/"<<checks<<'\n';
}
