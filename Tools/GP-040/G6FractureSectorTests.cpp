#include "WorldField/Plan/G6FracturedSector.h"
#include "WorldField/Plan/G6WideSilhouette.h"
#include <cstdio>

namespace G=pwg::gp060;
int main(){
    for(uint64_t seed:{847ULL,251ULL,1415ULL,9341ULL}){
        const auto variant=G::wide::choose(seed);
        constexpr int width=256,height=64;
        std::array<uint8_t,width*height> rock{};
        size_t volume=0,interior=0,different=0;
        for(int z=0;z<height;++z)for(int x=0;x<width;++x){
            const auto wx=x*40+20-5120,wz=z*40+20;
            const auto spine=G::fracture::skyline(wx,2*variant.eastCrest);
            const bool solid=wz<spine&&!G::fracture::passage(wx,wz,seed);
            rock[z*width+x]=solid;
            volume+=solid;interior+=wz<spine&&!solid;
            different+=solid!=G::wide::solid(wx,wz,seed,0,variant);
        }
        std::array<uint8_t,width*height> visited{};
        std::vector<int> work;
        const auto add=[&](int x,int z){
            if(x<0||x>=width||z<0||z>=height||visited[z*width+x]||!rock[z*width+x])return;
            visited[z*width+x]=1;work.push_back(z*width+x);
        };
        add(0,0);
        for(size_t i=0;i<work.size();++i){
            const auto x=work[i]%width,z=work[i]/width;
            add(x-1,z);add(x+1,z);add(x,z-1);add(x,z+1);
        }
        std::printf("seed=%llu connected=%zu/%zu internal_air=%zu distinct_columns_area_cells=%zu\n",
            (unsigned long long)seed,work.size(),volume,interior,different);
        if(work.size()!=volume){
            unsigned shown=0;
            for(int z=0;z<height&&shown<12;++z)for(int x=0;x<width&&shown<12;++x)
                if(rock[z*width+x]&&!visited[z*width+x]){
                    std::printf("detached x=%d z=%d\n",x*20-2550,z*20+10);++shown;
                }
            return 1;
        }
        if(interior<300||different<width*height/10)return 2;
    }
}
