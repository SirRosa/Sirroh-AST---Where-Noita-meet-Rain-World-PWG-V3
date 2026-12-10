#pragma once
#include "NativeVaultRunOwner32.h"
#include "Traversal/LocalDropGraph.h"

// CP651: exact-frame directed ground route candidate for the existing
// stationary and moving Vault owner. Value only; no new gameplay authority,
// persistent lease, pose selector, motor, history or acceptance flag.
namespace d32::vaultowner {
class VaultRouteGraph final {
public:
    struct Node { T::LocalNodeKind kind=T::LocalNodeKind::Stand; T::TerrainTargetDescriptor support; Key native; T::Vec2 center; };
    struct Edge {size_t from=0,to=1; std::vector<pwg::j1::OwnerManifest> dependencies;};
private:
    J::TerrainActionDependency offer_;
    std::array<Node,2> nodes_;
    Edge edge_;
    uint64_t frame_=0;
    pwg::j1::ActivationId activation_;
    VaultRouteGraph()=default;
    static bool matchesPawn(const F::FieldFrame& f,const topology::Seed& seed,Key pawn,const T::CapsuleProfile& cap){
        if(!f.field||!cap.valid()||cap.revision!=f.field->view().profile||seed.frame!=f.field->view().tick)return false;
        const auto& v=f.field->view();
        const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return x.capsule==pawn;});
        const auto b=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& x){return x.key==pawn;});
        return m!=seed.members.end()&&!m->rig&&m->player==v.scope.pawn&&m->generation==v.scope.pawnEpoch&&
            (!m->action||!m->action->ticket.active)&&b!=seed.bodies.end()&&b->shape==topology::Shape::Capsule&&
            !b->noContacts&&std::abs(double(b->half.x)-cap.radiusCm)<=.01&&std::abs(double(b->half.z)-cap.halfHeightCm)<=.01;
    }
    static std::optional<T::TerrainTargetDescriptor> source(const F::FieldFrame& f,
        const topology::Seed& seed,Key native){
        if(!f.field||seed.frame!=f.field->view().tick)return {};
        const auto s=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& x){return x.key==native;});
        if(s==seed.segments.end()||!s->oneSided||s->a.z!=s->b.z||s->a.x<=s->b.x)return {};
        const auto& b=f.field->lease();const auto& v=f.field->view();
        const auto key=F::featureForShape(b,*s);if(!key||key->direction!=2)return {};
        std::optional<T::TerrainTargetDescriptor> result;
        for(size_t i=0;i<b->source->owners.size();++i){
            const auto& o=b->source->owners[i];if(o.key!=key->owner)continue;
            const auto c=b->finalRoot->derived(o.key);if(!c)return {};
            for(size_t k=0;k<c->runs.size();++k){
                if(c->runs[k].direction!=2||c->runs[k].a!=key->start)continue;
                const T::Ref r{T::Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),v.receipt,0.};
                auto a=f.field->describe(r);if(!a||a->feature!=*key)return {};
                auto z=*a;z.parameter=T::ParameterOne;
                const auto right=f.field->resolve(*a),left=f.field->resolve(z);
                if(right.status!=T::Availability::Valid||left.status!=T::Availability::Valid||
                   right.anchor.x<=left.anchor.x||right.anchor.z!=left.anchor.z)return {};
                const auto u=T::encodeParameter((right.anchor.x-f.capsuleCenter.x)/(right.anchor.x-left.anchor.x));
                if(!u||result)return {};
                a->parameter=*u;result=*a;
            }
        }
        return result;
    }
    template<class Binding>
    static std::optional<VaultRouteGraph> project(const J::TerrainActionDependency& offer,
        const Exact11& exact,T::Vec2 terminal,const F::FieldFrame& f,const topology::Seed& seed,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding){
        if(!f.field||!offer.targets[2]||!terminal.finite())return {};
        const auto& v=f.field->view();
        auto from=source(f,seed,contact.support);
        if(!from||F::seedFieldSupport(*f.field,*from,seed,binding)!=contact.support)return {};
        auto to=*offer.targets[2],left=to,right=to;left.parameter=T::ParameterOne;right.parameter=0;
        const auto a=f.field->resolve(left),b=f.field->resolve(right);
        if(a.status!=T::Availability::Valid||b.status!=T::Availability::Valid||
           a.anchor.nz!=1.||b.anchor.nz!=1.||a.anchor.z!=b.anchor.z||
           b.anchor.x<=a.anchor.x||terminal.x<a.anchor.x+cap.radiusCm||terminal.x>b.anchor.x-cap.radiusCm)return {};
        const auto u=T::encodeParameter((b.anchor.x-terminal.x)/(b.anchor.x-a.anchor.x));
        if(!u)return {};
        to.parameter=*u;
        if(F::seedFieldSupport(*f.field,to,seed,binding)!=exact.floor)return {};
        // Conservative full proved coverage. No narrow footprint guess
        // about authored root curves or moving lead/run-out.
        const auto deps=T::graphDependencies(*f.field,{coverage.min,coverage.max});
        if(!deps)return {};
        VaultRouteGraph g;g.offer_=offer;g.frame_=v.tick;g.activation_=f.field->lease()->id;
        g.nodes_={Node{T::LocalNodeKind::Stand,*from,contact.support,f.capsuleCenter},
                  Node{T::LocalNodeKind::Stand,to,exact.floor,terminal}};
        g.edge_.dependencies=*deps;
        if(!T::addFeatureDependency(*f.field,*from,g.edge_.dependencies)||
           !T::addFeatureDependency(*f.field,to,g.edge_.dependencies))return {};
        for(unsigned i=0;i<3;++i)if(!offer.targets[i]||
            !T::addFeatureDependency(*f.field,*offer.targets[i],g.edge_.dependencies))return {};
        return g;
    }
