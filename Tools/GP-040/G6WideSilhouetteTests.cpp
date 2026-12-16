#include "WorldField/Plan/G3BoundedCandidate.h"
#include <cstdio>
#include <fstream>

namespace F=pwg::field;namespace G=pwg::gp060;
int main(int argc,char** argv){
    const F::Config f{601,1,G::wide::GeneratorHash,847,1,10,1,128};
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
         {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,-157);
    const auto active=F::a2::ActiveSet::create(f,{{-2,0},{-1,0},{0,0},{1,0}},512);
    if(!biome||!registry||!active||!active->accepts({{0,0},1,4}))return 1;
    const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900},7,42,1,1,96,0,false,true};
    const auto candidate=G::prepareBoundedGeometry(f,registry,*biome,input,*active);
    if(!candidate)return 2;
    constexpr int n=512,m=128;
    const auto mat=[&](int x,int z){return candidate->cells.at({x/128-2,0})->at(uint16_t(x%128),uint16_t(z));};
    const auto fill=[&](int sx,int sz,auto target){
        std::vector<uint8_t> visited(n*m);
        std::vector<int> work;
        const auto queue=[&](int x,int z){
            if(x<0||x>=n||z<0||z>=m||visited[z*n+x]||!target(x,z))return;
            visited[z*n+x]=1;work.push_back(z*n+x);
        };
        queue(sx,sz);
        for(size_t i=0;i<work.size();++i){const int x=work[i]%n,z=work[i]/n;
            queue(x-1,z);queue(x+1,z);queue(x,z-1);queue(x,z+1);}
        return std::pair{work.size(),std::move(visited)};
    };
    const auto [rock,d]=fill(0,0,[&](int x,int z){return mat(x,z)!=0;});
    size_t cells=0;
    for(int z=0;z<m;++z)for(int x=0;x<n;++x)if(mat(x,z))++cells;
    const auto [gallery,seen]=fill((1020+2560)/10,23,[&](int x,int z){
        return mat(x,z)==0&&20*z+10<G::wide::skyline(20*x-5120+10);
    });
    const auto upper=(2060+2560)/10+46*n;
    std::printf("width=5120 cm; solid=%zu/%zu; owners=%zu halo=%zu contour=%zu detail=%u; gallery=%zu upper_joined=%u\n",
       rock,cells,active->owners().size(),active->resident().size(),candidate->contourRuns,unsigned(candidate->skirtQ),gallery,unsigned(seen[upper]));
    if(argc==2){
        std::ofstream out(argv[1],std::ios::binary);
        if(!out)return 3;
        out<<"P6\n"<<n<<" "<<m<<"\n255\n";
        for(int z=m-1;z>=0;--z)for(int x=0;x<n;++x){
            const auto v=mat(x,z)?65:235;
            for(int c=0;c<3;++c)out.put(char(v));
        }
    }
    if(rock!=cells||!gallery||!seen[upper])return 4;
}
