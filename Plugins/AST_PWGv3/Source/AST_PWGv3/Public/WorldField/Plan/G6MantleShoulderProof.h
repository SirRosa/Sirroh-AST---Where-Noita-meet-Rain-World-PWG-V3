#pragma once
#include "WorldField/Plan/G6GuidedEgressWitness.h"
#include "WorldField/ActiveSetA.h"

namespace pwg::gp060 {
// Development-only alternate preview. These endpoint checks do not claim
// movement, AST offer admission, authored root motion, or a full climb.
struct MantleShoulderProof {
    VerifiedGuidedEgress result;
    traversal::Vec2 anchor{};
    int side=0;
    int cells=0;
};
inline std::optional<MantleShoulderProof> prepareMantleShoulderProof(
    const field::Config& cfg, const std::shared_ptr<const field::Registry>& registry,
    const VerifiedGuidedEgress& primary,uint64_t epoch,uint64_t rev){
    namespace F=pwg::field;namespace T=pwg::traversal;
    using W=GuidedWindow128;
    const T::View view{{cfg.world,epoch,256,2},1,1,1,true};
    const T::CapsuleProfile body{1,30.,86.,0.};
    const F::a1::Origin origin{{0,0},1,3};
    auto frameFor=[&](const GuidedEgress& c,const GuidedEgressWitness& w)
        ->std::shared_ptr<const T::FieldTraversalView>{
        const auto active=F::a2::ActiveSet::createGuidedEgressLocal(cfg,w.runs);
        if(!active)return {};
        int lift=0;
        const auto source=admitGuided128(cfg,registry,c.window,*active,epoch,rev,lift);
        if(!source||source->contourRuns!=w.runs||lift!=w.lift)return {};
        auto f=F::FieldStore::create(cfg,registry,source->cells,active->fieldLimits());
        if(!f)return {};
        auto prepared=f->prepare(f->read(),1,1,{},active->owners());
        if(prepared.error!=F::PublishError::None)return {};
        const auto p=prepared.prepared.preview();
        std::vector<T::FieldOwnerBinding> bindings;
        for(auto key:active->owners()){
            auto d=p->derived(key);if(!d)return {};
            bindings.push_back({key,bindings.size()+1,d->owner.revision,1,0});
        }
        return T::FieldTraversalView::build(p,view,origin,epoch,std::move(bindings),{{-2559.,-2559.},{2559.,1279.}},
            [&](const auto& r,const auto& o,const auto& w){return r==p&&o==origin&&w.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
            [](const F::Material&){return uint64_t(0);},active->owners().size(),2559,1048576);
    };
    const auto geom=frameFor(primary.candidate,primary.witness);
    if(!geom)return {};
    auto fits=[&](const T::FieldTraversalView& f,T::Vec2 p){
        auto local=CandidateClearanceWindow::build(f,{{p.x-31,p.z-87},{p.x+31,p.z+87}});
        return local&&T::sweepCapsulePath(view,body,{{p,0.}},*local).evidence.status==T::Availability::Valid;
    };
    const auto floor=10.*(W::bottom*W::side+primary.candidate.caveFloor+primary.witness.lift+1);
    const auto caveX=10.*(W::left*W::side+primary.candidate.caveColumn)+5.;
    size_t probes=0;
    for(const auto& e:geom->edges()){
        if(e.a.z!=e.b.z||e.a.x<=e.b.x)continue;
        for(int side:{-1,1}){
            auto anchor=side>0?e.a:e.b;
            if(std::abs(anchor.x-caveX)>160.||anchor.z<floor+140.||anchor.z>floor+310.)continue;
            auto at0=[&](double x,double z){return geom->interior({x,z},view);};
            if(at0(anchor.x-side*5,anchor.z-5)!=T::Interior::Solid||
               at0(anchor.x+side*5,anchor.z-5)!=T::Interior::Air||
               at0(anchor.x-side*5,anchor.z+5)!=T::Interior::Air||
               at0(anchor.x+side*5,anchor.z+5)!=T::Interior::Air)continue;
            // If AST can already select a lower neighbouring nose inside
            // the same near-field, make it the outer edge of one shoulder
            // rather than leave a competing short grip in front of it.
            const auto inner=anchor;
            for(const auto& edge:geom->edges()){
                if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x)continue;
                const auto next=side>0?edge.a:edge.b;
                const double outward=side*(next.x-inner.x);
                const double down=inner.z-next.z;
                if(outward<=0.||outward>25.||down<=0.||down>20.||side*(next.x-anchor.x)<=0.)continue;
                if(at0(next.x-side*5,next.z-5)!=T::Interior::Solid||
                   at0(next.x+side*5,next.z-5)!=T::Interior::Air||
                   at0(next.x-side*5,next.z+5)!=T::Interior::Air||
                   at0(next.x+side*5,next.z+5)!=T::Interior::Air||
                   !fits(*geom,{next.x+side*52.32,next.z-77.52}))continue;
                anchor.x=next.x;
            }
            if(anchor.x==inner.x)continue;
            const double inward=at0(inner.x-side,inner.z-86.)==T::Interior::Air?43.768:60.732;
            if(e.a.x-e.b.x>=inward+30.)continue;
            const T::Vec2 hang{anchor.x+side*52.32,anchor.z-77.52},stand{anchor.x-side*inward,anchor.z+86.02};
            if(!fits(*geom,hang))continue;
            if(++probes>24)return {};
            auto c=primary.candidate;
            const int boundaryX=int(std::lround(anchor.x/10.))-W::left*W::side;
            const int y=int(std::lround(anchor.z/10.))-W::bottom*W::side-primary.witness.lift-1;
            const int width=int(std::ceil((inward+body.radiusCm+8.)/10.));
            if(y<5||y+18>=W::h)continue;
            auto at=[&](int x,int y)->uint8_t&{return c.window.voxels[size_t(y)*W::w+x];};
            int edited=0;bool anchored=true;
            for(int d=0;d<width&&anchored;++d){
                const int x=side>0?boundaryX-1-d:boundaryX+d;
                if(x<4||x>=W::w-4||at(x,y+3)||at(x,y+4)){anchored=false;break;}
                for(int z=y-5;z<=y-2;++z)if(!at(x,z))anchored=false;
                if(!anchored)break;
                for(int z=y-1;z<=y;++z)if(!at(x,z)){at(x,z)=1;++edited;}
                for(int z=y+1;z<=y+2;++z)if(at(x,z)){at(x,z)=0;++edited;}
            }
            if(!anchored||!edited)continue;
            // AST requires an exposed rear corner in addition to a clear
            // standing capsule. Give the supported shelf a shallow relief
            // at its rear, without separating the remaining rock below.
            const int rear=side>0?boundaryX-1-width:boundaryX+width;
            if(rear<4||rear>=W::w-4)continue;
            for(int z=y;z<=y+1;++z)if(at(rear,z)){at(rear,z)=0;++edited;}
            if(edited>20)continue;
            const auto air=guided::boundaryReach(c.window.voxels,W::w,W::h,false);
            const auto rock=guided::boundaryReach(c.window.voxels,W::w,W::h,true);
            c.window.fingerprint=14695981039346656037ULL;
            for(size_t i=0;i<c.window.voxels.size();++i){
                const auto v=c.window.voxels[i];
                if(!(v?rock[i]:air[i])){anchored=false;break;}
                c.window.fingerprint=(c.window.fingerprint^v)*1099511628211ULL;
            }
            if(!anchored)continue;
            auto w=witnessGuidedEgress(cfg,registry,c,epoch,rev);
            if(!w||!w->complete()||!w->entryFootprint||w->lift!=primary.witness.lift)continue;
            const auto changed=frameFor(c,*w);
            if(!changed||!fits(*changed,hang)||!fits(*changed,stand))continue;
            const bool exactTop=std::any_of(changed->edges().begin(),changed->edges().end(),[&](const auto& edge){
                if(edge.a.z!=anchor.z||edge.b.z!=anchor.z||edge.a.x-edge.b.x<=60.||edge.a.x-edge.b.x>150.||
                   (side>0?edge.a.x:edge.b.x)!=anchor.x||stand.x<edge.b.x+body.radiusCm||stand.x>edge.a.x-body.radiusCm)return false;
                const double back=side>0?edge.b.x:edge.a.x;
                const auto at=[&](double x,double z){return changed->interior({x,z},view);};
                for(double x:{back-side*5.,back+side*5.,anchor.x-side*5.,anchor.x+side*5.})
                    if(at(x,anchor.z+5.)!=T::Interior::Air)return false;
                return at(back-side*5.,anchor.z-5.)==T::Interior::Air&&at(back+side*5.,anchor.z-5.)==T::Interior::Solid&&
                    at(anchor.x-side*5.,anchor.z-5.)==T::Interior::Solid&&at(anchor.x+side*5.,anchor.z-5.)==T::Interior::Air;
            });
            if(exactTop)return MantleShoulderProof{{std::move(c),*w,primary.originalFingerprint,primary.layoutsChecked},anchor,side,edited};
        }
    }
    return {};
}
} // namespace pwg::gp060