public:
    const auto& nodes()const{return nodes_;}
    const auto& edge()const{return edge_;}
    uint64_t profile()const{return offer_.profile;}
    uint64_t asset()const{return offer_.asset;}
    const J::TerrainActionDependency& offer()const{return offer_;}
    // Representative real ingress uses this same constructor. Selection,
    // draft and full owner proof precede the graph; no second action gate
    // can mint a different clip, target, lead or lifetime.
    template<class Binding>
    static std::optional<VaultRouteGraph> fromSelection(const Definition11& def,const T::FNativeAstAirSelection& selected,
        const T::TerrainTargetDescriptor& front,uint64_t sequence,uint64_t start,uint64_t expires,
        const J::GeometryClosure& closure,const F::FieldFrame& f,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding){
        if(!f.field||!SelectionVault(def,selected))return {};
        const auto draft=def.trusted.action.asset==6?
            V11::dependency<6>(*f.field,front,f.capsuleCenter,cap,def.warpTravel,def.terminalTravel,
                def.trusted,sequence,start,expires,selected.StartTime):
            V11::dependency(*f.field,front,f.capsuleCenter,cap,def.warpTravel,def.terminalTravel,
                def.trusted,sequence,start,expires,selected.StartTime);
        return draft?build(def,*draft,closure,f,seed,pawn,contact,cap,coverage,binding):std::nullopt;
    }
    template<class Binding>
    static std::optional<VaultRouteGraph> fromSelection(const DefinitionRun& def,const T::FNativeAstAirSelection& selected,
        const T::TerrainTargetDescriptor& front,uint64_t sequence,uint64_t start,uint64_t expires,
        const J::GeometryClosure& closure,const F::FieldFrame& f,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission){
        if(!f.field||!SelectionRun(def,selected))return {};
        const auto draft=RunDependency(def,*f.field,front,f.capsuleCenter,cap,sequence,start,expires,selected.StartTime);
        return draft?build(def,*draft,closure,f,seed,pawn,contact,cap,coverage,binding,admission):std::nullopt;
    }
    // Freshness is terrain identity only. Every use requires a new
    // owner witness, even on the same tick (correction can change bodies).
    T::GraphFreshness terrainFreshness(const F::FieldFrame& f)const{
        using G=T::GraphFreshness;
        if(!f.field||f.field->view().scope!=offer_.scope||f.field->view().profile!=offer_.profile||
           f.field->view().tick<frame_)return G::Unavailable;
        const auto& b=f.field->lease();const auto& next=b->id;
        if(next.content.request.world!=activation_.content.request.world||
           next.content.request.fieldEpoch!=activation_.content.request.fieldEpoch||
           next.content.request.domainEpoch!=activation_.content.request.domainEpoch||
           next.content.origin!=activation_.content.origin||
           next.content.nextTx<activation_.content.nextTx)return G::Unavailable;
        for(const auto& dep:edge_.dependencies){
            const auto& all=b->source->owners;
            const auto now=std::find_if(all.begin(),all.end(),[&](const auto& x){return x.key==dep.key;});
            if(now==all.end()||now->owner!=dep.owner||now->halo!=dep.halo)return G::Dirty;
        }
        return next==activation_&&f.field->view().tick==frame_?G::Current:G::NeedsRecheck;
    }
    template<class Binding>
    static std::optional<VaultRouteGraph> build(const Definition11& def,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& f,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding){
        if(!matchesPawn(f,seed,pawn,cap))return {};
        const auto proof=ProveVault(def,offer,closure,f,seed,pawn,contact,cap,coverage,binding);
        return proof?project(offer,proof->exact,proof->exact.geometry.landing,f,seed,contact,cap,coverage,binding):std::nullopt;
    }
    template<class Binding>
    static std::optional<VaultRouteGraph> build(const DefinitionRun& def,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& f,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission){
        if(!matchesPawn(f,seed,pawn,cap))return {};
        const auto proof=ProveRun(def,offer,closure,f,seed,pawn,contact,cap,coverage,binding,nullptr,false,admission);
        return proof?project(offer,proof->exact.anchors,{proof->exact.grid.endX,proof->exact.anchors.geometry.landing.z},
            f,seed,contact,cap,coverage,binding):std::nullopt;
    }
    template<class Def,class Binding,class... Args>
    bool witness(const Def& def,const J::TerrainActionDependency& candidate,const J::GeometryClosure& closure,
        const F::FieldFrame& f,const topology::Seed& seed,Key pawn,const ContactView& contact,
        const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,Args&&... args)const{
        if(terrainFreshness(f)!=T::GraphFreshness::Current||contact.support!=nodes_[0].native||
           f.capsuleCenter.x!=nodes_[0].center.x||f.capsuleCenter.z!=nodes_[0].center.z)return false;
        const auto a=W::encode(offer_),b=W::encode(candidate);if(!a||!b||*a!=*b)return false;
        const auto fresh=build(def,candidate,closure,f,seed,pawn,contact,cap,coverage,binding,std::forward<Args>(args)...);
        if(!fresh)return false;
        for(unsigned i=0;i<2;++i)if(fresh->nodes_[i].native!=nodes_[i].native||
           !T::exactTerrainTarget(fresh->nodes_[i].support,nodes_[i].support)||
           fresh->nodes_[i].center.x!=nodes_[i].center.x||fresh->nodes_[i].center.z!=nodes_[i].center.z)return false;
        return true;
    }
};
}
