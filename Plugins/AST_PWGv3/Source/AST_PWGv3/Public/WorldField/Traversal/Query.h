#pragma once
#include "Integration/GP020GP030J1.h"

// DEC-017 F2/F3 portable query-only slice. No movement, actors, cache, or publication.
namespace pwg::field::traversal {
using Root=j1::Root;
using Origin=j1::Origin;
enum class Ability { StandingSupport, Vault, Mantle, Hang, Unknown };
enum class Mode { Grounded, InAction, Unknown };
enum class ProfileSource { Unknown, J2PilotStandingCapsule };
struct Profile {
    ProfileSource source=ProfileSource::Unknown;
    uint32_t radiusCm=0,halfHeightCm=0;
    uint64_t revision=0; // owned by AST, changes on stance/profile changes
    bool operator==(const Profile&)const=default;
    bool supported()const {
        // Only the measured J2 standing capsule; NOT measured traversal reach.
        return source==ProfileSource::J2PilotStandingCapsule &&
            radiusCm==30 && halfHeightCm==86 && revision!=0;
    }
};
struct Context {
    uint64_t fieldEpoch=0,domainEpoch=0,tick=0,job=0;
    Origin origin{};
    Profile profile{};
    Mode mode=Mode::Unknown;
    int directionX=0; // +1 increasing X, -1 decreasing X; ordering only
};
struct Area {
    int64_t minX2=0,maxX2=0,minZ2=0,maxZ2=0; // origin-relative HALF cells, inclusive
    bool contains(int64_t x,int64_t z)const {
        return minX2<=x&&x<=maxX2&&minZ2<=z&&z<=maxZ2;
    }
};
struct Request {
    Context context;
    Ability ability=Ability::Unknown;
    Area area;
    std::vector<Key> owners; // bounded, explicit active query region
    uint64_t expiresAt=0; // inclusive domain tick, start only
};
// Isolated fixture ceilings, not production capability limits.
struct Budget {
    size_t owners=8,runs=4096,probes=8192,cellReads=65536,candidates=256;
    uint64_t lifetime=30;
    bool valid()const {
        return owners>0&&owners<=16&&runs>0&&runs<=65536&&probes>0&&probes<=65536&&
            cellReads>0&&cellReads<=1048576&&candidates>0&&candidates<=1024&&lifetime<=120;
    }
};
enum class Status { GeometryOnly, Invalid, Unsupported, MissingHalo, BudgetExceeded,
                    StaleContext, Expired, LostHandle, OwnerRejected, GatePending };
enum class GateDecision { Ready, Pending, Rejected };
struct Work {size_t owners=0,runs=0,probes=0,cellReads=0;};
struct Candidate {
    FeatureRef feature;       // existing runtime-only retained contour identity
    j1::FeatureKey key;       // existing J1 full dependency identity, NOT a new wire schema
    int64_t x2=0,z2=0;         // local support point
    static constexpr int normalX=0,normalZ=1;
    // Static conservative standing AABB at this point was clear; full footprint supported.
    // No approach/exit sweep, montage, reach or action admission is asserted.
};
class Batch {
    friend struct QueryBuilder;
    Root root_;
    Context context_;
    uint64_t expires_=0;
    std::vector<Candidate> candidates_;
    Batch()=default;
public:
    const Root& root()const{return root_;}
    const Context& context()const{return context_;}
    uint64_t expiresAt()const{return expires_;}
    const std::vector<Candidate>& candidates()const{return candidates_;}
};
struct Result {
    Status status=Status::Invalid;
    std::optional<Batch> batch;
    Work work;
};
inline bool sameConfig(const Snapshot& a,const Snapshot& b){
    const auto& x=a.config();const auto& y=b.config();
    return x.world==y.world&&x.schema==y.schema&&x.generatorVersion==y.generatorVersion&&
        x.generatorHash==y.generatorHash&&x.seed==y.seed&&x.side==y.side&&
        x.cellCmNumerator==y.cellCmNumerator&&x.cellCmDenominator==y.cellCmDenominator&&
        a.registry().hash()==b.registry().hash();
}
inline bool contextValid(const Root& root,const Context& c){
    return root&&root->config().valid()&&c.fieldEpoch&&c.domainEpoch&&c.job&&
        c.origin.revision&&c.origin.radius>=0&&root->tick()<=c.tick&&c.profile.supported();
}
inline bool haloValid(const Root& root,const Contour& contour,uint64_t epoch){
    if(contour.owner.epoch!=epoch)return false;
    for(const auto& stamp:contour.dependencies){
        const auto i=root->chunks().find(stamp.key);
        if(i==root->chunks().end()||!(i->second->stamp()==stamp)||stamp.epoch!=epoch)return false;
    }
    return true;
}
inline bool sameRun(const Run& a,const Run& b){
    return a.a==b.a&&a.b==b.b&&a.ghostBefore==b.ghostBefore&&
        a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
inline int64_t floorHalf(int64_t v){return v/2-(v<0&&v%2!=0);}
inline int64_t ceilHalf(int64_t v){return v/2+(v>0&&v%2!=0);}
inline int64_t ceilDivPositive(int64_t n,int64_t d){return n/d+(n%d!=0);}

struct QueryBuilder {
    enum class Cell { Air,Solid,Unknown,Limit };
    static Result run(const Root& root,const Request& q,const Budget& limit={}){
        Work work;
        auto fail=[&](Status s){return Result{s,{},work};};
        if(q.ability!=Ability::StandingSupport||q.context.mode!=Mode::Grounded||
           !q.context.profile.supported())return fail(Status::Unsupported);
        if(!contextValid(root,q.context)||!limit.valid()||
           (q.context.directionX!=1&&q.context.directionX!=-1)||q.area.minX2>q.area.maxX2||
           q.area.minZ2>q.area.maxZ2||q.owners.empty()||q.expiresAt<q.context.tick)
            return fail(Status::Invalid);
        if(q.expiresAt-q.context.tick>limit.lifetime||q.owners.size()>limit.owners)
            return fail(Status::BudgetExceeded);
        const auto& cfg=root->config();
        const int64_t n=cfg.side;
        const int64_t originExtent=int64_t(q.context.origin.radius)*n;
        // Exact conservative half-cell inflation, including rational cell scale.
        // Products fit int64 for the explicitly supported measured dimensions.
        const int64_t r2=ceilDivPositive(int64_t(q.context.profile.radiusCm)*2*cfg.cellCmDenominator,
                                         cfg.cellCmNumerator);
        const int64_t h2=ceilDivPositive(int64_t(q.context.profile.halfHeightCm)*4*cfg.cellCmDenominator,
                                         cfg.cellCmNumerator);
        auto owners=q.owners;
        std::sort(owners.begin(),owners.end());
        if(std::adjacent_find(owners.begin(),owners.end())!=owners.end())return fail(Status::Invalid);
        Batch batch;
        batch.root_=root;batch.context_=q.context;batch.expires_=q.expiresAt;
        for(Key owner:owners){
            ++work.owners;
            auto contour=root->derived(owner);
            if(!contour||!haloValid(root,*contour,q.context.fieldEpoch))
                return fail(Status::MissingHalo);
            auto bx=relativeAxis(owner.x,q.context.origin.chunk.x,0,cfg.side,q.context.origin.radius);
            auto bz=relativeAxis(owner.z,q.context.origin.chunk.z,0,cfg.side,q.context.origin.radius);
            if(!bx||!bz)return fail(Status::StaleContext);
            if(contour->runs.size()>limit.runs-work.runs)return fail(Status::BudgetExceeded);
            work.runs+=contour->runs.size();
            auto cell=[&](int64_t x,int64_t z)->Cell {
                if(work.cellReads>=limit.cellReads)return Cell::Limit;
                ++work.cellReads;
                // All support and clearance depend ONLY on the handle's own 3x3 halo.
                // A larger footprint needs a future explicitly versioned multi-owner query.
                const int64_t dx=x-*bx,dz=z-*bz;
                if(dx< -n||dx>=2*n||dz< -n||dz>=2*n)return Cell::Unknown;
                auto a=offset(Address{owner,0,0},int32_t(dx),int32_t(dz),cfg.side);
                if(!a)return Cell::Unknown;
                auto i=root->chunks().find(a->chunk);
                if(i==root->chunks().end()||i->second->stamp().epoch!=q.context.fieldEpoch)
                    return Cell::Unknown;
                auto m=root->registry().find(i->second->at(a->x,a->z));
                return !m?Cell::Unknown:(m->solid?Cell::Solid:Cell::Air);
            };
            for(size_t i=0;i<contour->runs.size();++i){
                const auto& run=contour->runs[i];
                // Solid LEFT; W-directed horizontal edge has empty space above.
                // Other sides and diagonal contacts cannot be treated as support.
                if(run.direction!=2)continue;
                if(run.a.z!=run.b.z||run.a.x<=run.b.x)return fail(Status::Invalid);
                const int64_t z=*bz+run.a.z;
                for(int64_t x=*bx+run.b.x;x<*bx+run.a.x;++x){
                    if(work.probes>=limit.probes)return fail(Status::BudgetExceeded);
                    ++work.probes;
                    const int64_t x2=2*x+1,z2=2*z;
                    if(!q.area.contains(x2,z2))continue;
                    const int64_t left=floorHalf(x2-r2),right=ceilHalf(x2+r2);
                    const int64_t top=ceilHalf(z2+h2);
                    // Bound before looping (also checks very small cell size).
                    if(left-*bx< -n||right-*bx>2*n||z-1-*bz< -n||top-*bz>2*n)
                        return fail(Status::MissingHalo);
                    if(left< -originExtent||right>originExtent+n||z-1< -originExtent||top>originExtent+n)
                        return fail(Status::StaleContext);
                    bool clear=true;
                    for(int64_t cx=left;cx<right&&clear;++cx){
                        auto s=cell(cx,z-1);
                        if(s==Cell::Limit)return fail(Status::BudgetExceeded);
                        if(s==Cell::Unknown)return fail(Status::MissingHalo);
                        if(s!=Cell::Solid){clear=false;break;}
                        for(int64_t cz=z;cz<top;++cz){
                            s=cell(cx,cz);
                            if(s==Cell::Limit)return fail(Status::BudgetExceeded);
                            if(s==Cell::Unknown)return fail(Status::MissingHalo);
                            if(s!=Cell::Air){clear=false;break;}
                        }
                    }
                    if(!clear)continue;
                    if(batch.candidates_.size()>=limit.candidates)return fail(Status::BudgetExceeded);
                    Candidate c;
                    c.feature=root->feature(owner,i);
                    c.key={q.context.fieldEpoch,owner,contour->dependencies,run.a,run.direction,
                           q.context.origin.revision};
                    c.x2=x2;c.z2=z2;
                    if(!root->resolve(c.feature))return fail(Status::LostHandle);
                    batch.candidates_.push_back(std::move(c));
                }
            }
        }
        // Bounded complete ordered result, no silently truncated list.
        std::sort(batch.candidates_.begin(),batch.candidates_.end(),[&](const Candidate& a,const Candidate& b){
            if(a.x2!=b.x2)return q.context.directionX>0?a.x2<b.x2:a.x2>b.x2;
            if(a.z2!=b.z2)return a.z2<b.z2;
            return a.key.owner<b.key.owner;
        });
        return {Status::GeometryOnly,std::move(batch),work};
    }
};
inline Result query(const Root& root,const Request& request,const Budget& budget={}){
    return QueryBuilder::run(root,request,budget);
}
inline bool matchingContext(const Batch& batch,const Root& current,const Context& c){
    const auto& old=batch.context();
    return contextValid(current,c)&&batch.root()&&sameConfig(*batch.root(),*current)&&
        old.fieldEpoch==c.fieldEpoch&&old.domainEpoch==c.domainEpoch&&old.origin==c.origin&&
        old.profile==c.profile&&old.tick<=c.tick&&batch.root()->tick()<=current->tick()&&
        batch.root()->transaction()<=current->transaction();
}
// For an already independently admitted AST action only. Does not grant admission.
// No nearest-edge fallback: exact old contour + J1 halo remain valid or signal loss.
inline Status validateDependency(const Batch& batch,size_t index,const Root& current,const Context& c){
    if(!matchingContext(batch,current,c))return Status::StaleContext;
    if(index>=batch.candidates().size())return Status::Invalid;
    const auto& candidate=batch.candidates()[index];
    auto contour=current->derived(candidate.key.owner);
    if(!contour||contour->dependencies!=candidate.key.halo||
       !haloValid(current,*contour,c.fieldEpoch))return Status::LostHandle;
    const auto* r=current->resolve(candidate.feature);
    if(!r||!(r->a==candidate.key.start)||r->direction!=candidate.key.direction||
       candidate.key.fieldEpoch!=c.fieldEpoch||candidate.key.originRevision!=c.origin.revision)
        return Status::LostHandle;
    return Status::GeometryOnly;
}
inline Status validateInActionGeometry(const Batch& batch,size_t index,const Root& current,const Context& c){
    if(c.mode!=Mode::InAction)return Status::StaleContext;
    return validateDependency(batch,index,current,c);
}
inline Status validateStartGeometry(const Batch& batch,size_t index,const Root& current,const Context& c){
    if(batch.root()!=current||batch.context().job!=c.job||c.mode!=Mode::Grounded||
       batch.context().directionX!=c.directionX)return Status::StaleContext;
    if(c.tick>batch.expiresAt())return Status::Expired;
    return validateDependency(batch,index,current,c);
}
// Diagnostic field-owner check, NOT sufficient for real gameplay: does not
// attest the physics/render/NP gate. Native D8 must use validateGameplay below.
inline Status validateFieldOwner(const Batch& batch,size_t index,const Root& current,const Context& c,
                           const j1::IFieldOwner& owner,bool starting){
    const auto result=starting?validateStartGeometry(batch,index,current,c):
        validateInActionGeometry(batch,index,current,c);
    if(result!=Status::GeometryOnly)return result;
    Run resolved;
    const auto& candidate=batch.candidates()[index];
    const auto* expected=current->resolve(candidate.feature);
    if(!expected||!owner.resolveFeature(current,candidate.key,resolved)||!sameRun(*expected,resolved))
        return Status::OwnerRejected;
    return Status::GeometryOnly;
}
// The integrator binds the EXISTING gameplay gate to the exact current bundle.
// Callback receives the exact root, existing J1 key and full descriptor.
// Host: JointRuntime::support(key, current ActiveBundle); client: verified
// local field/geometry closure and existing replica interactive/NP gate.
// No owner pointer is exposed. Pending publication/presentation is not loss:
// do not advance or admit the action while gated. An invalidated dependency
// takes precedence over pending (affected handles are lost at cutover).
// GeometryOnly is still NOT actual AST action admission.
template<class GameplayGate>
Status validateGameplay(const Batch& batch,size_t index,const Root& current,const Context& c,
                        bool starting,GameplayGate&& gate){
    const auto result=starting?validateStartGeometry(batch,index,current,c):
        validateInActionGeometry(batch,index,current,c);
    if(result!=Status::GeometryOnly)return result;
    const auto& candidate=batch.candidates()[index];
    const auto* expected=current->resolve(candidate.feature);
    if(!expected)return Status::LostHandle;
    const auto decision=gate(current,candidate.key,*expected);
    if(decision==GateDecision::Ready)return Status::GeometryOnly;
    if(decision==GateDecision::Pending)return Status::GatePending;
    return Status::OwnerRejected;
}
} // namespace pwg::field::traversal
