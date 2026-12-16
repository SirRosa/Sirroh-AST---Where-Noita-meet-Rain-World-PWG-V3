#pragma once
#include "WorldField/Plan/G6GuidedEgress.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"
#include <set>

namespace pwg::gp060 {
struct GuidedEgressWitness {
    int up=0,down=0,span=0,lift=0;
    size_t runs=0;
    bool entryFootprint=false;
    bool complete()const{return span>0&&up==span&&down==span;}
};
// Technical certificate of this corridor only; the engine's actual input,
// approach from the original entrance and player acceptance are separate.
inline std::optional<GuidedEgressWitness> witnessGuidedEgress(const field::Config& cfg,
    std::shared_ptr<const field::Registry> registry,const GuidedEgress& v,uint64_t epoch,uint64_t revision){
    namespace F=pwg::field;namespace G=pwg::gp060;namespace T=pwg::traversal;
    using W=G::GuidedWindow128;
    if(!cfg.valid()||!registry||!epoch||!revision||cfg.side!=128||cfg.cellCmNumerator!=10||
       cfg.cellCmDenominator!=1||v.window.voxels.size()!=size_t(W::w)*W::h||
       v.caveColumn<0||v.surfaceColumn<0||v.caveColumn>=W::w||v.surfaceColumn>=W::w||
       v.caveColumn==v.surfaceColumn||v.caveFloor<0||v.surfaceFloor>=W::h||v.surfaceFloor<=v.caveFloor)return {};
    // Match the new generated window, including both exterior banks.
    const std::vector<F::Key> owners{{-2,-2},{-2,-1},{-2,0},{-1,-2},{-1,-1},{-1,0},{0,-2},{0,-1},{0,0},{1,-2},{1,-1},{1,0}};
    const T::View view{{cfg.world,epoch,256,2},1,1,1,true};
    const T::CapsuleProfile body{1,30.,86.,.01};
    int floor0=-10000;
    for(int y=0;y<W::h;++y)if(v.window.voxels[size_t(y)*W::w+216])floor0=y+W::bottom*W::side+1;
    if(floor0==-10000)return {};
    int lift=1-floor0;
    F::Chunks chunks;bool good=true;
    // Exact admitGuided128 occupancy projection, including the full halo.
    std::set<F::Key> residents;
    for(const auto key:owners)for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx)
        residents.insert({key.x+dx,key.z+dz});
    for(const auto key:residents){
        std::vector<F::MaterialId> cells(size_t(W::side)*W::side);
        const auto baseX=(key.x-W::left)*W::side,baseZ=(key.z-W::bottom)*W::side-lift;
        for(int z=0;z<W::side;++z)for(int x=0;x<W::side;++x){
            const auto gx=baseX+x,gz=baseZ+z;
            const bool solid=gx>=0&&gx<W::w&&(gz<0||(gz<W::h&&v.window.voxels[size_t(gz)*W::w+size_t(gx)]));
            cells[size_t(z)*W::side+x]=solid?7:0;
        }
        auto ch=F::Chunk::create({key,epoch,revision},cfg.side,std::move(cells),*registry);
        if(!ch){good=false;break;}chunks.emplace(key,std::move(ch));
    }
    if(!good)return {};
    F::Limits limits;limits.chunks=chunks.size();limits.editedChunks=owners.size();limits.totalRuns=2559;
    auto field=F::FieldStore::create(cfg,registry,chunks,limits);
    if(!field)return {};
    auto stage=field->prepare(field->read(),1,1,{},owners);
    if(stage.error!=F::PublishError::None)return {};
    auto rock=stage.prepared.preview();
    F::a1::Origin origin{{0,0},1,3};
    std::vector<T::FieldOwnerBinding> bindings;size_t runs=0;
    for(auto key:owners){auto d=rock->derived(key);runs+=d->runs.size();bindings.push_back({key,bindings.size()+1,d->owner.revision,1,0});}
    auto geom=T::FieldTraversalView::build(rock,view,origin,epoch,std::move(bindings),{{1.,-1279.},{1279.,1279.}},
     [&](const auto&r,const auto&o,const auto&w){return r==rock&&o==origin&&w.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
     [](const F::Material&){return uint64_t(0);},owners.size(),2559,1048576);
    if(!geom)return {};
    const auto fits=[&](T::Vec2 a,T::Vec2 b){
        T::Bounds2 box{{std::min(a.x,b.x)-31,std::min(a.z,b.z)-87},{std::max(a.x,b.x)+31,std::max(a.z,b.z)+87}};
        const auto small=G::CandidateClearanceWindow::build(*geom,box);
        return small&&T::sweepCapsulePath(view,body,{{a,0.},{b,0.}},*small).evidence.status==T::Availability::Valid;
    };
    const int width=std::abs(v.surfaceColumn-v.caveColumn),side=v.surfaceColumn>v.caveColumn?1:-1,rise=v.surfaceFloor-v.caveFloor;
    std::vector<std::vector<T::Vec2>> nodes(size_t(width)+1);
    for(int col=0;col<=width;++col){
        const double x=(W::left*W::side+v.caveColumn+side*col)*10.+5.;
        const double floor=(W::bottom*W::side+v.caveFloor+(G::egressFloor(v.caveFloor,v.surfaceFloor,col,width)-v.caveFloor)+lift+1)*10.;
        for(const auto& e:geom->edges()){
            if(e.a.z!=e.b.z||e.a.x<=e.b.x||x<e.b.x||x>e.a.x||std::abs(e.a.z-floor)>20.)continue;
            T::Vec2 q{x,e.a.z+86.05};
            if(fits(q,q))nodes[size_t(col)].push_back(q);
        }
    }
    const auto arc=[&](T::Vec2 a,T::Vec2 b){
        constexpr double gravity=981.,up=500.,speed=300.;
        const double dz=b.z-a.z,dx=b.x-a.x,disc=up*up-2.*gravity*dz;
        if(disc<0.||dz< -100.||std::abs(dx)>300.)return false;
        const double time=(up+std::sqrt(disc))/gravity;
        if(std::abs(dx)>speed*time)return false;
        auto at=T::Vec2{a.x,a.z+.5},bt=T::Vec2{b.x,b.z+.5};
        if(!fits(a,at)||!fits(bt,b))return false;
        const int n=std::max(2,int(std::ceil(time*60.)));
        const double d=time/n,error=gravity*d*d/8.;
        const T::Bounds2 bounds{{std::min(a.x,b.x)-31-error,std::min(a.z,b.z)-87-error},
            {std::max(a.x,b.x)+31+error,a.z+.5+up*up/(2.*gravity)+87+error}};
        auto small=G::CandidateClearanceWindow::build(*geom,bounds);if(!small)return false;
        std::vector<T::PathPoint> path;path.reserve(size_t(n)+1);
        for(int i=0;i<n;++i){const double t=d*i;path.push_back({{at.x+dx*t/time,at.z+up*t-gravity*t*t/2.},error});}
        path.push_back({bt,0.});
        return T::sweepCapsulePath(view,body,path,*small).evidence.status==T::Availability::Valid;
    };
    auto travel=[&](bool reverse){
        auto at=[&](int i)->const auto&{return nodes[size_t(reverse?width-i:i)];};
        std::vector<std::vector<bool>> reached(size_t(width)+1);
        for(int i=0;i<=width;++i)reached[size_t(i)].resize(at(i).size(),i==0);
        int far=0;
        for(int i=0;i<=width;++i)for(size_t k=0;k<at(i).size();++k)if(reached[size_t(i)][k]){
            far=std::max(far,i);
            const auto a=at(i)[k];
            for(int j=i+1;j<=std::min(width,i+29);++j)for(size_t m=0;m<at(j).size();++m)if(!reached[size_t(j)][m]){
                const auto b=at(j)[m];const auto dx=std::abs(a.x-b.x),dz=std::abs(a.z-b.z);
                const double high=std::max(a.z,b.z);T::Vec2 la{a.x,high},lb{b.x,high};
                if((dx<=24.&&dz<=30.01&&fits(a,la)&&fits(la,lb)&&fits(lb,b))||
                   (dx<=300.&&(dz>30.01||j>i+2)&&arc(a,b)))reached[size_t(j)][m]=true;
            }
        }
        return far;
    };
    // Match the native standing admission, including exact x and swept descent.
    const T::Vec2 entry{-400.,126.};
    const T::CapsuleProfile entryBody{1,30.,86.,0.};
    const auto spawn=findStandingSpawn(view,entryBody,*geom,entry,140.);
    const bool entryOk=spawn&&std::abs(spawn->capsuleCenter.x-entry.x)<=1.&&spawn->capsuleCenter.z<=entry.z&&
       T::sweepCapsulePath(view,entryBody,{{entry,0.},{spawn->capsuleCenter,0.}},*geom).evidence.status==T::Availability::Valid;
    return GuidedEgressWitness{travel(false),travel(true),width,lift,runs,entryOk};
}

struct VerifiedGuidedEgress {
    GuidedEgress candidate;
    GuidedEgressWitness witness;
    uint64_t originalFingerprint=0;
    size_t layoutsChecked=0;
};
inline std::optional<VerifiedGuidedEgress> generateVerifiedGuidedEgress(const field::Config& cfg,
    std::shared_ptr<const field::Registry> registry,const BiomeConfig& biome,
    uint64_t epoch,uint64_t revision,size_t layoutBudget=4){
    if(!registry)return {};
    std::optional<VerifiedGuidedEgress> verified;
    size_t layouts=0;
    const auto selected=buildGuidedWindow128With(cfg,*registry,biome,epoch,revision,
        [&](GuidedWindow128 raw)->std::optional<GuidedWindow128>{
            ++layouts;
            auto recipe=cfg;recipe.generatorHash=0x52363047454e31ULL;
            RegionConfig region{{1,1,200,232,42},11,12,13,650,CaveSurfaceBoundary{0,raw.entranceRegionX},true};
            region.carveApproach=true;region.entryChoice=raw.entryChoice;
            const auto plan=planBiomeRegion(recipe,biome,region,{raw.entranceRegionX,-1});
            if(!plan)return {};
            for(size_t i=0;i<plan->portals.size();++i){
                const auto& p=plan->portals[i];
                if(!plan->portalEnabled[i]||p.edge.axis!=1||p.edge.hi.z!=0)continue;
                const int mouth=int(raw.entranceRegionX*128)+p.centerQ/20-GuidedWindow128::left*128;
                auto choices=guidedEgressCandidates(raw,mouth);
                for(auto& c:choices){
                    auto witness=witnessGuidedEgress(cfg,registry,c,epoch,revision);
                    if(!witness||!witness->complete())continue;
                    if(!witness->entryFootprint){
                        if(!reserveGuidedEntryFootprint(c))continue;
                        witness=witnessGuidedEgress(cfg,registry,c,epoch,revision);
                        if(!witness||!witness->complete()||!witness->entryFootprint)continue;
                    }
                    verified=VerifiedGuidedEgress{std::move(c),*witness,raw.fingerprint,layouts};
                    return verified->candidate.window;
                }
            }
            return {};
        // A blocked ascent usually wants another side of the basin, not
        // eight tiny offsets of the same mouth. Keep the primary recipe first.
        },layoutBudget,true);
    return selected?std::move(verified):std::nullopt;
}
} // namespace pwg::gp060
