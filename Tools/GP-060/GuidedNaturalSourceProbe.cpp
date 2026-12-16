#include "WorldField/Plan/G6GuidedNaturalRouteSource.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;
int main(){
 const F::Config cfg{601,2,G::GuidedWorldHash,3367,1,10,1,128};
 const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
 const auto active=F::a2::ActiveSet::createGuidedBasinLocal(cfg);
 if(!biome||!active)return 1;
 std::vector<G::NaturalGuidedAttempt> attempts;
 const auto accepted=G::selectNaturalGuidedBasin(cfg,registry,*biome,*active,1,1,4,true,attempts);
 if(accepted||attempts.size()!=4)return 2;
 const auto a=attempts.front();
 if(a.field!=0xbad74e9eb43756efULL||a.contourRuns!=2512||a.reason!=96||
    a.route.standing!=163||a.route.greatestReversibleRoofedDepth!=0.)return 3;
 // The approved original geometry is still the exact default.
 const auto ordinary=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);
 if(!ordinary||ordinary->fingerprint!=a.field)return 4;
 for(const auto& row:attempts)std::cout<<"field="<<std::hex<<row.field<<std::dec<<" contour_runs="<<row.contourRuns<<" reason="<<row.reason<<'\n';
 std::cout<<"natural candidate unavailable, default original preserved; no native claim\n";
}