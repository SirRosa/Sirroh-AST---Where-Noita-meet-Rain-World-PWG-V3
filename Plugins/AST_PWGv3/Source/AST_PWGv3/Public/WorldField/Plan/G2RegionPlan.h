#pragma once
#include "WorldField/Plan/G2Portals.h"

namespace pwg::gp060 {
enum class RouteRole : uint8_t { Walk, Exit, Drop, Return };
enum class VolumeRole : uint8_t { Clearance, Support, Material };
struct PointInRegionQ { int32_t x,z; };
struct PlanNode { uint32_t id; PointInRegionQ point; };
struct PlanRoute {
    uint32_t id,from,to;
    RouteRole role;
    uint32_t requiredCapability;
};
struct CarvedGrade { PointInRegionQ from,to; int32_t halfHeight; };
struct RoundedPassage { PointInRegionQ from,to; int32_t radius; };
struct PlanVolume {
    PointInRegionQ min,maxExclusive;
    VolumeRole role;
    field::MaterialId material; // 0 for Clearance
    uint32_t ownerRoute;
    std::optional<CarvedGrade> grade={};
    std::optional<RoundedPassage> rounded={};
};
struct CaveSurfaceBoundary {
    int64_t firstSkyRegionZ;
    int64_t entranceRegionX;
};
enum class RockStructure : uint8_t { Neutral, Eroded, Fractured };
struct RegionConfig {
    PortalConfig portals;
    // Explicit, synthetic thresholds supplied by the caller. No world authoring defaults.
    uint32_t standardCapability, dropCapability, returnCapability;
    int32_t branchOffsetQ;
    std::optional<CaveSurfaceBoundary> surfaceBoundary={};
    bool generateNetwork=false; // opt-in seeded graph, not the migration fixtures
    RockStructure structure=RockStructure::Neutral;
    uint8_t entryChoice=0;
    bool carveApproach=false; // experimental traversal candidate; subtract only
    int32_t approachGroundQ=0; // measured at the portal from the current biome
};
struct PlannedChamber { uint32_t node;uint16_t horizontalQ,verticalQ;int8_t lean; };
struct RegionPlan {
    RegionKey key;
    uint64_t geometryInputsHash; // includes seed/config, excludes art and profile pixel resolution
    std::array<Portal,4> portals;
    std::vector<PlanNode> nodes;
    std::vector<PlanRoute> routes;
    std::vector<uint32_t> requiredRouteIds;
    std::vector<PlanVolume> volumes;
    std::array<bool,4> portalEnabled{true,true,true,true};
    std::vector<PlannedChamber> chambers={};
    RockStructure structure=RockStructure::Neutral;
};

inline std::optional<RegionPlan> planRegion(const field::Config& f,
    const RegionConfig& c,RegionKey key) {
    auto sockets=c.portals;
    if(c.generateNetwork&&c.surfaceBoundary){
        if(!field::add(c.surfaceBoundary->firstSkyRegionZ,-1,sockets.topUndergroundRow))return {};
        sockets.protectSurfaceRoof=true;
        sockets.topRoofQ=440;
        sockets.surfaceChoice=c.entryChoice;
    }
    const auto ports=regionPortals(f,sockets,key);
    if(!ports||!c.standardCapability||!c.dropCapability||!c.returnCapability||
       c.branchOffsetQ<=0) return {};
    const int32_t span=2560*int32_t(c.portals.regionChunks);
    const int32_t mid=span/2;
    const int32_t radius=std::max(int32_t(c.portals.clearanceQ),
                                 (int32_t(c.portals.widthQ)+1)/2);
    if(radius>mid/4||c.branchOffsetQ>=mid-2*radius||c.branchOffsetQ<=2*radius) return {};
    uint64_t identity=14695981039346656037ULL;
    for(uint64_t word:std::array<uint64_t,12>{f.seed,f.generatorVersion,f.generatorHash,
        c.portals.version,c.portals.regionChunks,c.portals.widthQ,c.portals.clearanceQ,
        c.portals.surround,c.standardCapability,c.dropCapability,c.returnCapability,
        uint64_t(c.branchOffsetQ)}) field::hashWord(identity,word);
    if(c.surfaceBoundary){
        field::hashWord(identity,0x4341564553555246ULL);
        field::hashWord(identity,uint64_t(c.surfaceBoundary->firstSkyRegionZ));
        field::hashWord(identity,uint64_t(c.surfaceBoundary->entranceRegionX));
    }
    RegionPlan p{key,identity,*ports,{},{},{},{}};
    p.structure=c.structure;
    const bool sky=c.surfaceBoundary&&key.z>=c.surfaceBoundary->firstSkyRegionZ;
    if(c.surfaceBoundary){
        const auto boundary=c.surfaceBoundary->firstSkyRegionZ;
        for(size_t i=0;i<ports->size();++i){
            const auto& edge=(*ports)[i].edge;
            const bool cross=edge.axis==1&&edge.lo.z<boundary&&edge.hi.z==boundary;
            p.portalEnabled[i]=cross?(edge.lo.x==c.surfaceBoundary->entranceRegionX):!sky;
            if(c.carveApproach&&!cross&&!sky&&edge.axis==1){
                // One shaft for each band of three sectors. Both sides
                // derive the selection from the same world border key.
                auto group=edge.lo.x/3,slot=edge.lo.x%3;
                if(slot<0){--group;slot+=3;}
                uint64_t shaft=14695981039346656037ULL;
                field::hashWord(shaft,f.seed^0x4445455053484146ULL);
                field::hashWord(shaft,uint64_t(group));field::hashWord(shaft,uint64_t(edge.lo.z));
                shaft^=shaft>>30;shaft*=0xbf58476d1ce4e5b9ULL;shaft^=shaft>>27;
                p.portalEnabled[i]=uint64_t(slot)==shaft%3;
            }
        }
        // The surface profile owns the open-air side. The selected entrance
        // is the mouth of the underground route, not a second sky tunnel.
        if(sky)return p;
    }
    p.nodes.reserve(11); p.routes.reserve(24); p.requiredRouteIds.reserve(24); p.volumes.reserve(96);
    const auto node=[&](PointInRegionQ q) {
        const auto id=uint32_t(p.nodes.size());
        p.nodes.push_back({id,q});
        return id;
    };
    const auto volume=[&](PointInRegionQ lo,PointInRegionQ hi,VolumeRole role,
                          field::MaterialId material,uint32_t routeId) {
        p.volumes.push_back({lo,hi,role,material,routeId});
    };
    const auto add=[&](uint32_t from,uint32_t to,RouteRole role,uint32_t cap,bool required) {
        const auto id=uint32_t(p.routes.size());
        p.routes.push_back({id,from,to,role,cap});
        if(required) p.requiredRouteIds.push_back(id);
        const auto a=p.nodes[from].point,b=p.nodes[to].point;
        // Only axis-aligned segments. Allow influence outside ownership at portal seams.
        const int32_t x0=std::min(a.x,b.x)-radius,x1=std::max(a.x,b.x)+radius+1;
        const int32_t z0=std::min(a.z,b.z)-radius,z1=std::max(a.z,b.z)+radius+1;
        volume({x0,z0},{x1,z1},VolumeRole::Clearance,0,id);
        if(c.carveApproach)p.volumes.back().rounded=RoundedPassage{a,b,radius};
        // Initial material bands are not permanent protection. Geometry subtracts the
        // union of all clearance from both other bands before deriving collision.
        if(!c.generateNetwork){
            volume({x0,z0-1},{x1,z0},VolumeRole::Support,c.portals.surround,id);
            volume({x0,z0-2},{x1,z0-1},VolumeRole::Material,c.portals.surround,id);
        }
        // Procedural routes cut headroom only. Rock below is whatever
        // survives the common carve; do not generate a separate platform.
    };
    const auto pair=[&](uint32_t a,uint32_t b,RouteRole role) {
        add(a,b,role,c.standardCapability,true); add(b,a,role,c.standardCapability,true);
    };
    if(c.generateNetwork){
        // Stable streams are keyed by sector and semantic purpose, not by
        // chunk loading order or by render profile.
        field::hashWord(p.geometryInputsHash,0x5236304e45545731ULL);
        field::hashWord(p.geometryInputsHash,uint64_t(key.x));
        field::hashWord(p.geometryInputsHash,uint64_t(key.z));
        field::hashWord(p.geometryInputsHash,uint64_t(c.structure));
        const auto mixed=[&](uint64_t role){
            auto u=p.geometryInputsHash^role;
            u^=u>>30;u*=0xbf58476d1ce4e5b9ULL;u^=u>>27;
            u*=0x94d049bb133111ebULL;return u^(u>>31);
        };
        const int32_t margin=radius*2+40,range=span-2*margin+1;
        const bool nearSky=sockets.protectSurfaceRoof&&key.z==sockets.topUndergroundRow;
        const bool approachRegion=nearSky&&c.surfaceBoundary&&key.x==c.surfaceBoundary->entranceRegionX;
        const int32_t verticalRange=range-(nearSky?320:0);
        if(range<=0||verticalRange<=0)return {};
        const auto md=[](PointInRegionQ a,PointInRegionQ b){
            return std::abs(a.x-b.x)+std::abs(a.z-b.z);
        };
        const bool fractured=c.structure==RockStructure::Fractured;
        const bool eroded=c.structure==RockStructure::Eroded;
        const auto roomDice=mixed(0x4348414d424552ULL);
        const size_t desired=c.carveApproach?2+roomDice%2:3+roomDice%(fractured?2:3);
        for(uint64_t attempt=0;attempt<80&&p.chambers.size()<desired;++attempt){
            const auto v=mixed(0x5349544500000000ULL+attempt);
            // Carve one seed-positioned chamber above the deep network in
            // the entrance region. Its floor is the original rock below
            // the cut, not an added shelf. Shape streams stay sector-local.
            const bool approach=approachRegion&&p.chambers.empty();
            const auto variation=uint64_t(std::max(1,radius/3));
            auto z=approach?span-margin-int32_t((v>>32)%variation):
                margin+int32_t((v>>32)%uint64_t(verticalRange));
            int32_t x=margin+int32_t(v%uint64_t(range));
            if(c.carveApproach&&approach){
                // The sky mouth owns the route. Choose the interior bank
                // based on free span, then vary shape from the seed as before.
                const auto skyPort=std::find_if(ports->begin(),ports->end(),[&](const auto& port){
                    return port.edge.axis==1&&port.edge.lo==key;
                });
                if(skyPort==ports->end())return {};
                constexpr int32_t chamberMargin=320;
                const auto mouth=int32_t(skyPort->centerQ);
                const auto candidate=mouth<mid?span-chamberMargin:chamberMargin;
                const int32_t bend=int32_t(v%101);
                x=candidate+(mouth<mid?-bend:bend);
                // Raise the chamber only as much as required to fit the grade,
                // bounded by the original retained-rock roof envelope.
                const auto run=std::abs(x-mouth);
                z=std::min(span-radius-180,std::max(z,span+radius+c.approachGroundQ-run));
            }
            const PointInRegionQ at{x,z};
            if(std::any_of(p.nodes.begin(),p.nodes.end(),[&](const auto& n){return md(n.point,at)<radius*2;}))continue;
            const auto n=node(at);
            const auto r=mixed(0x5348415045000000ULL+n);
            const int32_t horizontal=radius+(eroded?radius/2:0)+int32_t(r%uint64_t(fractured?std::max(1,radius/2):radius));
            const int32_t deepHeight=radius+(fractured?radius/3:0)+int32_t((r>>16)%uint64_t(fractured?radius:std::max(1,radius/2)));
            const int32_t vertical=approach?std::min(deepHeight,span-at.z-radius):deepHeight;
            p.chambers.push_back({n,uint16_t(horizontal),uint16_t(vertical),int8_t(int((r>>32)%3)-1)});
        }
        if(p.chambers.size()<(c.carveApproach?2U:3U))return {};
        std::vector<std::pair<uint32_t,uint32_t>> links;
        auto connect=[&](uint32_t a,uint32_t b,bool drop,bool edge,bool xFirst){
            const auto u=p.nodes[a].point,v=p.nodes[b].point;
            const auto walk=[&](uint32_t from,uint32_t to){
                const auto f=p.nodes[from].point,t=p.nodes[to].point;
                const bool vertical=drop&&f.z!=t.z;
                const auto role=vertical?(f.z>t.z?RouteRole::Drop:RouteRole::Return):(edge?RouteRole::Exit:RouteRole::Walk);
                const auto cap=role==RouteRole::Drop?c.dropCapability:role==RouteRole::Return?c.returnCapability:c.standardCapability;
                add(from,to,role,cap,true);
            };
            const auto step=[&](uint32_t from,uint32_t to){walk(from,to);walk(to,from);};
            if(u.x==v.x||u.z==v.z){step(a,b);return;}
            if(c.carveApproach){
                if(edge){
                    auto inside=u;
                    if(u.x==0)inside.x=radius*2;
                    else if(u.x==span)inside.x=span-radius*2;
                    else if(u.z==0)inside.z=radius*2;
                    else if(u.z==span)inside.z=span-radius*2;
                    if(inside.x!=u.x||inside.z!=u.z){
                        const auto throat=node(inside);
                        step(a,throat);step(throat,b);return;
                    }
                }
                step(a,b);return;
            }
            const auto elbow=node(xFirst?PointInRegionQ{v.x,u.z}:PointInRegionQ{u.x,v.z});
            step(a,elbow);step(elbow,b);
        };
        for(uint32_t n=1;n<p.chambers.size();++n){
            uint32_t nearest=0;
            for(uint32_t j=1;j<n;++j)
                if(md(p.nodes[n].point,p.nodes[j].point)<md(p.nodes[n].point,p.nodes[nearest].point))nearest=j;
            links.emplace_back(nearest,n);
            const auto v=mixed(0x4c494e4b00000000ULL+n);
            connect(nearest,n,(fractured||(v&4))&&std::abs(p.nodes[n].point.z-p.nodes[nearest].point.z)>radius,
                false,(v&1)!=0);
        }
        // A seed chooses an actual graph chord, not a decorative variation.
        std::vector<std::pair<uint32_t,uint32_t>> spare;
        for(uint32_t a=0;a<p.chambers.size();++a)for(uint32_t b=a+1;b<p.chambers.size();++b)
            if(std::find(links.begin(),links.end(),std::pair{a,b})==links.end())spare.emplace_back(a,b);
        const auto loop=mixed(0x4359434c45ULL);
        if(!spare.empty()&&(!c.carveApproach||(loop&3)==0)){
            const auto [a,b]=spare[loop%spare.size()];
            connect(a,b,(loop&8)!=0,false,(loop&1)!=0);
        }
        for(size_t i=0;i<ports->size();++i){
            if(!p.portalEnabled[i])continue;
            const auto& port=(*ports)[i];
            const int32_t end=port.edge.lo==key?span:0,u=port.centerQ;
            const auto at=port.edge.axis==0?PointInRegionQ{end,u}:PointInRegionQ{u,end};
            uint32_t best=0;
            for(uint32_t j=1;j<p.chambers.size();++j)
                if(md(at,p.nodes[j].point)<md(at,p.nodes[best].point))best=j;
            if(c.carveApproach&&approachRegion&&port.edge.axis==1&&port.edge.lo==key){
                const auto landing=p.nodes[p.chambers.front().node].point;
                const PointInRegionQ start{u,span+radius+c.approachGroundQ};
                if(std::abs(start.x-landing.x)*5<std::abs(start.z-landing.z)*4)return {};
                const auto a=node(at),b=p.chambers.front().node;
                const auto route=uint32_t(p.routes.size());
                p.routes.push_back({route,a,b,RouteRole::Walk,c.standardCapability});
                p.requiredRouteIds.push_back(route);
                p.routes.push_back({route+1,b,a,RouteRole::Return,c.returnCapability});
                p.requiredRouteIds.push_back(route+1);
                const auto x0=std::min(start.x,landing.x)-radius,x1=std::max(start.x,landing.x)+radius+1;
                p.volumes.push_back({{x0,std::min(start.z,landing.z)-radius},{x1,std::max(start.z,landing.z)+radius+1},
                    VolumeRole::Clearance,0,route,CarvedGrade{start,landing,radius}});
            }else connect(node(at),best,false,true,port.edge.axis==0);
        }
        return p;
    }
    const auto hub=node({mid,mid});
    for(size_t i=0;i<ports->size();++i) {
        if(!p.portalEnabled[i]) continue;
        const auto& port=(*ports)[i];
        const bool atUpper=(port.edge.lo==key);
        const int32_t end=atUpper?span:0,u=port.centerQ;
        const auto outer=port.edge.axis==0?PointInRegionQ{end,u}:PointInRegionQ{u,end};
        const auto elbow=port.edge.axis==0?PointInRegionQ{mid,u}:PointInRegionQ{u,mid};
        const auto outside=node(outer);
        if(elbow.x!=mid||elbow.z!=mid) {
            const auto inner=node(elbow);
            pair(outside,inner,RouteRole::Exit); pair(inner,hub,RouteRole::Walk);
        } else pair(outside,hub,RouteRole::Exit);
    }
    const auto lower=node({mid,mid-c.branchOffsetQ});
    const auto returnLower=node({mid+c.branchOffsetQ,mid-c.branchOffsetQ});
    const auto returnUpper=node({mid+c.branchOffsetQ,mid});
    add(hub,lower,RouteRole::Drop,c.dropCapability,true);
    add(lower,returnLower,RouteRole::Return,c.returnCapability,true);
    add(returnLower,returnUpper,RouteRole::Return,c.returnCapability,true);
    add(returnUpper,hub,RouteRole::Return,c.returnCapability,true);
    return p;
}
}
