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
struct PlanVolume {
    PointInRegionQ min,maxExclusive;
    VolumeRole role;
    field::MaterialId material; // 0 for Clearance
    uint32_t ownerRoute;
};
struct CaveSurfaceBoundary {
    int64_t firstSkyRegionZ;
    int64_t entranceRegionX;
};
struct RegionConfig {
    PortalConfig portals;
    // Explicit, synthetic thresholds supplied by the caller. No world authoring defaults.
    uint32_t standardCapability, dropCapability, returnCapability;
    int32_t branchOffsetQ;
    std::optional<CaveSurfaceBoundary> surfaceBoundary={};
};
struct RegionPlan {
    RegionKey key;
    uint64_t geometryInputsHash; // includes seed/config, excludes art and profile pixel resolution
    std::array<Portal,4> portals;
    std::vector<PlanNode> nodes;
    std::vector<PlanRoute> routes;
    std::vector<uint32_t> requiredRouteIds;
    std::vector<PlanVolume> volumes;
    std::array<bool,4> portalEnabled{true,true,true,true};
};

inline std::optional<RegionPlan> planRegion(const field::Config& f,
    const RegionConfig& c,RegionKey key) {
    const auto ports=regionPortals(f,c.portals,key);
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
    const bool sky=c.surfaceBoundary&&key.z>=c.surfaceBoundary->firstSkyRegionZ;
    if(c.surfaceBoundary){
        const auto boundary=c.surfaceBoundary->firstSkyRegionZ;
        for(size_t i=0;i<ports->size();++i){
            const auto& edge=(*ports)[i].edge;
            const bool cross=edge.axis==1&&edge.lo.z<boundary&&edge.hi.z==boundary;
            p.portalEnabled[i]=cross?(edge.lo.x==c.surfaceBoundary->entranceRegionX):!sky;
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
        // Initial material bands are not permanent protection. Geometry subtracts the
        // union of all clearance from both other bands before deriving collision.
        volume({x0,z0-1},{x1,z0},VolumeRole::Support,c.portals.surround,id);
        volume({x0,z0-2},{x1,z0-1},VolumeRole::Material,c.portals.surround,id);
    };
    const auto pair=[&](uint32_t a,uint32_t b,RouteRole role) {
        add(a,b,role,c.standardCapability,true); add(b,a,role,c.standardCapability,true);
    };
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
