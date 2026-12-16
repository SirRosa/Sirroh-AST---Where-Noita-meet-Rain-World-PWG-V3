#include "WorldField/Plan/G6TerrainSource.h"
#include <cstdlib>
#include <iostream>
namespace G=pwg::gp060; namespace F=pwg::field;
int main(int argc,char** argv){
    const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    if(!reg||argc<2)return 1;
    int routeCovered=0,mantleCovered=0;
    for(int i=1;i<argc;++i){
        auto seed=std::strtoull(argv[i],nullptr,10);
        F::Config cfg{601,2,G::GuidedWorldHash,seed,1,10,1,128};
        auto active=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);
        if(!active)return 2;
        int routeWhy=0,mantleWhy=0;
        auto route=G::prepareGuidedTerrainSource(cfg,reg,*active,1,1,&routeWhy,false,true,true,false);
        auto mantle=route?G::prepareGuidedTerrainSource(cfg,reg,*active,1,1,&mantleWhy,false,true,true,true):std::nullopt;
        if(route&&(!route->egress||!route->egress->complete()||!route->egress->entryFootprint))return 3;
        if(mantle&&(!mantle->egress||!mantle->egress->complete()||!mantle->egress->entryFootprint||!mantle->mantleAnchor||mantle->config.generatorVersion!=3))return 4;
        routeCovered+=bool(route);mantleCovered+=bool(mantle);
        std::cout<<"seed="<<seed<<" route="<<bool(route)<<" route_reason="<<routeWhy
            <<" shoulder="<<bool(mantle)<<" shoulder_reason="<<mantleWhy;
        if(route)std::cout<<" normal="<<std::hex<<route->window.fingerprint<<std::dec<<" runs="<<route->terrain.contourRuns
            ;
        if(mantle)std::cout<<" changed="<<std::hex<<mantle->window.fingerprint<<std::dec<<" edits="<<mantle->mantleCells
            <<" anchor="<<mantle->mantleAnchor->x<<","<<mantle->mantleAnchor->z<<" side="<<mantle->mantleSide;
        std::cout<<" evidence=geometry_only"<<std::endl;
    }
    std::cout<<"total="<<argc-1<<" validated_route="<<routeCovered<<" shoulder_candidate="<<mantleCovered<<std::endl;
}
