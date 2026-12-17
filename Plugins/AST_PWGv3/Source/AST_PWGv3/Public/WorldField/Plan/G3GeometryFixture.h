#pragma once
#include "WorldField/Biome/G1Biome.h"
#include "WorldField/Plan/G2RegionPlan.h"
#include "WorldField/Plan/G6ValleySilhouette.h"
#include "WorldField/Plan/G6WideSilhouette.h"
#include "WorldField/Plan/G6WeatheredWalls.h"
#include <map>

namespace pwg::gp060 {
// Computes fresh candidate cells only. Does not publish a root, touch a save,
// decide gameplay passage or change ownership. Explicit diagnostic fixture input.
struct GeometryFixtureInput {
    RegionConfig regions;
    field::MaterialId upperSolid, lowerSolid;
    uint64_t epoch,revision;
    uint16_t diagnosticSkirtQ=0; // 0 = exact mask witness; larger = explicit softer fixture
    uint16_t chamberRadiusQ=0; // explicit test setting; not a world default
    bool sculptedValley=false; // bounded development cross-section, no graph change outside it
    bool wideValley=false; // four horizontal owners, same admission budget
};
inline std::optional<RegionPlan> planBiomeRegion(const field::Config& f,const BiomeConfig& biome,RegionConfig cfg,RegionKey key) {
    if(cfg.generateNetwork){
        const int64_t n=cfg.portals.regionChunks;
        if(n<=0||key.x<INT64_MIN/n||key.x>(INT64_MAX-(n-1))/n)return {};
        if(cfg.carveApproach&&cfg.surfaceBoundary&&n==1&&key.x==cfg.surfaceBoundary->entranceRegionX){
            int64_t caveRow=0;
            if(!field::add(cfg.surfaceBoundary->firstSkyRegionZ,-1,caveRow))return {};
            if(key.z==caveRow){
                auto sockets=cfg.portals;
                sockets.protectSurfaceRoof=true;sockets.topUndergroundRow=caveRow;
                sockets.topRoofQ=440;sockets.surfaceChoice=cfg.entryChoice;
                const auto edge=canonicalEdge(key,{key.x,cfg.surfaceBoundary->firstSkyRegionZ});
                const auto portal=edge?planPortal(f,sockets,*edge,0):std::nullopt;
                const auto at=portal?baseSurface(f,biome,key.x,portal->centerQ):std::nullopt;
                if(!at||cfg.surfaceBoundary->firstSkyRegionZ!=0)return {};
                cfg.approachGroundQ=int32_t(at->chunkZ*BiomeSpanQ+at->zQ);
            }
        }
        const auto band=regionalFamilyWeightB(f,key.x*n+n/2,BiomeSpanQ/2);
        if(!band)return {};
        cfg.structure=*band>=32768?RockStructure::Fractured:RockStructure::Eroded;
    }
    return planRegion(f,cfg,key);
}
struct GeometryWeatherGrid {
    std::vector<weathering::Beds> beds;
    std::vector<weathering::Form> landforms;
};
inline GeometryWeatherGrid geometryWeatherGrid(const field::Config& f,field::Key key){
    GeometryWeatherGrid out;
    if(f.side!=128&&f.side!=256)return out;
    const auto step=2560/int32_t(f.side);
    out.beds.reserve(size_t(f.side)*f.side);
    const bool land=key.z>=-3&&key.z<=0;
    std::vector<weathering::LandformColumn> columns;
    if(land){
        columns.reserve(f.side);out.landforms.reserve(size_t(f.side)*f.side);
        for(uint16_t x=0;x<f.side;++x)
            columns.push_back(weathering::landformColumn(f.seed,key.x,x*step+step/2));
    }
    for(uint16_t z=0;z<f.side;++z)for(uint16_t x=0;x<f.side;++x){
        const auto sx=x*step+step/2,sz=z*step+step/2;
        out.beds.push_back(weathering::at(f.seed,key,sx,sz));
        if(land)out.landforms.push_back(weathering::openLandform(f.seed,columns[x],int32_t(key.z)*2560+sz));
    }
    return out;
}
// Geology is independent of the chosen entrance. A single guided window
// may try more than one layout: retain the same analytic cells only within
// that local call, not across seeds, jobs, edits, profiles or sessions.
class GeometryWeatherScratch final {
    const field::Config* recipe_;
    std::map<field::Key,GeometryWeatherGrid> grids_;
public:
    explicit GeometryWeatherScratch(const field::Config& recipe):recipe_(&recipe){}
    const GeometryWeatherGrid* get(const field::Config& recipe,field::Key key){
        if(&recipe!=recipe_||recipe.side!=128||recipe.cellCmNumerator!=10||recipe.cellCmDenominator!=1)return nullptr;
        const auto it=grids_.find(key);
        if(it!=grids_.end())return &it->second;
        if(grids_.size()>=12)return nullptr;
        return &grids_.emplace(key,geometryWeatherGrid(recipe,key)).first->second;
    }
};
inline std::optional<std::shared_ptr<const field::Chunk>> buildGeometryFixtureChunk(
    const field::Config& f,const field::Registry& registry,const BiomeConfig& biome,
    const GeometryFixtureInput& in,field::Key key,GeometryWeatherScratch* weatherScratch=nullptr) {
    if(!supportedBiomeField(f)||!in.epoch||!in.revision||
       !in.regions.portals.regionChunks||in.regions.portals.regionChunks>16||in.diagnosticSkirtQ>320||in.chamberRadiusQ>1024||
       !((f.side==128&&uint64_t(f.cellCmNumerator)==10ULL*f.cellCmDenominator)||
          (f.side==256&&uint64_t(f.cellCmNumerator)==5ULL*f.cellCmDenominator))) return {};
    for(auto id:{in.upperSolid,in.lowerSolid,in.regions.portals.surround}) {
        const auto* m=registry.find(id);
        if(!m||!m->solid) return {};
    }
    if(in.wideValley)return wide::buildChunk(f,registry,biome,key,in.epoch,in.revision,
        in.upperSolid,in.lowerSolid,in.diagnosticSkirtQ);
    if(in.sculptedValley)return valley::buildChunk(f,registry,biome,key,in.epoch,in.revision,
        in.upperSolid,in.lowerSolid,in.diagnosticSkirtQ);
    const auto regionSize=int64_t(in.regions.portals.regionChunks);
    const auto splitRegion=[&](int64_t x) {
        auto q=x/regionSize,r=x%regionSize;
        if(r<0) { --q; r+=regionSize; }
        return std::pair<int64_t,int32_t>{q,int32_t(r)};
    };
    const auto rx=splitRegion(key.x),rz=splitRegion(key.z);
    const auto chunkX=rx.second*2560,chunkZ=rz.second*2560;
    const auto step=2560/int32_t(f.side),span=int32_t(regionSize)*2560;
    std::vector<uint8_t> tags(size_t(f.side)*f.side,0);
    std::vector<uint16_t> skirt;
    std::vector<uint8_t> skirtAir;
    if(in.diagnosticSkirtQ||in.chamberRadiusQ) skirtAir.resize(tags.size());
    if(in.diagnosticSkirtQ) {
        skirt.resize(tags.size());
        // Compute on a wrapped physical lattice before chunk-local clipping.
        // Floor modulation is continuous across the same global grid.
        constexpr int32_t grain=320,period=32768;
        const auto wrap=[](int64_t k) { return int32_t((k%4096+4096)%4096); };
        const auto knot=[&](int32_t x,int32_t z) {
            uint64_t h=14695981039346656037ULL;
            field::hashWord(h,f.seed^0x4733534b495254ULL);
            field::hashWord(h,uint64_t(x%period)); field::hashWord(h,uint64_t(z%period));
            h^=h>>30; h*=0xbf58476d1ce4e5b9ULL; h^=h>>27;
            h*=0x94d049bb133111ebULL; h^=h>>31;
            return int32_t(h&255);
        };
        for(uint16_t z=0;z<f.side;++z) for(uint16_t x=0;x<f.side;++x) {
            const int32_t gx=wrap(key.x)*2560+x*step+step/2,gz=wrap(key.z)*2560+z*step+step/2;
            const auto ix=gx/grain,iz=gz/grain,tx=gx%grain,tz=gz%grain;
            const auto lo=knot(ix,iz)*(grain-tx)+knot(ix+1,iz)*tx;
            const auto hi=knot(ix,iz+1)*(grain-tx)+knot(ix+1,iz+1)*tx;
            const auto sample=(lo*(grain-tz)+hi*tz)/(grain*grain);
            skirt[size_t(z)*f.side+x]=uint16_t(in.diagnosticSkirtQ*(64+sample)/319);
        }
    }
    GeometryWeatherGrid localWeather;
    const GeometryWeatherGrid* weather=&localWeather;
    if(in.regions.carveApproach){
        if(auto cached=weatherScratch?weatherScratch->get(f,key):nullptr)weather=cached;
        else localWeather=geometryWeatherGrid(f,key);
    }
    const auto& beds=weather->beds;
    std::vector<uint8_t> daylight(beds.empty()?0:tags.size());
    // Material=1, support=2, air path=3. Taking a max makes mask arbitration
    // order independent and ensures clearance always wins across region owners.
    const auto first=[&](int32_t q) {
        q-=step/2;
        if(q<=0) return 0;
        return std::min(int32_t(f.side),(q+step-1)/step);
    };
    const auto mark=[&](const PlanVolume& v,int32_t ox,int32_t oz) {
        const int32_t weatherDepth=!beds.empty()&&v.rounded?250:0;
        const auto x0=first(v.min.x+ox-weatherDepth),x1=first(v.maxExclusive.x+ox+weatherDepth);
        const auto z0=first(v.min.z+oz-weatherDepth),z1=first(v.maxExclusive.z+oz+weatherDepth);
        const uint8_t tag=v.role==VolumeRole::Clearance?3:v.role==VolumeRole::Support?2:1;
        const auto inGrade=[&](int32_t x,int32_t z,int32_t pad){
            if(v.rounded){
                const auto& p=*v.rounded;
                const int64_t px=x-ox-p.from.x,pz=z-oz-p.from.z;
                const int64_t ex=p.to.x-p.from.x,ez=p.to.z-p.from.z;
                const int64_t len=ex*ex+ez*ez;
                const auto raw=px*ex+pz*ez;
                const auto proj=std::clamp(raw,int64_t(0),len);
                if(len&&!beds.empty()){
                    // The connector is a drainage trace, not a round cutter:
                    // a weak bed opens above it; hard beds leave asymmetric
                    // shelves of original rock underneath. Cleavage cuts
                    // deeper locally. Shared throats keep their aperture.
                    const int64_t longest=std::max(std::abs(ex),std::abs(ez));
                    const int64_t overshoot=(raw<0?-raw:(raw>len?raw-len:0))/longest;
                    const auto endWeight=std::min<int64_t>(100,std::min(proj,len-proj)*600/len);
                    const auto& b=beds[size_t((z-step/2)/step)*f.side+(x-step/2)/step];
                    const int64_t tangent=(px*ez-pz*ex)/longest;
                    const auto across=std::abs(ex)>=std::abs(ez)?(ex<0?tangent:-tangent):(ez<0?-tangent:tangent);
                    const auto soft=b.open*endWeight/100;
                    const auto bite=b.ledge*endWeight/100;
                    const auto fracture=std::max(0,b.cleft-15)*endWeight/100;
                    if(overshoot>p.radius/2+pad)return false;
                    const auto cap=overshoot*2;
                    const auto roof=std::clamp<int64_t>(p.radius+soft+fracture,125,490)+pad-cap;
                    const auto floor=std::clamp<int64_t>(p.radius+soft/3-bite/2,115,300)+pad-cap;
                    const auto bend=(b.cleft-b.ledge/2)*endWeight/115;
                    return across-bend<=roof&&across-bend>=-floor;
                }
                const auto dx=len?px-ex*proj/len:px,dz=len?pz-ez*proj/len:pz;
                // Seeded irregularity over the rock, but retain the portal's
                // exact radius at both ends and do not create new solids.
                const auto ends=std::min(proj,len-proj);
                const auto envelope=len?std::min<int64_t>(64,ends*256/len):0;
                const auto noise=skirt.empty()?int64_t(0):int64_t(skirt[size_t((z-step/2)/step)*f.side+(x-step/2)/step])-75;
                const auto radius=p.radius+pad+noise*envelope/84;
                return dx*dx+dz*dz<=radius*radius;
            }
            if(!v.grade)return true;
            const auto& g=*v.grade;
            const int32_t tangent=std::clamp(x-ox,std::min(g.from.x,g.to.x),std::max(g.from.x,g.to.x));
            const int32_t center=g.from.z+int32_t(int64_t(g.to.z-g.from.z)*(tangent-g.from.x)/(g.to.x-g.from.x));
            const auto localZ=z-oz;
            if(beds.empty())return localZ>=center-g.halfHeight-pad&&localZ<center+g.halfHeight+pad;
            const auto& b=beds[size_t((z-step/2)/step)*f.side+(x-step/2)/step];
            const auto floor=b.ledge/2+b.cleft/4;
            const auto canopy=b.open/3+b.cleft/3;
            return localZ>=center-g.halfHeight-pad+floor&&localZ<center+g.halfHeight+pad+canopy;
        };
        for(auto z=z0;z<z1;++z) for(auto x=x0;x<x1;++x) {
            if(!inGrade(x*step+step/2,z*step+step/2,0))continue;
            const auto idx=size_t(z)*f.side+x;
            if(!daylight.empty()&&v.grade)daylight[idx]=1;
            auto& current=tags[idx];
            current=std::max(current,tag);
        }
        if(!skirt.empty()&&v.role==VolumeRole::Clearance&&beds.empty()) {
            const int32_t pad=in.diagnosticSkirtQ;
            const auto loX=v.min.x+ox,hiX=v.maxExclusive.x+ox;
            const auto loZ=v.min.z+oz,hiZ=v.maxExclusive.z+oz;
            for(auto z=first(loZ-pad);z<first(hiZ+pad);++z) for(auto x=first(loX-pad);x<first(hiX+pad);++x) {
                const auto dx=std::max({loX-(x*step+step/2),(x*step+step/2)-hiX,0});
                const auto dz=std::max({loZ-(z*step+step/2),(z*step+step/2)-hiZ,0});
                const auto i=size_t(z)*f.side+x;
                const auto r=int32_t(skirt[i]);
                if(dx*dx+dz*dz<=r*r&&inGrade(x*step+step/2,z*step+step/2,r/3))skirtAir[i]=1;
            }
        }
    };
    for(int32_t dz=-1;dz<=1;++dz) for(int32_t dx=-1;dx<=1;++dx) {
        // Only calculate neighbor plans whose maximum border reach can affect this chunk.
        const auto influence=int32_t(std::max(uint32_t(in.regions.portals.clearanceQ),
                              (uint32_t(in.regions.portals.widthQ)+1)/2))+3+in.diagnosticSkirtQ;
        if((dx<0&&chunkX>=influence)||(dx>0&&span-chunkX-2560>=influence)||
           (dz<0&&chunkZ>=influence)||(dz>0&&span-chunkZ-2560>=influence)) continue;
        RegionKey neighbor;
        if(!field::add(rx.first,dx,neighbor.x)||!field::add(rz.first,dz,neighbor.z)) return {};
        const auto plan=planBiomeRegion(f,biome,in.regions,neighbor);
        if(!plan) return {};
        for(const auto& v:plan->volumes) mark(v,dx*span-chunkX,dz*span-chunkZ);
        if(dx||dz||!in.chamberRadiusQ||plan->nodes.empty()) continue;
        // A broad main vault and a narrower offset lobe, placed on the existing
        // graph rather than a random flood-fill. Skew produces undercuts instead
        // of a round bubble; private bounds preserve the canonical portal.
        const auto pivot=plan->nodes.front().point;
        const int32_t a=in.chamberRadiusQ,b=3*a/4,skew=(plan->geometryInputsHash&1)?1:-1;
        const auto carveVault=[&](int32_t cx,int32_t cz,int32_t rxQ,int32_t rzQ,int32_t lean) {
            if(rxQ<=0||rzQ<=0) return;
            const auto wx=rxQ+rzQ/2;
            if(cx-wx<=0||cx+wx>=span||cz-rzQ<=0||cz+rzQ>=span) return;
            const int64_t xx=int64_t(rxQ)*rxQ,zz=int64_t(rzQ)*rzQ;
            for(auto z=first(cz-rzQ-chunkZ);z<first(cz+rzQ+1-chunkZ);++z)
                for(auto x=first(cx-wx-chunkX);x<first(cx+wx+1-chunkX);++x) {
                    const int64_t vz=chunkZ+z*step+step/2-cz;
                    const int64_t vx=chunkX+x*step+step/2-cx-lean*vz/2;
                    const auto cell=size_t(z)*f.side+x;
                    // Uneven erosion around the chamber, coherent across
                    // neighboring samples; no loose rock is added.
                    const int64_t grain=in.regions.carveApproach&&!skirt.empty()?
                        std::clamp<int64_t>(96+(int64_t(skirt[cell])-70)/3,82,100):100;
                    if((vx*vx*zz+vz*vz*xx)*100<=xx*zz*grain) skirtAir[cell]=1;
                }
        };
        if(in.regions.carveApproach&&!beds.empty()){
            // Chambers follow bedding and fracture planes. Width, roof and
            // floor are independent; none is a circle or ellipse stamp.
            for(const auto& item:plan->chambers){
                const auto at=plan->nodes[item.node].point;
                const auto reach=std::min({a+125,at.x-1,span-at.x-1});
                const auto height=std::min({b+30,at.z-1,span-at.z-1});
                if(reach<=0||height<=0)continue;
                for(auto z=first(at.z-height-chunkZ);z<first(at.z+height+1-chunkZ);++z)
                    for(auto x=first(at.x-reach-chunkX);x<first(at.x+reach+1-chunkX);++x){
                        const auto i=size_t(z)*f.side+x;
                        const auto& m=beds[i];
                        const int32_t px=chunkX+x*step+step/2-at.x,pz=chunkZ+z*step+step/2-at.z;
                        const auto drift=item.lean*px/5;
                        const auto window=std::max(0,reach-std::abs(px+m.ledge));
                        // Broad vaults stay open across weak bedding; only
                        // their ends pinch into individual fractures.
                        const int32_t t=std::min(100,window*160/std::max(1,reach));
                        const int32_t ease=t*t*(300-2*t)/10000;
                        const auto opening=height*ease/100;
                        const auto roof=std::min(height,opening+m.open/2+m.cleft/3-38);
                        const auto floor=std::min(height,opening*5/8-m.ledge/2);
                        const int32_t fissure=std::abs((px-item.lean*pz/2)+m.cleft*2);
                        const bool shaft=m.cleft>43&&fissure<68&&pz>0&&pz<height-55;
                        if(shaft||(window>45&&pz-drift<roof&&pz-drift>-floor))skirtAir[i]=1;
                    }
            }
        }else if(in.regions.generateNetwork){
            size_t index=0;
            for(const auto& item:plan->chambers){
                const auto at=plan->nodes[item.node].point;
                const bool mainVault=in.regions.carveApproach&&index++==0;
                const auto h=int32_t(item.verticalQ),w=int32_t(item.horizontalQ);
                const auto height=std::min({b,mainVault?h*5/4:h,at.z-1,span-at.z-1});
                const auto width=std::min({a,mainVault?w*3/2:w,
                    at.x-height/2-1,span-at.x-height/2-1});
                carveVault(at.x,at.z,width,height,item.lean);
                if(item.lean)carveVault(at.x+item.lean*width/3,at.z-height/3,width/2,height/2,-item.lean);
                if(mainVault&&width>80&&height>80){
                    // Two overlapping lobes give a roomy centre and a
                    // lower, skewed shoulder rather than one neat ellipse.
                    const int32_t direction=item.lean<0?-1:1;
                    carveVault(at.x-direction*width/3,at.z-height/4,width*2/3,height*2/3,-direction);
                }
            }
        }else{
            carveVault(pivot.x,pivot.z,a,b,skew);
            carveVault(pivot.x+skew*a/2,pivot.z-b/2,a/2,2*b/3,-skew);
        }
    }
    // Cache only on this immutable chunk generation. Routing, weathering,
    // support, chemistry and publication still use their original masks.
    std::vector<std::optional<SurfaceAddress>> surfaceColumns;
    std::vector<std::optional<uint16_t>> biomeColumns;
    if(in.regions.carveApproach){surfaceColumns.resize(f.side);biomeColumns.resize(f.side);}
    std::vector<field::MaterialId> cells(tags.size());
    for(uint16_t z=0;z<f.side;++z) for(uint16_t x=0;x<f.side;++x) {
        const auto i=size_t(z)*f.side+x;
        if(beds.empty()){
            // Preserve the usual fixture/running path unchanged.
            if(tags[i]==3)continue;
            if(tags[i]){cells[i]=in.regions.portals.surround;continue;}
            if(!skirtAir.empty()&&skirtAir[i])continue;
        }
        const auto form=weather->landforms.empty()?weathering::Form::Unchanged:weather->landforms[i];
        const auto xQ=uint16_t(x*step+step/2),zQ=uint16_t(z*step+step/2);
        std::optional<BiomeSample> sample;
        if(!surfaceColumns.empty()){
            auto& surface=surfaceColumns[x];
            if(!surface)surface=baseSurface(f,biome,key.x,xQ);
            if(!surface)return {};
            sample=sampleBiomeFromSurface(biome,key,*surface,zQ);
        }else sample=sampleBiome(f,biome,key,xQ,zQ);
        if(!sample) return {};
        // Preserve the actual, uneven cap rock over ordinary cavities.
        // Through-openings and graded entrances remain genuine cuts.
        const bool crown=!beds.empty()&&form!=weathering::Form::Daylight&&!daylight[i]&&
            sample->depthQ>=0&&sample->depthQ<935+beds[i].ledge+beds[i].cleft/2;
        if(!crown&&form!=weathering::Form::PreserveNative){
            if(tags[i]==3||form==weathering::Form::Cut||form==weathering::Form::Daylight) continue;
            if(tags[i]) { cells[i]=in.regions.portals.surround; continue; }
            if(!skirtAir.empty()&&skirtAir[i]) continue;
        }
        if(sample->depthQ>=0){
            if(in.regions.generateNetwork){
                std::optional<uint16_t> family;
                if(!biomeColumns.empty()){
                    auto& column=biomeColumns[x];
                    if(!column)column=regionalFamilyWeightB(f,key.x,xQ);
                    family=column;
                }else family=regionalFamilyWeightB(f,key.x,xQ);
                if(!family)return {};
                uint64_t noise=14695981039346656037ULL;
                field::hashWord(noise,f.seed);field::hashWord(noise,uint64_t(key.x));field::hashWord(noise,uint64_t(key.z));
                field::hashWord(noise,uint64_t((x*step+step/2)/80));field::hashWord(noise,uint64_t((z*step+step/2)/80));
                const auto cut=uint16_t((noise^(noise>>32))&65535);
                cells[i]=(*family==65535||(*family&&cut<*family))?in.lowerSolid:in.upperSolid;
            }else cells[i]=sample->weightB>=32768?in.lowerSolid:in.upperSolid;
        }
    }
    if(in.regions.generateNetwork){
        // A component contained entirely in this chunk cannot be anchored
        // in a neighbor. Preserve every edge-touching component so the
        // result is independent of which surrounding window is active.
        const auto side=size_t(f.side);
        std::vector<uint8_t> seen(cells.size());
        std::vector<size_t> component;
        for(size_t start=0;start<cells.size();++start){
            if(seen[start]||!cells[start])continue;
            component.clear();component.push_back(start);seen[start]=1;
            bool hooked=false;
            const auto markConnected=[&](size_t i){
                if(seen[i]||!cells[i])return;
                seen[i]=1;component.push_back(i);
            };
            for(size_t i=0;i<component.size();++i){
                const auto at=component[i],x=at%side,z=at/side;
                hooked|=x==0||x+1==side||z==0||z+1==side;
                if(x)markConnected(at-1);
                if(x+1<side)markConnected(at+1);
                if(z)markConnected(at-side);
                if(z+1<side)markConnected(at+side);
            }
            if(!hooked)for(const auto i:component)cells[i]=0;
        }
    }
    auto chunk=field::Chunk::create({key,in.epoch,in.revision},f.side,std::move(cells),registry);
    if(!chunk) return {};
    return chunk;
}
}
