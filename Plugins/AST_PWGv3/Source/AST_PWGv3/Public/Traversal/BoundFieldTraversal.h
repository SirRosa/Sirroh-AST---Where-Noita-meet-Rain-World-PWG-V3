// W40-4: exact-frame projection of the existing J1 BoundLease. No terrain
// store, history, solver, wire authority or Actor ownership is introduced.
#pragma once
#include "Integration/GP020GP030J1.h"
#include "Traversal/FieldTraversalView.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "Traversal/ActionRuntime.h"

namespace pwg::traversal {
// Q0.32 plus the exact endpoint 2^32. Always reconstruct from the descriptor.
inline constexpr uint64_t ParameterOne=uint64_t{1}<<32;
inline std::optional<uint64_t> encodeParameter(double u){
    if(!std::isfinite(u)||u<0||u>1)return {};
    return uint64_t(std::floor(u*double(ParameterOne)+.5));
}
inline double decodeParameter(uint64_t u){return double(u)/double(ParameterOne);}
inline bool equalRun(const field::Run& a,const field::Run& b){
    return a.a==b.a&&a.b==b.b&&a.ghostBefore==b.ghostBefore&&
           a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
// K40-A descriptor; local Ref tokens are deliberately NOT serialized.
// Rebind across mutation/origin revision requires an explicit K40-C proof.
struct TerrainTargetDescriptor {
    j1::ActivationId activation;
    j1::FeatureKey feature;
    field::Run run;
    uint64_t parameter=0;
};
struct LedgeProfile {
    QueryProfile query; // actual trusted AST capability mapping and reach
    CapsuleProfile capsule;
    double hangOutwardCm=0,hangDownCm=0; // authored grip -> capsule center
    int outwardSide=0; // -1 left of ledge, +1 right, 0 either
    bool valid()const{
        return query.valid()&&capsule.valid()&&query.revision==capsule.revision&&
            std::isfinite(hangOutwardCm)&&hangOutwardCm>0&&
            std::isfinite(hangDownCm)&&hangDownCm>0&&
            (outwardSide==-1||outwardSide==0||outwardSide==1);
    }
};
struct LedgeTarget {
    TerrainTargetDescriptor descriptor;
    Ref ref; // local, exact lease only
    Anchor anchor;
    Vec2 hangCenter;
    double distanceSquared=0;
};
enum class LedgeStatus:uint8_t {Ready,NoTarget,Unavailable,Incomplete,Invalid};
struct LedgeQuery {
    LedgeStatus status=LedgeStatus::Invalid;
    std::vector<LedgeTarget> targets;
    size_t visited=0,edgeVisits=0;
};
// Exact scoped proof for a static, attached Front grip only. This is
// geometry evidence, not an accepted command or permission to rebind an
// active NP action. The existing owner must admit it atomically at CAS and
// carry its value through the authenticated cutover/history.
struct StaticGripContinuation {
    Scope scope;
    uint64_t sequence=0,profile=0,tick=0;
    TerrainTargetDescriptor before,after;
    Ref previous,next;
    Anchor anchor;
    size_t visited=0,materialReads=0,edgeVisits=0;
};
class BoundFieldTraversal final {
    // Non-owning history semantics: only the current query pins the admitted
    // immutable lease. Persist the descriptor in the EXISTING action history.
    j1::BoundLease bound_;
    View view_;
    std::shared_ptr<const FieldTraversalView> field_;
    std::vector<j1::OwnerManifest> owners_; // complete sorted canonical inventory
    std::array<bool,12> localOwners_{};
    bool basinLocal_=false;
    BoundFieldTraversal()=default;
    static bool validBinding(const View& v,const j1::BoundLease& b,uint64_t resolvedTick,bool basinLocal=false){
        if(!b||!b->source||!b->finalRoot||!b->source->unboundPreview||
           !v.scope.valid()||!v.coherent||!v.profile||v.tick!=resolvedTick)return false;
        const auto& id=b->id.content;const auto& cfg=b->finalRoot->config();
        return cfg.valid()&&id==b->source->id&&id.request.world==cfg.world&&
            id.request.world==v.scope.world&&id.request.domainEpoch==v.scope.domainEpoch&&
            id.request.fieldEpoch&&id.origin.revision&&id.origin.radius>=0&&id.origin.radius<=8&&
            id.job&&v.receipt==id.job&&id.geometryRevision&&id.nextTx&&
            id.baseTx!=UINT64_MAX&&id.nextTx==id.baseTx+1&&id.nextTx==b->finalRoot->transaction()&&
            b->id.activationTick&&b->id.activationTick==b->finalRoot->tick()&&
            b->id.completedDomainTick==b->id.activationTick-1&&b->id.nativeOutputFrame>=0&&
            resolvedTick>=b->id.activationTick&&
            std::any_of(id.digest.begin(),id.digest.end(),[](auto n){return n!=0;})&&
            (basinLocal?(((cfg.generatorHash==gp060::GuidedWorldHash&&b->source->totalRuns==2512&&
                b->source->owners.size()==10&&b->finalRoot->chunks().size()==28)||
                (cfg.generatorHash==gp060::GuidedEgressWorldHash&&b->source->totalRuns>0&&b->source->totalRuns<=2559&&
                b->source->owners.size()==12&&b->finalRoot->chunks().size()==30))&&cfg.side==128&&
                uint64_t(cfg.cellCmNumerator)==10ULL*cfg.cellCmDenominator&&id.origin.radius==3):
                (!b->source->owners.empty()&&b->source->owners.size()<=4&&b->source->totalRuns<=512))&&
            ((cfg.side==128&&uint64_t(cfg.cellCmNumerator)==10ULL*cfg.cellCmDenominator)||
             (cfg.side==256&&uint64_t(cfg.cellCmNumerator)==5ULL*cfg.cellCmDenominator));
    }
    const field::Run* runFor(const Ref& ref)const{
        if(ref.source!=Source::Terrain||!ref.valid()||ref.owner>owners_.size()||
           ref.bundle!=bound_->id.content.job)return nullptr;
        const auto& o=owners_[size_t(ref.owner-1)];
        if(ref.generation!=o.owner.revision)return nullptr;
        const auto c=bound_->finalRoot->derived(o.key);
        if(!c||ref.feature>c->runs.size())return nullptr;
        return &c->runs[size_t(ref.feature-1)];
    }
    // A convex top corner only: a collinear ghost at a chunk seam is not a ledge.
    static int outward(const field::Run& r,uint64_t parameter){
        if(r.direction!=2||r.a.z!=r.b.z||r.a.x<=r.b.x)return 0;
        if(parameter==0&&r.ghostBefore.x==r.a.x&&r.ghostBefore.z<r.a.z)return 1;
        if(parameter==ParameterOne&&r.ghostAfter.x==r.b.x&&r.ghostAfter.z<r.b.z)return -1;
        return 0;
    }
    LedgeStatus cornerOccupancy(const Anchor& a,int side)const{
        const auto& cfg=bound_->finalRoot->config();
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        // A contour ghost can describe a top corner even at a diagonal
        // solid/solid touch. Require all four actual cell quadrants: the
        // interior below must be solid, and the other three must be air.
        // Sample cell centers on the exact immutable admitted view; missing
        // coverage is unknown, never evidence of a free corner.
        const double halfCell=cell*.5;
        const double inside=a.x-side*halfCell,outside=a.x+side*halfCell;
        const auto belowIn=field_->interior({inside,a.z-halfCell},view_);
        const auto aboveIn=field_->interior({inside,a.z+halfCell},view_);
        const auto belowOut=field_->interior({outside,a.z-halfCell},view_);
        const auto aboveOut=field_->interior({outside,a.z+halfCell},view_);
        if(belowIn==Interior::Unknown||aboveIn==Interior::Unknown||
           belowOut==Interior::Unknown||aboveOut==Interior::Unknown)return LedgeStatus::Unavailable;
        if(belowIn!=Interior::Solid||aboveIn!=Interior::Air||
           belowOut!=Interior::Air||aboveOut!=Interior::Air)return LedgeStatus::NoTarget;
        return LedgeStatus::Ready;
    }
    LedgeStatus evaluate(const TerrainTargetDescriptor& desc,const LedgeProfile& p,Vec2 hand,Vec2 center,
                         size_t maxEdgeVisits,size_t& used,LedgeTarget& out)const{
        auto ref=localRef(desc);
        if(!ref)return LedgeStatus::Unavailable;
        const int side=outward(desc.run,desc.parameter);
        if(!side||(p.outwardSide&&side!=p.outwardSide))return LedgeStatus::NoTarget;
        const auto& cfg=bound_->finalRoot->config();
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        if(double(desc.run.a.x-desc.run.b.x)*cell<p.query.gripMarginCm)return LedgeStatus::NoTarget;
        auto caps=field_->features()->capabilities(*ref,view_);
        if(!caps)return LedgeStatus::Unavailable;
        if((*caps&p.query.capability)!=p.query.capability)return LedgeStatus::NoTarget;
        const auto ev=field_->features()->resolve(*ref,view_);
        if(ev.status!=Availability::Valid)return LedgeStatus::Unavailable;
        const auto& a=ev.anchor;
        if(a.nx*p.query.desiredNormal.x+a.nz*p.query.desiredNormal.z<p.query.minNormalDot)return LedgeStatus::NoTarget;
        const double dist=std::hypot(a.x-hand.x,a.z-hand.z);
        if(!std::isfinite(dist)||dist>p.query.reachCm)return LedgeStatus::NoTarget;
        const auto corner=cornerOccupancy(a,side);
        if(corner!=LedgeStatus::Ready)return corner;
        const Vec2 hang{a.x+side*p.hangOutwardCm,a.z-p.hangDownCm};
        // Exact linear approach witness; a nonlinear authored path must also
        // pass sweepCapsulePath with verified chord error before admission.
        if(used>=maxEdgeVisits)return LedgeStatus::Incomplete;
        auto clear=sweepCapsulePath(view_,p.capsule,{{center,0},{hang,0}},*field_,1,maxEdgeVisits-used);
        used+=clear.work.edgeVisits;
        if(clear.evidence.status==Availability::Removed)return LedgeStatus::NoTarget;
        if(clear.evidence.status!=Availability::Valid)
            return used>=maxEdgeVisits?LedgeStatus::Incomplete:LedgeStatus::Unavailable;
        out={desc,*ref,a,hang,dist*dist};return LedgeStatus::Ready;
    }
    // The existing history/current authority resolves the full immutable
    // lease. The solo basin projects only the touched owners into the query;
    // their tokens remain full-lease ordinals. Query budgets are unchanged.
    static std::shared_ptr<const BoundFieldTraversal> buildView(
        View view,const j1::BoundLease& expected,const j1::BoundLease& actual,uint64_t resolvedTick,
        FeatureCoverage coverage,MaterialCapabilityMap materialCapabilities,
        size_t maxRuns,size_t maxMaterialReads,bool basinLocal){
        if(!expected||expected!=actual||!validBinding(view,actual,resolvedTick,basinLocal)||
           !materialCapabilities||!maxRuns||maxRuns>512||
           (!basinLocal&&actual->source->totalRuns>maxRuns))return {};
        if(!coverage.min.finite()||!coverage.max.finite()||
           coverage.min.x>coverage.max.x||coverage.min.z>coverage.max.z)return {};
        auto out=std::shared_ptr<BoundFieldTraversal>(new BoundFieldTraversal);
        out->bound_=actual;out->view_=view;out->owners_=actual->source->owners;out->basinLocal_=basinLocal;
        const auto& id=actual->id.content;
        std::vector<FieldOwnerBinding> bindings;size_t total=0,localTotal=0;
        const auto& cfg=actual->finalRoot->config();
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        const auto address=[&](Vec2 p)->std::optional<field::Address>{
            const double x=std::floor(p.x/cell),z=std::floor(p.z/cell);
            if(x<INT32_MIN||x>INT32_MAX||z<INT32_MIN||z>INT32_MAX)return {};
            return field::offset(field::Address{id.origin.chunk,0,0},int32_t(x),int32_t(z),cfg.side);
        };
        const auto lo=basinLocal?address(coverage.min):std::optional<field::Address>{};
        const auto hi=basinLocal?address(coverage.max):std::optional<field::Address>{};
        if(basinLocal&&(!lo||!hi))return {};
        for(size_t i=0;i<out->owners_.size();++i){
            const auto& o=out->owners_[i];
            if(i&&!(out->owners_[i-1].key<o.key))return {};
            const auto c=actual->finalRoot->derived(o.key);
            if(!c||o.owner!=c->owner||o.halo!=c->dependencies||o.owner.key!=o.key||
               o.owner.epoch!=id.request.fieldEpoch||!o.owner.revision||
               c->runs.size()>actual->source->totalRuns-total||
               c!=actual->source->unboundPreview->derived(o.key))return {};
            total+=c->runs.size();
            const bool local=!basinLocal||(o.key.x>=lo->chunk.x&&o.key.x<=hi->chunk.x&&
                                           o.key.z>=lo->chunk.z&&o.key.z<=hi->chunk.z);
            if(!local)continue;
            if(c->runs.size()>maxRuns-localTotal)return {};
            localTotal+=c->runs.size();
            if(basinLocal)out->localOwners_[i]=true;
            bindings.push_back({o.key,uint64_t(i+1),o.owner.revision,id.job,UINT64_MAX});
        }
        if(total!=actual->source->totalRuns)return {};
        // No omitted derived owner masquerading as complete coverage.
        if(actual->finalRoot->chunks().size()>36)return {};
        for(const auto& item:actual->finalRoot->chunks()){
            if(!actual->finalRoot->derivedReady(item.first))continue;
            if(std::none_of(out->owners_.begin(),out->owners_.end(),[&](const auto& o){return o.key==item.first;}))return {};
        }
        auto gate=[&](const j1::Root& root,field::a1::Origin origin,const View& requested){
            return root==actual->finalRoot&&origin==id.origin&&requested.scope==view.scope&&
                requested.tick==resolvedTick&&requested.receipt==id.job&&requested.profile==view.profile?
                Availability::Valid:Availability::Unavailable;
        };
        out->field_=FieldTraversalView::build(actual->finalRoot,view,id.origin,id.request.fieldEpoch,
            std::move(bindings),coverage,gate,std::move(materialCapabilities),4,maxRuns,maxMaterialReads);
        return out->field_?out:std::shared_ptr<const BoundFieldTraversal>{};
    }
public:
    static std::shared_ptr<const BoundFieldTraversal> build(
        View view,const j1::BoundLease& expected,const j1::BoundLease& actual,uint64_t resolvedTick,
        FeatureCoverage coverage,MaterialCapabilityMap materialCapabilities,
        size_t maxRuns=512,size_t maxMaterialReads=65536){
        return buildView(view,expected,actual,resolvedTick,coverage,std::move(materialCapabilities),maxRuns,maxMaterialReads,false);
    }
    // Read-only. Only the exact already-admitted standalone full field may
    // use this projection. No transport admission or stateless bootstrap.
    static std::shared_ptr<const BoundFieldTraversal> buildGuidedBasinLocal(
        View view,const j1::BoundLease& expected,const j1::BoundLease& actual,uint64_t resolvedTick,
        FeatureCoverage coverage,MaterialCapabilityMap materialCapabilities){
        return buildView(view,expected,actual,resolvedTick,coverage,std::move(materialCapabilities),512,65536,true);
    }
    // Caller has already admitted the exact current frame and is preparing
    // its next fixed command on the SAME pinned lease, before a cutover.
    // This is a local read-only interval view, not a future root lookup.
    // A changed lease/scope/profile/receipt, non-adjacent tick, or expanded
    // query coverage must use the ordinary validated build (or refuse).
    std::shared_ptr<const BoundFieldTraversal> nextSameLease(
            const j1::BoundLease& expected,const j1::BoundLease& actual,uint64_t resolvedTick)const{
        if(!field_||!expected||expected!=actual||actual!=bound_||
           view_.tick==UINT64_MAX||resolvedTick!=view_.tick+1)return {};
        auto next=view_;next.tick=resolvedTick;
        if(!validBinding(view_,actual,view_.tick,basinLocal_)||!validBinding(next,actual,resolvedTick,basinLocal_))return {};
        auto field=field_->nextStaticView(next);if(!field)return {};
        std::shared_ptr<BoundFieldTraversal> out(new BoundFieldTraversal(*this));
        out->view_=next;out->field_=std::move(field);
        return out;
    }
    const View& view()const{return view_;}
    const j1::BoundLease& lease()const{return bound_;}
    const FieldTraversalView& geometry()const{return *field_;}
    std::optional<TerrainTargetDescriptor> describe(const Ref& ref)const{
        const auto* r=runFor(ref);const auto u=encodeParameter(ref.parameter);
        if(!r||!u)return {};
        const auto& o=owners_[size_t(ref.owner-1)];
        const auto& id=bound_->id.content;
        return TerrainTargetDescriptor{bound_->id,{id.request.fieldEpoch,o.key,o.halo,r->a,r->direction,id.origin.revision},*r,*u};
    }
    std::optional<Ref> localRef(const TerrainTargetDescriptor& d)const{
        if(d.activation!=bound_->id||d.parameter>ParameterOne)return {};
        const auto& id=bound_->id.content;
        if(d.feature.fieldEpoch!=id.request.fieldEpoch||d.feature.originRevision!=id.origin.revision)return {};
        for(size_t i=0;i<owners_.size();++i){
            const auto& o=owners_[i];if(o.key!=d.feature.owner)continue;
            if(o.halo!=d.feature.halo)return {};
            const auto c=bound_->finalRoot->derived(o.key);
            std::optional<Ref> result;
            for(size_t k=0;k<c->runs.size();++k){
                const auto& r=c->runs[k];
                if(r.a!=d.feature.start||r.direction!=d.feature.direction)continue;
                if(result||!equalRun(r,d.run))return {};
                result=Ref{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),id.job,decodeParameter(d.parameter)};
            }
            return result;
        }
        return {};
    }
    Evidence resolve(const TerrainTargetDescriptor& d)const{
        const auto r=localRef(d);
        return r?field_->features()->resolve(*r,view_):Evidence{Availability::Stale,view_.tick,view_.receipt,{}};
    }
    // Exact-frame top-corner proof, shared by selection and direct
    // successor validation. Geometry only; no action permission, sweep
    // or montage evidence is implied. Unknown coverage stays unavailable.
    LedgeStatus convexGripCorner(const TerrainTargetDescriptor& desc,int side,uint64_t capability=1)const{
        if((side!=-1&&side!=1)||!capability)return LedgeStatus::Invalid;
        const auto ref=localRef(desc);
        if(!ref)return LedgeStatus::Unavailable;
        if(outward(desc.run,desc.parameter)!=side)return LedgeStatus::NoTarget;
        const auto caps=field_->features()->capabilities(*ref,view_);
        if(!caps)return LedgeStatus::Unavailable;
        if((*caps&capability)!=capability)return LedgeStatus::NoTarget;
        const auto ev=field_->features()->resolve(*ref,view_);
        if(ev.status!=Availability::Valid)return LedgeStatus::Unavailable;
        if(ev.anchor.nx!=0.||ev.anchor.nz!=1.)return LedgeStatus::NoTarget;
        return cornerOccupancy(ev.anchor,side);
    }
    // PREPARE is not an activation. Only an already attached exact Front
    // grip may continue on this admitted lease. This check grants neither
    // a new action nor a transfer to a prospective/new geometry.
    // Bind an exact upward contact from a separately validated standing
    // capsule to its existing immutable terrain segment. No nearest body,
    // implicit support or new action permission.
    std::optional<TerrainTargetDescriptor> exactTopSupportAt(Vec2 contact,size_t budget=512)const{
        if(!contact.finite()||!budget||budget>512)return {};
        std::optional<TerrainTargetDescriptor> selected;
        size_t visited=0;
        for(size_t i=0;i<owners_.size();++i){
            if(basinLocal_&&!localOwners_[i])continue;
            const auto& o=owners_[i];
            const auto c=bound_->finalRoot->derived(o.key);if(!c)return {};
            for(size_t j=0;j<c->runs.size();++j){
                if(++visited>budget)return {};
                if(c->runs[j].direction!=2)continue;
                Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(j+1),view_.receipt,0.};
                const auto a=field_->features()->resolve(r,view_);
                r.parameter=1.;
                const auto b=field_->features()->resolve(r,view_);
                if(a.status!=Availability::Valid||b.status!=Availability::Valid)return {};
                if(a.anchor.nz!=1.||b.anchor.nz!=1.||a.anchor.z!=b.anchor.z||
                   std::abs(contact.z-a.anchor.z)>.1||contact.x<=b.anchor.x||contact.x>=a.anchor.x)continue;
                r.parameter=(a.anchor.x-contact.x)/(a.anchor.x-b.anchor.x);
                const auto d=describe(r);
                if(!d||resolve(*d).status!=Availability::Valid||selected)return {};
                selected=d;
            }
        }
        return selected;
    }
    bool retainsStaticGrip(const ActionState& action,const TerrainTargetDescriptor& descriptor)const{
        const auto& t=action.ticket;const auto& p=t.plan;const auto& d=action.definition;
        constexpr auto role=bit(Role::Front);
        if(!t.active||action.suspended||t.phase!=Phase::Attached||t.held!=role||
           !p.valid()||p.scope!=view_.scope||p.profile!=view_.profile||
           t.lastTick!=view_.tick||t.lastTick>=p.expiresTick||
           p.required[unsigned(Phase::Attached)]!=role||p.grips[unsigned(Phase::Attached)]!=role||
           d.modes[unsigned(Phase::Attached)]!=DriveMode::Grip||
           d.supportRoles[unsigned(Phase::Attached)]!=Role::Front||
           !visible(action.clip.phase)||!matchingClip(d,p,action.clip,view_))return false;
        for(unsigned i=1;i<RoleCount;++i)if(p.targets[i].valid())return false;
        const auto ref=localRef(descriptor);const auto& old=p.targets[0];
        return ref&&outward(descriptor.run,descriptor.parameter)&&old.source==ref->source&&
            old.owner==ref->owner&&old.generation==ref->generation&&old.feature==ref->feature&&
            old.bundle==ref->bundle&&old.parameter==ref->parameter&&
            resolve(descriptor).status==Availability::Valid;
    }
    LedgeQuery ledges(const LedgeProfile& p,Vec2 hand,Vec2 center,
                     size_t maxVisited=512,size_t maxCandidates=32,size_t maxEdgeVisits=65536)const{
        LedgeQuery out;
        if(!p.valid()||p.query.revision!=view_.profile||!hand.finite()||!center.finite()||
           !maxVisited||maxVisited>512||!maxCandidates||maxCandidates>128||!maxEdgeVisits||maxEdgeVisits>65536)return out;
        if(field_->coverage({{hand.x-p.query.reachCm,hand.z-p.query.reachCm},
                             {hand.x+p.query.reachCm,hand.z+p.query.reachCm}},view_)!=Availability::Valid){
            out.status=LedgeStatus::Unavailable;return out;
        }
        for(size_t i=0;i<owners_.size();++i){
            if(basinLocal_&&!localOwners_[i])continue;
            const auto& o=owners_[i];const auto c=bound_->finalRoot->derived(o.key);
            for(size_t k=0;k<c->runs.size();++k){
                if(out.visited==maxVisited){out.targets.clear();out.status=LedgeStatus::Incomplete;return out;}
                ++out.visited;
                for(uint64_t u:{uint64_t{0},ParameterOne}){
                    if(!outward(c->runs[k],u))continue;
                    Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),
                          bound_->id.content.job,decodeParameter(u)};
                    auto desc=describe(r);
                    if(!desc){out.targets.clear();out.status=LedgeStatus::Unavailable;return out;}
                    LedgeTarget candidate;
                    const auto status=evaluate(*desc,p,hand,center,maxEdgeVisits,out.edgeVisits,candidate);
                    if(status==LedgeStatus::NoTarget)continue;
                    if(status!=LedgeStatus::Ready||out.targets.size()==maxCandidates){
                        out.targets.clear();out.status=status==LedgeStatus::Ready?LedgeStatus::Incomplete:status;return out;
                    }
                    out.targets.push_back(std::move(candidate));
                }
            }
        }
        std::sort(out.targets.begin(),out.targets.end(),[](const auto& a,const auto& b){
            if(a.distanceSquared!=b.distanceSquared)return a.distanceSquared<b.distanceSquared;
            if(featureKey(a.ref)!=featureKey(b.ref))return featureKey(a.ref)<featureKey(b.ref);
            return a.descriptor.parameter<b.descriptor.parameter;
        });
        out.status=out.targets.empty()?LedgeStatus::NoTarget:LedgeStatus::Ready;return out;
    }
    // Original Check Vertical Run Ledge (48E6B387): capsule 25/35 from
    // wall Front + normal*65 to Front - normal*25, at attach Z + 200.
    // The top-corner descriptor replaces AST's authored ledge actor spline
    // in the native X/Z terrain. The caller supplies immutable attach height.
    // Query only: no mutation, no new motor, no future target extrapolation.
    LedgeQuery verticalSuccessLedges(const LedgeProfile& profile,
            const TerrainTargetDescriptor& source,Vec2 center,double attachZ,int style,
            size_t maxVisited=512,size_t maxCandidates=32,size_t maxEdgeVisits=65536)const{
        LedgeQuery out;
        const int side=profile.outwardSide;
        if(!profile.valid()||profile.query.revision!=view_.profile||!center.finite()||
           !std::isfinite(attachZ)||(side!=-1&&side!=1)||style<0||style>1||
           !maxVisited||maxVisited>512||!maxCandidates||maxCandidates>128||
           !maxEdgeVisits||maxEdgeVisits>65536)return out;
        auto deny=[&](LedgeStatus s){out.targets.clear();out.status=s;return out;};
        const auto src=localRef(source);
        const auto wall=resolve(source);
        if(!src||wall.status!=Availability::Valid||wall.anchor.nx!=side||wall.anchor.nz!=0)
            return deny(LedgeStatus::Unavailable);
        const double z=attachZ+200.,a=wall.anchor.x+side*65.,b=wall.anchor.x-side*25.;
        const Bounds2 envelope{{std::min(a,b)-25.,z-35.},{std::max(a,b)+25.,z+35.}};
        if(field_->coverage(envelope,view_)!=Availability::Valid)return deny(LedgeStatus::Unavailable);
        for(size_t i=0;i<owners_.size();++i){
            const auto& o=owners_[i];const auto c=bound_->finalRoot->derived(o.key);
            if(!c)return deny(LedgeStatus::Unavailable);
            for(size_t k=0;k<c->runs.size();++k){
                if(out.visited==maxVisited)return deny(LedgeStatus::Incomplete);
                ++out.visited;
                for(uint64_t u:{uint64_t{0},ParameterOne}){
                    if(outward(c->runs[k],u)!=side)continue;
                    Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),bound_->id.content.job,decodeParameter(u)};
                    auto desc=describe(r);if(!desc)return deny(LedgeStatus::Unavailable);
                    auto ev=resolve(*desc);if(ev.status!=Availability::Valid)return deny(LedgeStatus::Unavailable);
                    const auto& q=ev.anchor;
                    if(q.z<=wall.anchor.z)continue;
                    const double dx=std::max({std::min(a,b)-q.x,q.x-std::max(a,b),0.});
                    const double dz=std::max(0.,std::abs(q.z-z)-10.);
                    if(std::hypot(dx,dz)>25.)continue;
                    const auto interior=field_->interior({q.x-side,q.z-profile.capsule.halfHeightCm},view_);
                    if(interior==Interior::Unknown)return deny(LedgeStatus::Unavailable);
                    if(int(interior==Interior::Air)!=style)continue;
                    const Vec2 hang{q.x+side*profile.hangOutwardCm,q.z-profile.hangDownCm};
                    LedgeTarget candidate;
                    // Witness the final capsule here; actual nonlinear root
                    // and all current obstacles are rechecked at owner start.
                    const auto status=evaluate(*desc,profile,{q.x,q.z},hang,maxEdgeVisits,out.edgeVisits,candidate);
                    if(status==LedgeStatus::NoTarget)continue;
                    if(status!=LedgeStatus::Ready||out.targets.size()==maxCandidates)
                        return deny(status==LedgeStatus::Ready?LedgeStatus::Incomplete:status);
                    candidate.distanceSquared=(q.x-center.x)*(q.x-center.x)+(q.z-center.z)*(q.z-center.z);
                    out.targets.push_back(std::move(candidate));
                }
            }
        }
        std::sort(out.targets.begin(),out.targets.end(),[](const auto& a,const auto& b){
            if(a.distanceSquared!=b.distanceSquared)return a.distanceSquared<b.distanceSquared;
            if(featureKey(a.ref)!=featureKey(b.ref))return featureKey(a.ref)<featureKey(b.ref);
            return a.descriptor.parameter<b.descriptor.parameter;
        });
        out.status=out.targets.empty()?LedgeStatus::NoTarget:LedgeStatus::Ready;
        return out;
    }
    // Original Back Hop Check: backward 300 cm/s, upward 300 cm/s,
    // gravity -980, 15 Hz for one second, capsule 50/80. The authored
    // loop ignores its first two samples. Unlike ordinary ledges(), do
    // not require a straight source-to-target capsule path: the accepted
    // montage's complete trajectory must be witnessed by the owner.
    LedgeQuery backHopLedges(const LedgeProfile& profile,const TerrainTargetDescriptor& source,
            Vec2 center,size_t maxVisited=512,size_t maxCandidates=32,size_t maxEdgeVisits=65536,int climbStyle=-1)const{
        LedgeQuery out;
        const int fromSide=outward(source.run,source.parameter);
        if(climbStyle< -1||climbStyle>1||!profile.valid()||profile.query.revision!=view_.profile||!center.finite()||!fromSide||
           profile.outwardSide!=-fromSide||!maxVisited||maxVisited>512||
           !maxCandidates||maxCandidates>128||!maxEdgeVisits||maxEdgeVisits>65536)return out;
        auto deny=[&](LedgeStatus s){out.targets.clear();out.status=s;return out;};
        const auto sourceStatus=convexGripCorner(source,fromSide);
        if(sourceStatus!=LedgeStatus::Ready)return deny(sourceStatus);
        constexpr double speed=300.,gravity=980.,radius=50.,halfHeight=80.;
        const double end=center.x+fromSide*speed;
        const Bounds2 envelope{{std::min(center.x,end)-radius,center.z+speed-.5*gravity-halfHeight},
                               {std::max(center.x,end)+radius,center.z+speed*speed/(2*gravity)+halfHeight}};
        if(field_->coverage(envelope,view_)!=Availability::Valid)return deny(LedgeStatus::Unavailable);
        for(size_t i=0;i<owners_.size();++i){
            const auto& o=owners_[i];const auto c=bound_->finalRoot->derived(o.key);
            if(!c)return deny(LedgeStatus::Unavailable);
            for(size_t k=0;k<c->runs.size();++k){
                if(out.visited==maxVisited)return deny(LedgeStatus::Incomplete);
                ++out.visited;
                for(uint64_t u:{uint64_t{0},ParameterOne}){
                    if(outward(c->runs[k],u)!=profile.outwardSide)continue;
                    Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),
                          bound_->id.content.job,decodeParameter(u)};
                    auto desc=describe(r);if(!desc)return deny(LedgeStatus::Unavailable);
                    auto ev=resolve(*desc);if(ev.status!=Availability::Valid)return deny(LedgeStatus::Unavailable);
                    const auto& a=ev.anchor;
                    if(fromSide*(a.x-center.x)<=0.)continue;
                    bool witnessed=false;
                    for(unsigned sample=2;sample<=15;++sample){
                        const double t=double(sample)/15.;
                        const double x=center.x+fromSide*speed*t,z=center.z+speed*t-.5*gravity*t*t;
                        // Exact point inclusion in the original upright capsule
                        // at an authored PredictProjectilePath sample.
                        const double dz=std::max(0.,std::abs(a.z-z)-(halfHeight-radius));
                        if(std::hypot(a.x-x,dz)<=radius){witnessed=true;break;}
                    }
                    if(!witnessed)continue;
                    if(climbStyle>=0){
                        const auto interior=field_->interior({a.x-profile.outwardSide,a.z-profile.capsule.halfHeightCm},view_);
                        if(interior==Interior::Unknown)return deny(LedgeStatus::Unavailable);
                        if(int(interior==Interior::Air)!=climbStyle)continue;
                    }
                    const Vec2 hang{a.x+profile.outwardSide*profile.hangOutwardCm,a.z-profile.hangDownCm};
                    LedgeTarget candidate;
                    const auto status=evaluate(*desc,profile,{a.x,a.z},hang,maxEdgeVisits,out.edgeVisits,candidate);
                    if(status==LedgeStatus::NoTarget)continue;
                    if(status!=LedgeStatus::Ready||out.targets.size()==maxCandidates)
                        return deny(status==LedgeStatus::Ready?LedgeStatus::Incomplete:status);
                    if(out.edgeVisits>=maxEdgeVisits)return deny(LedgeStatus::Incomplete);
                    const Vec2 gap{a.x+profile.outwardSide*55.,a.z-75.};
                    const CapsuleProfile gapCapsule{view_.profile,35.,88.,profile.capsule.contactToleranceCm};
                    const auto clear=sweepCapsulePath(view_,gapCapsule,{{gap,0},{gap,0}},*field_,1,maxEdgeVisits-out.edgeVisits);
                    out.edgeVisits+=clear.work.edgeVisits;
                    if(clear.evidence.status==Availability::Removed)continue;
                    if(clear.evidence.status!=Availability::Valid)
                        return deny(out.edgeVisits>=maxEdgeVisits?LedgeStatus::Incomplete:LedgeStatus::Unavailable);
                    const double dx=a.x-center.x,dz=a.z-center.z;
                    candidate.distanceSquared=dx*dx+dz*dz;out.targets.push_back(std::move(candidate));
                }
            }
        }
        // Original Back Hop Check chooses the closest valid ledge.
        std::sort(out.targets.begin(),out.targets.end(),[](const auto& a,const auto& b){
            if(a.distanceSquared!=b.distanceSquared)return a.distanceSquared<b.distanceSquared;
            if(featureKey(a.ref)!=featureKey(b.ref))return featureKey(a.ref)<featureKey(b.ref);
            return a.descriptor.parameter<b.descriptor.parameter;
        });
        out.status=out.targets.empty()?LedgeStatus::NoTarget:LedgeStatus::Ready;return out;
    }
    // Ground Lower Drop query-only. The ordinary ledges() requires a
    // straight capsule path, which correctly intersects the top corner for
    // this action. Here prove exact target/terminal geometry only; caller
    // must independently witness the complete authored constrained path.
    LedgeQuery lowerDropLedges(const LedgeProfile& profile,Vec2 center,double reach,
             size_t maxVisited=512,size_t maxCandidates=32,size_t maxEdgeVisits=65536,int climbStyle=-1)const{
        LedgeQuery out;
        if(climbStyle< -1||climbStyle>1||!profile.valid()||profile.query.revision!=view_.profile||!center.finite()||
           !profile.outwardSide||!std::isfinite(reach)||reach<75.||reach>300.||
           !maxVisited||maxVisited>512||!maxCandidates||maxCandidates>128||
           !maxEdgeVisits||maxEdgeVisits>65536)return out;
        const int side=profile.outwardSide;
        const double end=center.x+side*reach,z=center.z-90.,radius=35.;
        const Bounds2 envelope{{std::min(center.x,end)-radius,z-radius},{std::max(center.x,end)+radius,z+radius}};
        if(field_->coverage(envelope,view_)!=Availability::Valid){out.status=LedgeStatus::Unavailable;return out;}
        const Vec2 probe{(center.x+end)*.5,z};
        auto p=profile;p.query.reachCm=std::hypot(reach*.5+radius,radius);
        auto deny=[&](LedgeStatus s){out.targets.clear();out.status=s;return out;};
        for(size_t i=0;i<owners_.size();++i){
            const auto& o=owners_[i];const auto c=bound_->finalRoot->derived(o.key);
            if(!c)return deny(LedgeStatus::Unavailable);
            for(size_t k=0;k<c->runs.size();++k){
                if(out.visited==maxVisited)return deny(LedgeStatus::Incomplete);
                ++out.visited;
                for(uint64_t u:{uint64_t{0},ParameterOne}){
                    if(outward(c->runs[k],u)!=side)continue;
                    Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),bound_->id.content.job,decodeParameter(u)};
                    auto desc=describe(r);if(!desc)return deny(LedgeStatus::Unavailable);
                    auto ev=resolve(*desc);if(ev.status!=Availability::Valid)return deny(LedgeStatus::Unavailable);
                    const auto& a=ev.anchor;
                    if(side*(a.x-center.x)<=0.||a.z>=center.z)continue;
                    const double dx=a.x-std::clamp(a.x,std::min(center.x,end),std::max(center.x,end));
                    if(std::hypot(dx,a.z-z)>radius)continue;
                    // Classify before evaluating the style-specific authored hang offset.
                    // Unknown terrain is not evidence for a Free hang.
                    if(climbStyle>=0){
                        const auto interior=field_->interior({a.x-side,a.z-p.capsule.halfHeightCm},view_);
                        if(interior==Interior::Unknown)return deny(LedgeStatus::Unavailable);
                        if(int(interior==Interior::Air)!=climbStyle)continue;
                    }
                    const Vec2 hang{a.x+side*p.hangOutwardCm,a.z-p.hangDownCm};
                    LedgeTarget candidate;
                    const auto status=evaluate(*desc,p,probe,hang,maxEdgeVisits,out.edgeVisits,candidate);
                    if(status==LedgeStatus::NoTarget)continue;
                    if(status!=LedgeStatus::Ready||out.targets.size()==maxCandidates)
                        return deny(status==LedgeStatus::Ready?LedgeStatus::Incomplete:status);
                    // Original Get Is Valid Climb Gap: full upright capsule
                    // at the outward offset, not the trace radius alone.
                    if(out.edgeVisits>=maxEdgeVisits)return deny(LedgeStatus::Incomplete);
                    const Vec2 gap{a.x+side*55.,a.z-75.};
                    const CapsuleProfile gapCapsule{view_.profile,35.,88.,p.capsule.contactToleranceCm};
                    const auto clear=sweepCapsulePath(view_,gapCapsule,{{gap,0},{gap,0}},*field_,1,maxEdgeVisits-out.edgeVisits);
                    out.edgeVisits+=clear.work.edgeVisits;
                    if(clear.evidence.status==Availability::Removed)continue;
                    if(clear.evidence.status!=Availability::Valid)return deny(out.edgeVisits>=maxEdgeVisits?LedgeStatus::Incomplete:LedgeStatus::Unavailable);
                    const double x=a.x-center.x,y=a.z-center.z;
                    candidate.distanceSquared=x*x+y*y;out.targets.push_back(std::move(candidate));
                }
            }
        }
        std::sort(out.targets.begin(),out.targets.end(),[](const auto& a,const auto& b){
            if(a.distanceSquared!=b.distanceSquared)return a.distanceSquared<b.distanceSquared;
            if(featureKey(a.ref)!=featureKey(b.ref))return featureKey(a.ref)<featureKey(b.ref);
            return a.descriptor.parameter<b.descriptor.parameter;
        });
        out.status=out.targets.empty()?LedgeStatus::NoTarget:LedgeStatus::Ready;return out;
    }
    // K40-C: exact integer endpoint identity plus bounded material and
    // capsule witness. Only existing attached static Front grip actions;
    // no nearest-feature fallback, arbitrary interior parameter, landing,
    // moving body, origin rebase, or multi-role transfer is authorized.
    std::optional<StaticGripContinuation> proveStaticGrip(
            const BoundFieldTraversal& next,const ActionState& action,
            const LedgeProfile& profile,Vec2 center,
            size_t maxRuns=512,size_t maxCells=4096,size_t maxEdges=65536)const{
        const auto& t=action.ticket;const auto& p=t.plan;const auto& d=action.definition;
        const auto role=bit(Role::Front);
        if(!profile.valid()||!center.finite()||!maxRuns||maxRuns>512||!maxCells||maxCells>4096||
           !maxEdges||maxEdges>65536||!t.active||action.suspended||t.phase!=Phase::Attached||
           t.held!=role||p.required[unsigned(t.phase)]!=role||p.grips[unsigned(t.phase)]!=role||
           !p.valid()||!d.valid()||d.modes[unsigned(t.phase)]!=DriveMode::Grip||
           d.supportRoles[unsigned(t.phase)]!=Role::Front||
           p.scope!=view_.scope||p.scope!=next.view_.scope||p.profile!=view_.profile||
           p.profile!=d.profile||p.profile!=next.view_.profile||p.profile!=profile.query.revision||
           t.lastTick!=view_.tick||!matchingClip(d,p,action.clip,view_)||
           view_.tick==UINT64_MAX||next.view_.tick!=view_.tick+1||next.view_.tick>=p.expiresTick||
           next.bound_->id.completedDomainTick!=view_.tick||next.bound_->id.activationTick!=next.view_.tick||
           next.bound_->source->base!=bound_->finalRoot||
           next.bound_->id.content.baseTx!=bound_->id.content.nextTx||
           next.bound_->id.content.origin!=bound_->id.content.origin||
           next.bound_->id.content.request.fieldEpoch!=bound_->id.content.request.fieldEpoch||
           &next.bound_->finalRoot->registry()!=&bound_->finalRoot->registry())return {};
        for(unsigned i=1;i<RoleCount;++i)if(p.targets[i].valid())return {};
        auto old=describe(p.targets[0]);if(!old)return {};
        const auto oldSide=outward(old->run,old->parameter);
        if(!oldSide||(profile.outwardSide&&profile.outwardSide!=oldSide))return {};
        const auto grip=d.gripOffsets[unsigned(t.phase)];
        if(grip.x!=oldSide*profile.hangOutwardCm||grip.z!=-profile.hangDownCm)return {};
        const auto& cfg=bound_->finalRoot->config();
        const auto& newCfg=next.bound_->finalRoot->config();
        if(cfg.side!=newCfg.side||cfg.cellCmNumerator!=newCfg.cellCmNumerator||
           cfg.cellCmDenominator!=newCfg.cellCmDenominator)return {};
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        // Conservative footprint at least the actual capsule radius. No
        // new tunable material/hand tolerance. Compare exact material IDs
        // in every covered cell, including the vertical corner and air.
        const double extent=std::max(profile.capsule.radiusCm,profile.query.gripMarginCm);
        if(!std::isfinite(extent)||extent<=0||extent/cell>32)return {};
        const int n=int(std::ceil(extent/cell));
        auto at=old->parameter==0?old->run.a:old->run.b;
        const auto basePoint=[&](field::Key k,field::Point point)->std::optional<std::pair<int64_t,int64_t>>{
            const auto o=bound_->id.content.origin;
            const auto x=field::relativeAxis(k.x,o.chunk.x,0,cfg.side,o.radius);
            const auto z=field::relativeAxis(k.z,o.chunk.z,0,cfg.side,o.radius);
            if(!x||!z)return {};
            return std::pair<int64_t,int64_t>{*x+point.x,*z+point.z};
        };
        auto point=basePoint(old->feature.owner,at);if(!point)return {};
        size_t reads=0;
        for(int z=-n;z<n;++z)for(int x=-n;x<n;++x){
            if(++reads>maxCells)return {};
            auto a=field::offset(field::Address{old->feature.owner,0,0},at.x+x,at.z+z,cfg.side);
            if(!a)return {};
            const auto read=[&](const j1::Root& root)->std::optional<field::MaterialId>{
                auto i=root->chunks().find(a->chunk);
                if(i==root->chunks().end()||!i->second||!root->derivedReady(a->chunk))return {};
                auto m=i->second->at(a->x,a->z);
                return root->registry().find(m)?std::optional<field::MaterialId>(m):std::nullopt;
            };
            auto x0=read(bound_->finalRoot),x1=read(next.bound_->finalRoot);
            if(!x0||!x1||*x0!=*x1)return {};
        }
        // Full inventory, exact endpoint and orientation; ambiguity fails
        // closed even if two candidates look identical in floating point.
        std::optional<TerrainTargetDescriptor> found;size_t visits=0;
        for(size_t i=0;i<next.owners_.size();++i){
            const auto& o=next.owners_[i];const auto c=next.bound_->finalRoot->derived(o.key);
            if(!c)return {};
            for(size_t k=0;k<c->runs.size();++k){
                if(++visits>maxRuns)return {};
                const auto& r=c->runs[k];
                for(uint64_t u:{uint64_t{0},ParameterOne}){
                    if(outward(r,u)!=oldSide)continue;
                    const auto q=basePoint(o.key,u==0?r.a:r.b);
                    if(!q||*q!=*point)continue;
                    if(found)return {};
                    const Ref ref{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),
                        next.bound_->id.content.job,decodeParameter(u)};
                    found=next.describe(ref);if(!found)return {};
                }
            }
        }
        if(!found)return {};
        auto oldRef=localRef(*old);auto newRef=next.localRef(*found);
        if(!oldRef||!newRef||oldRef->bundle==newRef->bundle)return {};
        const auto before=resolve(*old),after=next.resolve(*found);
        if(before.status!=Availability::Valid||after.status!=Availability::Valid||
           before.anchor.x!=after.anchor.x||before.anchor.z!=after.anchor.z||
           before.anchor.nx!=after.anchor.nx||before.anchor.nz!=after.anchor.nz)return {};
        // Both views must admit the same conservative grip interval and
        // actual capsule sweep. A cut at the far end of a run may be valid;
        // losing the required local length or clearance is not.
        auto required=profile;required.query.gripMarginCm=extent;
        const Vec2 hand{before.anchor.x,before.anchor.z};
        auto q0=validateLedge(*old,required,hand,center,maxEdges);
        if(q0.status!=LedgeStatus::Ready||q0.edgeVisits>=maxEdges)return {};
        auto q1=next.validateLedge(*found,required,hand,center,maxEdges-q0.edgeVisits);
        if(q1.status!=LedgeStatus::Ready||q1.targets.size()!=1)return {};
        return StaticGripContinuation{p.scope,p.sequence,p.profile,next.view_.tick,*old,*found,*oldRef,*newRef,
            after.anchor,visits,reads,q0.edgeVisits+q1.edgeVisits};
    }
    LedgeQuery validateLedge(const TerrainTargetDescriptor& desc,const LedgeProfile& p,Vec2 hand,Vec2 center,
                             size_t maxEdgeVisits=65536)const{
        LedgeQuery out;
        if(!p.valid()||p.query.revision!=view_.profile||!hand.finite()||!center.finite()||
           !maxEdgeVisits||maxEdgeVisits>65536)return out;
        LedgeTarget candidate;
        out.status=evaluate(desc,p,hand,center,maxEdgeVisits,out.edgeVisits,candidate);
        if(out.status==LedgeStatus::Ready)out.targets.push_back(std::move(candidate));
        return out;
    }
};
}
