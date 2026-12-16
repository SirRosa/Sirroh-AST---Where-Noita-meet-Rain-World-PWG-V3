// J1 portable composition, one native solver + A-owned canonical CAS.
// No UObject, extra FieldStore, extra clock, network transport or GPU proof.
#pragma once
#include "TerrainBoundary32.h"
#include "JointViewportWitness32.h"
#include "Integration/GP020GP030J1.h"
#include "WorldField/ActiveSetA.h"
#include "WorldField/Persistence/F5CommitContract.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "../GP020Wire/TopologyWire32.h"
#include "Traversal/BoundFieldTraversal.h"
#include "J3TraversalDependency32.h"

namespace d32::terrain::j3 { template<class ReplicaOwner,class ReplicaRenderer,class VerifiedLease> class ReplicaDomain; }
namespace pwg::j1 {
class CoordinatorAccess final {
    friend class d32::terrain::JointBoundary;
    template<class,class,class> friend class d32::terrain::j3::ReplicaDomain;
    static CommitPermit permit(ActivationId id,Root old,uint64_t serial){return CommitPermit(std::move(id),std::move(old),serial);}
    static ReadySet ready(BoundLease b,RenderReceipt r,PhysicsReceipt p,TraversalReceipt t){
        return ReadySet(std::move(b),std::move(r),std::move(p),std::move(t));
    }
    static void close(CommitPermit& p)noexcept{p.live_=false;}
    static CheckpointPermit checkpoint(BoundLease b,Root old,CheckpointStamp stamp,uint64_t serial){
        return CheckpointPermit(std::move(b),std::move(old),stamp,serial);
    }
    static void close(CheckpointPermit& p)noexcept{p.live_=false;}
};
}
namespace d32::terrain {
namespace j=pwg::j1;
struct FeatureBinding {j::FeatureKey feature;field::Run descriptor;Key key;};
struct ActiveBundle {
    j::BoundLease bound;
    j::RenderReceipt render;
    std::vector<FeatureBinding> features;
    std::vector<Key> keys;
    std::optional<j::CheckpointStamp> checkpoint; // historical bound remains untouched
};
// Scoped policy supplied by the existing trusted owner/catalogue. Empty
// until the paired transport is ready. This is not a request from a peer.
using StaticGripProfile=std::function<std::optional<tr::LedgeProfile>(Key,const tr::ActionState&)>;
struct StaticGripCutover {Key pawn;tr::StaticGripContinuation proof;};
using NativeGripProof=j3::traversalwire::NativeGripCutoverProof;
using NativeGripPolicy=std::function<std::optional<NativeGripProof>(Key,const tr::ActionState&,const j::BoundLease&)>;
struct JointStep {j::Code code=j::Code::NotReady;bool stepped=false,committed=false,interactive=false;
    std::vector<StaticGripCutover> grips{};std::vector<NativeGripProof> nativeGrips{};};
class JointRuntime;
class JointBoundary final {
    friend class JointRuntime;
    std::optional<viewport::Receipt> viewportReceipt_;
    uint64_t viewportSerial_=0;
    Coordinator& clock;Session& session;World& w;
    j::IFieldOwner& fieldOwner;j::IRenderOwner& renderOwner;
    j::Root initial;
    std::shared_ptr<const ActiveBundle> active_;
    // Bounded proof identities only. No extra clock, drive or field owner.
    std::array<std::optional<StaticGripCutover>,2> retainedGrips_{};
    std::array<std::optional<NativeGripProof>,2> retainedNativeGrips_{};

    j::FixtureLimits limits;
    const field::a2::ActiveSet activeSet;
    field::a2::f5::ICommitGate* durability=nullptr;
    uint64_t serial=0;
    j::BoundLease reserved_;
    // Immutable fresh-clock map retained separately from historical field IDs.
    // Dormant startup still blocks all steps until the native barrier exists.
    std::optional<pwg::gp050::fresh::CheckpointPin> checkpointMap_;
    bool checkpointPairPending_=false; // native steps only, no gameplay
    // Owner-thread transition at the exact reserved native callback. Keep
    // the archived lease and collider keys; no CAS, WAL append or new world.
    bool releaseCheckpointNeutral(const pwg::gp050::fresh::CheckpointPin& pin,const j::BoundLease& expected,int64_t native){
        if(!healthy()||!checkpointMap_||!active_||!active_->checkpoint||checkpointPairPending_||
           !durability||!durability->readyForAdmission()||!durability->recoveredHead(expected)||
           !expected||expected!=active_->bound||displayedBundle()!=active_||
           pin.archivedRoot!=expected->finalRoot||pin.archivedActivation!=expected->id||
           pin.archivedReceipt!=checkpointMap_->archivedReceipt||
           pin.liveMap.domain()!=checkpointMap_->liveMap.domain()||
           pin.liveMap.domainBase()!=checkpointMap_->liveMap.domainBase()||
           native!=checkpointMap_->liveMap.nativeBase()||pin.liveMap.nativeBase()!=native||
           native!=clock.nextNative()||clock.tick()||w.frame||w.epoch!=pin.liveMap.domain().epoch||
           !ready()||clock.structuralOccupied()||clock.admissionPending()||!clock.departures.empty()||!clock.inbox.empty()||
           session.members().size()!=2||w.records.size()!=active_->keys.size()+2)return false;
        for(auto key:session.members())if(!w.bindingValid(key)||!w.find(key)||
            !b2Shape_IsValid(w.find(key)->shape)||b2Shape_GetType(w.find(key)->shape)!=b2_capsuleShape)return false;
        for(auto key:active_->keys)if(key.epoch!=w.epoch||!w.bindingValid(key))return false;
        for(const auto& intent:w.intents)if(intent.action||intent.traversal||intent.active)return false;
        try{
            auto next=std::make_shared<ActiveBundle>(*active_);
            next->checkpoint.reset();std::shared_ptr<const ActiveBundle> publish=std::move(next);
            checkpointPairPending_=true;active_.swap(publish);return true;
        }catch(...){return false;}
    }
    std::optional<uint64_t> completedFieldTick()const noexcept{
        return checkpointMap_?checkpointMap_->liveMap.localCompleted(checkpointMap_->liveMap.domain(),w.frame,clock.nextNative()):
            std::optional<uint64_t>(w.frame);
    }
    std::optional<j::ActivationId> activationFor(const j::ContentId& c,uint64_t lead)const noexcept{
        if(checkpointMap_)return checkpointMap_->liveMap.reserve(checkpointMap_->liveMap.domain(),c,w.frame,clock.nextNative(),lead);
        if(w.frame>=UINT64_MAX-lead-1||clock.nextNative()<0||
           lead>uint64_t(INT32_MAX)||uint64_t(clock.nextNative())>uint64_t(INT32_MAX)-lead)return {};
        return j::ActivationId{c,w.frame+lead,w.frame+lead+1,clock.nextNative()+int64_t(lead)};
    }
    bool hasReservation()const noexcept{return bool(reserved_);}
    bool reservationPrepared()const noexcept{return reserved_&&durability&&durability->prepared(reserved_);}
    bool reserveDurable(const j::ContentLease& c,const std::optional<j::ActivationId>& replay){
        if(!durability||!durability->deferred()||closed||staging||!c)return false;
        if(reserved_)return reserved_->source==c;
        if(!ready()||clock.structuralOccupied()||clock.admissionPending()||!clock.departures.empty()||c->base!=oldRoot())return false;
        std::vector<Planned> planned;std::vector<Key> retired;
        if(!plan(c,planned,retired))return false;
        const auto lead=active_?durability->leadTicks():0;
        auto mapped=activationFor(c->id,lead);if(!mapped)return false;
        j::ActivationId id=*mapped;
        if(replay){
            if(checkpointMap_)return false; // no old replay in a fresh domain
            if(replay->content!=c->id||replay->completedDomainTick<w.frame||
               replay->completedDomainTick-w.frame>uint64_t(INT32_MAX)-uint64_t(clock.nextNative())||
               replay->nativeOutputFrame!=clock.nextNative()+int64_t(replay->completedDomainTick-w.frame))return false;
            id=*replay;
        }
        // Reservation is not a second authority: a single prospective permit is
        // closed before the fixed-step permit is minted with same serial/id.
        // bind retains the exact prepared pointer for that serial.
        auto permit=j::CoordinatorAccess::permit(id,oldRoot(),++serial);
        auto result=fieldOwner.bind(permit,c);
        j::CoordinatorAccess::close(permit);
        if(result.code!=j::Code::Ok||!result.lease||result.lease->id!=id||
           !result.lease->finalRoot||result.lease->source!=c)return false;
        reserved_=result.lease;
        if(!durability->schedule(reserved_)){durability->abandoned();return false;}
        return true;
    }
    bool closed=false,staging=false;
    // Private capability: only the current JointRuntime may construct this
    // exact mount-loss transaction; never a client-provided set of keys.
    struct AnchorLoss {
        const JointRuntime* owner;
        j::FeatureKey feature;
        Key terrainKey;
        XZ surface;
        topology::Group group;
    };
    static bool mountAir(const j::Root& root,XZ surface,j::Origin origin){
        if(!root||!topology::bounded(surface))return false;
        const auto& cfg=root->config();
        for(float offset:{-.01f,.01f}){
            auto address=field::a2::addressFromLocalCm(cfg,origin,surface.x+offset,surface.z+.01f);
            if(!address)return false;
            auto it=root->chunks().find(address->chunk);
            if(it==root->chunks().end()||!root->derivedReady(it->first)||it->second->at(address->x,address->z)!=0)return false;
        }
        return true;
    }
    bool exactAnchorLoss(const AnchorLoss& loss,const j::ContentLease& c,const std::vector<Key>& retired)const{
        if(!active_||!c||c->id.baseTx!=1||c->id.nextTx!=2||c->id.geometryRevision!=2||
           !clock.attachedOccupied()||clock.attachedPending()||clock.admissionPending()||
           !session.rigOccupation_||session.rigOccupation_->attachedOwner!=loss.owner||
           session.rigOccupation_->sequence!=loss.group.id||
           session.rigOccupation_->links!=loss.group.bodies||session.rigOccupation_->joints!=loss.group.joints||
           !topology::detachedHybrid(loss.group)||
           std::count(retired.begin(),retired.end(),loss.terrainKey)!=1||
           std::count(c->invalidated.begin(),c->invalidated.end(),loss.feature)!=1||
           support(loss.feature,active_)!=loss.terrainKey||!mountAir(c->unboundPreview,loss.surface,c->id.origin))return false;
        const auto& g=loss.group;
        for(auto k:g.bodies)if(!w.bindingValid(k))return false;
        for(auto k:g.joints)if(!w.bindingValid(k))return false;
        const auto* mount=w.find(g.bodies[0]);const auto* upper=w.find(g.joints[0]);const auto* lower=w.find(g.joints[1]);
        if(!mount||!upper||!lower||b2Body_GetType(mount->body)!=b2_staticBody||
           upper->a!=g.bodies[0]||upper->b!=g.bodies[1]||lower->a!=g.bodies[1]||lower->b!=g.bodies[2])return false;
        // Do not destroy another joint implicitly through the mount body.
        return std::count_if(w.records.begin(),w.records.end(),[&](const auto& rec){
            return B2_IS_NON_NULL(rec.joint)&&(rec.a==g.bodies[0]||rec.b==g.bodies[0]);})==1;
    }
    static bool eqRun(const field::Run& a,const field::Run& b){
        return a.ghostBefore==b.ghostBefore&&a.a==b.a&&a.b==b.b&&a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
    }
    static bool eqMetre(a1::Metres a,a1::Metres b){return a.x==b.x&&a.z==b.z;}
    static bool eqMetreRun(const a1::MetreRun& a,const a1::MetreRun& b){
        return a.direction==b.direction&&eqMetre(a.ghostBefore,b.ghostBefore)&&eqMetre(a.a,b.a)&&eqMetre(a.b,b.b)&&eqMetre(a.ghostAfter,b.ghostAfter);
    }
    static bool sameRoot(const j::Root& a,const j::Root& b){
        if(!a||!b||a->transaction()!=b->transaction()||&a->registry()!=&b->registry()||a->chunks()!=b->chunks())return false;
        const auto& x=a->config();const auto& y=b->config();
        if(x.world!=y.world||x.generatorVersion!=y.generatorVersion||x.generatorHash!=y.generatorHash||x.seed!=y.seed||
           x.schema!=y.schema||x.cellCmNumerator!=y.cellCmNumerator||x.cellCmDenominator!=y.cellCmDenominator||x.side!=y.side)return false;
        for(auto& [key,chunk]:a->chunks())if(a->derived(key)!=b->derived(key))return false;
        return true;
    }
    j::Root oldRoot()const{return active_?active_->bound->finalRoot:initial;}
    void poison()noexcept{closed=true;w.poisoned=true;session.failed=true;}
    bool ready()const{
        return !closed&&!staging&&clock.healthy()&&!clock.rigOccupied()&&w.frame!=UINT64_MAX&&serial!=UINT64_MAX&&
            w.history.size()&&w.history.back().frame==w.frame&&w.history.back().revision==w.revision&&
            session.confirmed==w.confirmed;
    }
    std::optional<World::Entry> snapshot()const{
        const int n=b2World_GetSnapshot(w.w,nullptr,0);
        if(n<=0||size_t(n)+sizeof(World::Entry)>w.limit)return {};
        World::Entry e;e.epoch=w.epoch;e.frame=w.frame;e.revision=w.revision;e.high=w.high;
        e.records=w.records;e.intents=w.intents;e.pending=w.pending;e.image.resize(n);
        if(e.bytes()>w.limit||b2World_GetSnapshot(w.w,e.image.data(),n)!=n)return {};
        return e;
    }
    bool restore(World::Entry& e)noexcept{
        if(!b2World_RestoreFromSnapshot(w.w,e.image.data(),int(e.image.size()))){poison();return false;}
        try{
            w.frame=e.frame;w.revision=e.revision;w.high=e.high;
            w.records.swap(e.records);w.intents.swap(e.intents);w.pending.swap(e.pending);w.rebind();
        }catch(...){poison();return false;}
        return true;
    }
    struct Planned {
        FeatureBinding binding;
        Boundary::Run native;
    };
    static bool nativeMatches(const World& world,const Planned& p){
        auto* r=world.find(p.binding.key);
        if(!r||!b2Body_IsValid(r->body)||!b2Shape_IsValid(r->shape)||!world.bindingValid(r->key)||
           b2Body_GetType(r->body)!=b2_staticBody||b2Shape_GetType(r->shape)!=b2_chainSegmentShape)return false;
        auto transform=b2Body_GetTransform(r->body);
        if(transform.p.x!=0||transform.p.y!=0||transform.q.c!=1||transform.q.s!=0||b2Shape_GetFriction(r->shape)!=.7f)return false;
        auto a=b2Shape_GetChainSegment(r->shape),b=p.native.shape;
        auto eq=[](b2Vec2 x,b2Vec2 y){return x.x==y.x&&x.y==y.y;};
        return eq(a.ghost1,b.ghost1)&&eq(a.segment.point1,b.segment.point1)&&eq(a.segment.point2,b.segment.point2)&&eq(a.ghost2,b.ghost2);
    }
    bool plan(const j::ContentLease& c,std::vector<Planned>& out,std::vector<Key>& retired,bool checkpoint=false,bool sameDomainCompacted=false)const{
        if(!c||!c->base||!c->unboundPreview||(!checkpoint&&c->base!=oldRoot())||
           (sameDomainCompacted&&!checkpoint)||
           (checkpoint&&(active_||w.frame||(sameDomainCompacted?c->id.request.domainEpoch!=w.epoch:c->id.request.domainEpoch>=w.epoch))))return false;
        const auto& id=c->id;auto next=c->unboundPreview;
        if(!id.request.world||!id.request.fieldEpoch||(!checkpoint&&id.request.domainEpoch!=w.epoch)||
           id.request.world!=next->config().world||!id.job||!id.geometryRevision||
           id.baseTx!=c->base->transaction()||id.baseTx==UINT64_MAX||id.nextTx!=id.baseTx+1||next->transaction()!=id.nextTx||
           !id.origin.revision||id.origin.radius<0||id.origin.radius>8||
           std::none_of(id.digest.begin(),id.digest.end(),[](auto v){return v!=0;})||
           next->chunks().size()>limits.maxResidentChunks||c->totalRuns>limits.maxRuns||!c->totalRuns||
           c->owners.empty()||c->owners.size()>limits.maxOwners||c->render.size()!=c->owners.size()||
           c->geometry.size()!=c->owners.size())return false;
        if(active_){
            const auto& old=active_->bound->id.content;
            if(id.request.world!=old.request.world||id.request.fieldEpoch!=old.request.fieldEpoch||
               !id.request.id||id.job<=old.job||id.geometryRevision!=old.geometryRevision+1||!(id.origin==old.origin))return false;
        }else if(!checkpoint&&(id.request.id||id.geometryRevision!=1||w.frame!=0))return false;
        if(!activeSet.acceptsRoot(*next,id.request.fieldEpoch)||next->chunks().size()*size_t(next->config().side)*next->config().side>limits.maxCells||
           !Boundary::cellsSafeFor(w,checkpoint?next:c->base,id.origin,active_?1:0,*next,limits.maxCells))return false;
        size_t ownerIndex=0,cellCount=0,residentCells=0;
        std::map<field::MaterialId,uint64_t> removed;
        for(auto& [key,chunk]:next->chunks()){
            if(chunk->stamp().epoch!=id.request.fieldEpoch)return false;
            residentCells+=size_t(chunk->side())*chunk->side();
            const auto prior=c->base->chunks().find(key);if(prior==c->base->chunks().end())return false;
            for(uint16_t z=0;z<chunk->side();++z)for(uint16_t x=0;x<chunk->side();++x){
                const auto before=prior->second->at(x,z),after=chunk->at(x,z);
                if(before==after)continue;
                const auto* material=c->base->registry().find(before);
                if((!active_&&!checkpoint)||!material||!material->solid||after!=0)return false;
                ++removed[before];
            }
            auto contour=next->derived(key);if(!contour)continue;
            if(ownerIndex>=c->owners.size())return false;
            const auto& owner=c->owners[ownerIndex];const auto& gp=c->geometry[ownerIndex];const auto& rp=c->render[ownerIndex++];
            if(owner.key!=key||!(owner.owner==contour->owner)||owner.halo!=contour->dependencies||
               gp.version.owner!=key||rp.version.owner!=key||!gp.version.origin||!rp.version.origin||
               !gp.version.matches(next,id.job,id.origin)||!rp.version.matches(next,id.job,id.origin))return false;
            auto eg=a1::geometry(next,key,id.origin,id.job,limits.maxRuns-out.size());
            auto er=a1::render(next,key,id.origin,id.job,limits.maxCells-cellCount,65535);
            if(!eg.value||!er.value||gp.runs.size()!=eg.value->runs.size()||gp.runs.size()!=contour->runs.size()||
               rp.side!=er.value->side||rp.localX!=er.value->localX||rp.localZ!=er.value->localZ||
               rp.channels!=er.value->channels||rp.palette.size()!=er.value->palette.size())return false;
            for(size_t i=0;i<rp.palette.size();++i){auto& a=rp.palette[i];auto& b=er.value->palette[i];if(a.id!=b.id||a.family!=b.family||a.phase!=b.phase)return false;}
            cellCount+=rp.channels.size();
            for(size_t i=0;i<gp.runs.size();++i){
                auto& raw=gp.runs[i];auto& d=contour->runs[i];
                auto native=Boundary::convert(raw);
                if(!native||!eqMetreRun(raw,eg.value->runs[i])||out.size()>=limits.maxRuns)return false;
                for(auto& prev:out)if(Boundary::overlap(prev.native,*native))return false;
                Planned p{{{id.request.fieldEpoch,key,owner.halo,d.a,d.direction,id.origin.revision},d,{}},*native};
                if(active_){
                    auto old=std::find_if(active_->features.begin(),active_->features.end(),[&](const auto& b){return b.feature==p.binding.feature;});
                    if(old!=active_->features.end()){
                        if(!eqRun(old->descriptor,d))return false;
                        p.binding.key=old->key;if(!nativeMatches(w,p))return false;
                    }
                }
                out.push_back(p);
            }
        }
        if(ownerIndex!=c->owners.size()||residentCells!=c->totalCells||residentCells>limits.maxCells||
           cellCount>residentCells||out.size()!=c->totalRuns||removed.size()!=c->sink.size()||
           (active_&&removed.empty()))return false;
        size_t si=0;for(auto& [materialId,count]:removed){if(c->sink[si].id!=materialId||c->sink[si++].removed!=count)return false;}
        if(active_){
            for(auto& prev:active_->features){
                if(std::none_of(out.begin(),out.end(),[&](const auto& p){return p.binding.key==prev.key;})){
                    retired.push_back(prev.key);
                    if(std::count(c->invalidated.begin(),c->invalidated.end(),prev.feature)!=1)return false;
                }
            }
        }
        if(!checkpoint&&retired.size()!=c->invalidated.size())return false;
        for(auto& r:w.records)if(B2_IS_NON_NULL(r.joint)&&
            (std::find(retired.begin(),retired.end(),r.a)!=retired.end()||std::find(retired.begin(),retired.end(),r.b)!=retired.end()))return false;
        size_t added=std::count_if(out.begin(),out.end(),[](const auto& p){return !p.binding.key.id;});
        if(w.records.size()-retired.size()+added>w.recordCapacity_||w.high>UINT64_MAX-added||w.revision>UINT64_MAX-added-retired.size())return false;
        return true;
    }
    bool installNative(std::vector<Planned>& plan,const std::vector<Key>& retired,bool failAfterRemove){
        for(auto k:retired)if(!w.remove(k))return false;
        if(failAfterRemove)return false;
        for(auto& p:plan){
            if(!p.binding.key.id){
                Key k{w.epoch,w.high+1};if(!w.newKey(k))return false;
                auto d=b2DefaultBodyDef();auto b=b2CreateBody(w.w,&d);if(!b2Body_IsValid(b))return false;
                auto def=b2DefaultShapeDef();def.material.friction=.7f;def.enableContactEvents=true;
                auto shape=b2CreateChainSegmentShape(b,&def,&p.native.shape);
                if(!b2Shape_IsValid(shape))return false;
                w.add({k,b,shape});p.binding.key=k;
            }
            if(!nativeMatches(w,p))return false;
        }
        auto counts=b2World_GetCounters(w.w);size_t bodies=0,joints=0;
        for(auto& r:w.records){
            if(B2_IS_NON_NULL(r.body)){if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||b2Body_GetShapeCount(r.body)!=1)return false;++bodies;}
            else {if(!b2Joint_IsValid(r.joint))return false;++joints;}
            if(!w.bindingValid(r.key))return false;
            // No unknown/legacy floor in the joint fixture.
            if(B2_IS_NON_NULL(r.shape)&&(b2Shape_GetType(r.shape)==b2_chainSegmentShape||b2Shape_GetType(r.shape)==b2_segmentShape)&&
               std::none_of(plan.begin(),plan.end(),[&](auto& p){return p.binding.key==r.key;}))return false;
        }
        return counts.bodyCount==int(bodies)&&counts.shapeCount==int(bodies)&&counts.jointCount==int(joints);
    }
    // Native Front dependency is pinned to the same field activation as
    // terrain clearance. A body surviving a CAS is not proof that its
    // action or queued motor is valid on the new geometry. Only the
    // existing independently proved static terrain grip can migrate.
    static bool fieldDependentTraversal(const tr::ActionState& action)noexcept{
        return std::any_of(action.ticket.plan.targets.begin(),action.ticket.plan.targets.end(),
            [](const auto& target){return target.valid()&&(target.source==tr::Source::Terrain||
                target.source==tr::Source::Body||target.source==tr::Source::POI);});
    }
    struct StagedGrip {
        StaticGripCutover cutover;
        tr::ActionState base;
        NativeTraversalDrive baseDrive;
        Input input;
    };
    // Only the already admitted paired capsule inventory is supported.
    // Unknown bodies/joints/hidden or rotated capsules fail closed rather
    // than allowing incomplete obstacle clearance to authorize a transfer.
    std::optional<tr::CapsuleProfile> gripCapsule(Key pawn,uint64_t profile)const{
        auto* rec=w.find(pawn);
        if(!rec||!b2Body_IsValid(rec->body)||!b2Shape_IsValid(rec->shape)||!w.bindingValid(pawn)||
           !b2Body_IsEnabled(rec->body)||b2Body_GetType(rec->body)!=b2_dynamicBody||
           !b2Body_GetMotionLocks(rec->body).angularZ||b2Shape_IsSensor(rec->shape)||
           b2Shape_GetFilter(rec->shape).maskBits==0||b2Shape_GetType(rec->shape)!=b2_capsuleShape)return {};
        const auto cap=b2Shape_GetCapsule(rec->shape);const auto rot=b2Body_GetRotation(rec->body);
        if(cap.center1.x!=0||cap.center2.x!=0||cap.center1.y!=-cap.center2.y||
           rot.c!=1||rot.s!=0||!std::isfinite(cap.radius)||cap.radius<=0)return {};
        tr::CapsuleProfile out{profile,double(cap.radius)*100.,
            (double(cap.radius)+std::abs(double(cap.center1.y)))*100.,.01};
        return out.valid()?std::optional<tr::CapsuleProfile>(out):std::nullopt;
    }
    bool gripObstacles(Key pawn,const tr::CapsuleProfile& cap,tr::Vec2 center,tr::Vec2 hang)const{
        if(!active_||session.players.size()!=2||w.records.size()!=active_->features.size()+session.players.size())return false;
        for(const auto& record:w.records){
            if(record.key==pawn)continue;
            if(std::any_of(active_->features.begin(),active_->features.end(),[&](const auto& f){return f.key==record.key;}))continue;
            if(std::count(session.players.begin(),session.players.end(),record.key)!=1)return false;
            const auto other=gripCapsule(record.key,cap.revision);if(!other)return false;
            const auto p=w.pose(record.key).p;
            const double stem=cap.halfHeightCm-cap.radiusCm+other->halfHeightCm-other->radiusCm;
            if(tr::detail::segmentDistance(center,hang,{p.x,p.z-stem},{p.x,p.z+stem})<cap.radiusCm+other->radiusCm)return false;
        }
        return true;
    }
    // Read-only, proof-scoped exception for an already migrated grip.
    // Does NOT expose any other feature or grant general gameplay readiness.
    std::optional<Key> retainedGripSupport(Key pawn,const tr::ActionState& action,
                    const tr::TerrainTargetDescriptor& desc)const{
        if(!healthy()||staging||!active_||clock.structuralOccupied()||clock.admissionPending()||
           !clock.departures.empty()||!action.ticket.active||action.suspended||
           action.ticket.phase!=tr::Phase::Attached||action.ticket.held!=tr::bit(tr::Role::Front)||
           !validActionState(action,pawn,w.frame)||desc.activation!=active_->bound->id)return {};
        const auto grant=std::find_if(retainedGrips_.begin(),retainedGrips_.end(),[&](const auto& g){
            return g&&g->pawn==pawn&&g->proof.after.activation==desc.activation&&
                g->proof.after.feature==desc.feature&&eqRun(g->proof.after.run,desc.run)&&
                g->proof.after.parameter==desc.parameter&&g->proof.scope==action.ticket.plan.scope&&
                g->proof.sequence==action.ticket.plan.sequence&&g->proof.profile==action.ticket.plan.profile&&
                sameRef(g->proof.next,action.ticket.plan.targets[0]);
        });
        if(grant==retainedGrips_.end())return {};
        const auto i=std::find_if(w.intents.begin(),w.intents.end(),[&](const auto& v){return v.pawn==pawn;});
        if(i==w.intents.end()||!i->action||!sameAction(*i->action,action)||!i->traversal||
           i->traversalGripLost||!validAcceptedTraversal({action,i->traversal},pawn,w.frame))return {};
        const auto& d=*i->traversal;const auto& proof=(*grant)->proof;
        if(!sameRef(d.command.support,proof.next)||!sameAnchor(d.command.anchor,proof.anchor)||
           d.command.receipt!=active_->bound->id.content.job||d.command.relativeVelocity.x!=0||d.command.relativeVelocity.z!=0)return {};
        const auto cap=gripCapsule(pawn,proof.profile);if(!cap)return {};
        const auto pos=w.pose(pawn).p;const tr::Vec2 center{pos.x,pos.z};
        const tr::Vec2 hang{proof.anchor.x+d.command.gripOffset.x,proof.anchor.z+d.command.gripOffset.z};
        if(!gripObstacles(pawn,*cap,center,hang))return {};
        const auto binding=std::find_if(active_->features.begin(),active_->features.end(),[&](const auto& f){return f.feature==desc.feature;});
        if(binding==active_->features.end()||binding->key!=d.support||!eqRun(binding->descriptor,desc.run))return {};
        field::Run exact;
        if(!fieldOwner.resolveFeature(active_->bound->finalRoot,desc.feature,exact)||!eqRun(exact,desc.run))return {};
        auto geometry=a1::geometry(active_->bound->finalRoot,desc.feature.owner,active_->bound->id.content.origin,
            active_->bound->id.content.job,limits.maxRuns);
        if(!geometry.value||!proof.next.feature||proof.next.feature>geometry.value->runs.size())return {};
        const auto shape=Boundary::convert(geometry.value->runs[size_t(proof.next.feature-1)]);
        if(!shape||!nativeMatches(w,Planned{*binding,*shape}))return {};
        const auto anchor=cm(b2Body_GetWorldPoint(w.nativeBody(d.support),meters(d.localAnchor)));
        if(std::hypot(double(anchor.x)-proof.anchor.x,double(anchor.z)-proof.anchor.z)>.01)return {};
        return d.support;
    }
    bool retainedGripInput(const Input& in)const{
        if(!in.traversal||in.active||in.jump!=0||in.targetX!=0)return false;
        const auto grant=std::find_if(retainedGrips_.begin(),retainedGrips_.end(),[&](const auto& g){return g&&g->pawn==in.pawn;});
        if(grant==retainedGrips_.end())return false;
        const auto old=w.traversalAction(in.pawn);
        if(!old||!old->ticket.active||!validAcceptedTraversal(*in.traversal,in.pawn,w.frame+1)||
           !continuesTraversal(*old,in.traversal->state)||old->ticket.plan.sequence!=in.traversal->state.ticket.plan.sequence)return false;
        const auto& next=in.traversal->state;
        if(!next.ticket.active)return !in.traversal->drive&&sameAction(next,abortTraversal(*old,w.frame+1).state);
        const auto support=retainedGripSupport(in.pawn,*old,(*grant)->proof.after);
        if(!support||next.suspended||next.ticket.phase!=tr::Phase::Attached||next.ticket.held!=tr::bit(tr::Role::Front)||
           !in.traversal->drive)return false;
        const auto& d=*in.traversal->drive;
        const auto& proof=(*grant)->proof;
        if(d.support!=*support||!sameRef(d.command.support,proof.next)||!sameAnchor(d.command.anchor,proof.anchor)||
           d.command.relativeVelocity.x!=0||d.command.relativeVelocity.z!=0||d.command.receipt!=active_->bound->id.content.job)return false;
        const auto anchor=cm(b2Body_GetWorldPoint(w.nativeBody(d.support),meters(d.localAnchor)));
        return std::hypot(double(anchor.x)-proof.anchor.x,double(anchor.z)-proof.anchor.z)<=.01;
    }
    struct StagedNativeGrip {NativeGripProof proof;tr::ActionState base;NativeTraversalDrive baseDrive;Input input;};
    bool retainedNativeGrip(Key pawn,const tr::ActionState& state)const{
        if(!healthy()||staging||!active_||clock.structuralOccupied()||clock.admissionPending()||!clock.departures.empty())return false;
        const auto grant=std::find_if(retainedNativeGrips_.begin(),retainedNativeGrips_.end(),[&](const auto& g){
            return g&&g->pawn()==pawn&&g->retains(state,active_->bound,w.frame);
        });
        if(grant==retainedNativeGrips_.end()||!w.bindingValid((*grant)->next().nativeFront->body))return false;
        const auto i=std::find_if(w.intents.begin(),w.intents.end(),[&](const auto& v){return v.pawn==pawn;});
        return i!=w.intents.end()&&i->action&&sameAction(*i->action,state)&&i->traversal&&!i->traversalGripLost&&
            (*grant)->matchesDrive(*i->traversal)&&validAcceptedTraversal({state,i->traversal},pawn,w.frame);
    }
    bool retainedNativeGripInput(const Input& in)const{
        if(!in.traversal||in.active||in.jump!=0||in.targetX!=0)return false;
        const auto old=w.traversalAction(in.pawn);
        if(!old||!retainedNativeGrip(in.pawn,*old)||
           !validTraversalInput(in,w.frame+1)||!continuesTraversal(*old,in.traversal->state)||
           old->ticket.plan.sequence!=in.traversal->state.ticket.plan.sequence)return false;
        const auto& next=in.traversal->state;
        if(!next.ticket.active)return !in.traversal->drive&&sameAction(next,abortTraversal(*old,w.frame+1).state);
        const auto grant=std::find_if(retainedNativeGrips_.begin(),retainedNativeGrips_.end(),[&](const auto& g){
            return g&&g->pawn()==in.pawn&&g->retains(next,active_->bound,w.frame+1);
        });
        if(grant==retainedNativeGrips_.end()||!in.traversal->drive||!(*grant)->matchesDrive(*in.traversal->drive))return false;
        const auto& d=*in.traversal->drive;const auto body=w.nativeBody(d.support);
        if(!b2Body_IsValid(body))return false;
        const auto pos=cm(b2Body_GetWorldPoint(body,meters(d.localAnchor)));
        const auto vel=cm(b2Body_GetWorldPointVelocity(body,b2Body_GetWorldPoint(body,meters(d.localAnchor))));
        return std::hypot(double(pos.x)-d.command.anchor.x,double(pos.z)-d.command.anchor.z)<=.01&&
            std::hypot(double(vel.x)-d.command.anchor.vx,double(vel.z)-d.command.anchor.vz)<=.02;
    }
    std::optional<StagedNativeGrip> stageNativeGrip(const Intent& i,const Input& input,const j::BoundLease& next,const NativeGripPolicy& policy)const{
        if(!policy||!active_||!i.action||!i.traversal||i.traversalGripLost||!input.traversal||
           !input.traversal->drive||input.pawn!=i.pawn||input.active||input.targetX!=0||input.jump!=0||
           i.active||i.relativeSpeedCm!=0||i.jumpCm!=0||
           (i.action->ticket.plan.targets[0].source!=tr::Source::Body&&i.action->ticket.plan.targets[0].source!=tr::Source::POI))return {};
        const auto& old=*i.action;const auto& accepted=*input.traversal;
        const auto proof=policy(i.pawn,old,next);
        if(!proof||proof->pawn()!=i.pawn||!sameAction(proof->held(),old)||
           proof->previous().nativeFront->activation!=active_->bound->id||proof->next().nativeFront->activation!=next->id||
           !w.bindingValid(proof->next().nativeFront->body))return {};
        const auto prior=proof->rebind(old,*i.traversal),drive=proof->rebind(accepted.state,*accepted.drive);
        if(!prior||!drive)return {};
        auto rewritten=input;rewritten.traversal->drive=*drive;
        if(!validTraversalInput(rewritten,w.frame+1))return {};
        return StagedNativeGrip{*proof,old,*prior,std::move(rewritten)};
    }
    std::optional<StagedGrip> stageGrip(const Intent& i,const Input& input,const j::BoundLease& next,
                const std::vector<Planned>& planned,const StaticGripProfile& policy)const{
        if(!policy||!active_||!i.action||!i.traversal||i.traversalGripLost||!input.traversal||
           input.pawn!=i.pawn||input.active||input.targetX!=0||input.jump!=0||
           i.active||i.relativeSpeedCm!=0||i.jumpCm!=0)return {};
        const auto& old=*i.action;const auto& accepted=*input.traversal;
        const auto& t=old.ticket;const auto& nt=accepted.state.ticket;
        if(t.plan.targets[0].source!=tr::Source::Terrain||nt.plan.targets[0].source!=tr::Source::Terrain)return {};
        if(!accepted.drive||!nt.active||accepted.state.suspended||nt.phase!=tr::Phase::Attached||
           nt.held!=tr::bit(tr::Role::Front)||!continuesTraversal(old,accepted.state)||
           !validAcceptedTraversal({old,i.traversal},i.pawn,w.frame)||
           !validAcceptedTraversal(accepted,i.pawn,w.frame+1))return {};
        const auto& drive=*accepted.drive;const auto& prior=*i.traversal;
        if(drive.support!=prior.support||!sameAnchor(drive.command.anchor,prior.command.anchor)||
           drive.localAnchor.x!=prior.localAnchor.x||drive.localAnchor.z!=prior.localAnchor.z||
           drive.command.relativeVelocity.x!=0||drive.command.relativeVelocity.z!=0||
           prior.command.relativeVelocity.x!=0||prior.command.relativeVelocity.z!=0||
           drive.command.receipt!=active_->bound->id.content.job||prior.command.receipt!=drive.command.receipt)return {};
        const auto profile=policy(i.pawn,old);const auto actual=gripCapsule(i.pawn,t.plan.profile);
        if(!profile||!profile->valid()||!actual||
           std::abs(actual->radiusCm-profile->capsule.radiusCm)>.01||
           std::abs(actual->halfHeightCm-profile->capsule.halfHeightCm)>.01)return {};
        const auto pose=w.pose(i.pawn).p;const tr::Vec2 center{pose.x,pose.z};
        const tr::FeatureCoverage coverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
        const auto materials=[](const field::Material& m){return m.solid?uint64_t(m.traversal):0;};
        const tr::View ov{t.plan.scope,w.frame,t.plan.profile,active_->bound->id.content.job,true};
        const tr::View nv{t.plan.scope,w.frame+1,t.plan.profile,next->id.content.job,true};
        const auto of=tr::BoundFieldTraversal::build(ov,active_->bound,active_->bound,w.frame,coverage,materials);
        const auto nf=tr::BoundFieldTraversal::build(nv,next,next,w.frame+1,coverage,materials);
        if(!of||!nf)return {};
        const auto proof=of->proveStaticGrip(*nf,old,*profile,center);if(!proof)return {};
        if(!sameAnchor(proof->anchor,drive.command.anchor)||!sameRef(proof->previous,drive.command.support)||
           !sameRef(proof->previous,prior.command.support))return {};
        const auto oldBinding=std::find_if(active_->features.begin(),active_->features.end(),[&](const auto& f){return f.feature==proof->before.feature;});
        const auto newBinding=std::find_if(planned.begin(),planned.end(),[&](const auto& f){return f.binding.feature==proof->after.feature;});
        if(oldBinding==active_->features.end()||newBinding==planned.end()||oldBinding->key!=prior.support||
           !eqRun(oldBinding->descriptor,proof->before.run)||!eqRun(newBinding->binding.descriptor,proof->after.run))return {};
        auto geometry=a1::geometry(active_->bound->finalRoot,proof->before.feature.owner,active_->bound->id.content.origin,
            active_->bound->id.content.job,limits.maxRuns);
        if(!geometry.value||!proof->previous.feature||proof->previous.feature>geometry.value->runs.size())return {};
        const auto shape=Boundary::convert(geometry.value->runs[size_t(proof->previous.feature-1)]);
        if(!shape||!nativeMatches(w,Planned{*oldBinding,*shape}))return {};
        const auto actualAnchor=cm(b2Body_GetWorldPoint(w.nativeBody(prior.support),meters(prior.localAnchor)));
        if(std::hypot(double(actualAnchor.x)-proof->anchor.x,double(actualAnchor.z)-proof->anchor.z)>.01)return {};
        const tr::Vec2 hang{proof->anchor.x+drive.command.gripOffset.x,proof->anchor.z+drive.command.gripOffset.z};
        if(!gripObstacles(i.pawn,profile->capsule,center,hang))return {};
        return StagedGrip{{i.pawn,*proof},old,prior,input};
    }
    // Called only after the actual new native segment has been installed.
    // Keep the accepted clip/sequence/phase and command; replace only the
    // lease-local reference and native binding, never a body transform.
    bool bindGrip(StagedGrip& s,const std::vector<Planned>& planned,const j::BoundLease& next){
        const auto& proof=s.cutover.proof;
        const auto at=std::find_if(planned.begin(),planned.end(),[&](const auto& f){return f.binding.feature==proof.after.feature;});
        if(at==planned.end()||!nativeMatches(w,*at))return false;
        const auto body=w.nativeBody(at->binding.key);
        const auto local=cm(b2Body_GetLocalPoint(body,meters({float(proof.anchor.x),float(proof.anchor.z)})));
        const auto point=cm(b2Body_GetWorldPoint(body,meters(local)));
        if(std::hypot(double(point.x)-proof.anchor.x,double(point.z)-proof.anchor.z)>.01)return false;
        auto rebind=[&](tr::ActionState& a,NativeTraversalDrive& d){
            a.ticket.plan.targets[0]=proof.next;
            d.support=at->binding.key;d.localAnchor=local;
            d.command.support=proof.next;d.command.anchor=proof.anchor;d.command.receipt=next->id.content.job;
        };
        rebind(s.base,s.baseDrive);
        rebind(s.input.traversal->state,*s.input.traversal->drive);
        return validAcceptedTraversal({s.base,s.baseDrive},s.cutover.pawn,w.frame)&&
            validTraversalInput(s.input,w.frame+1)&&continuesTraversal(s.base,s.input.traversal->state);
    }
    j::Code transact(const j::ContentLease& candidate,j::RenderToken& render,int64_t native,std::vector<Event>& events,bool inject,bool& didCommit,const AnchorLoss* loss,
                     const StaticGripProfile& policy,std::vector<StaticGripCutover>& carried,
                     const NativeGripPolicy& nativePolicy,std::vector<NativeGripProof>& carriedNative){
        std::vector<Planned> planned;std::vector<Key> retired;
        if(!clock.departures.empty()||render.owner()!=&renderOwner||render.source()!=candidate||!plan(candidate,planned,retired))return j::Code::Invalid;
        if(loss&&(!exactAnchorLoss(*loss,candidate,retired)||w.revision>UINT64_MAX-retired.size()-planned.size()-1))
            return j::Code::Invalid;
        auto before=snapshot();if(!before)return j::Code::Backpressure;
        const bool deferred=durability&&durability->deferred();
        const auto activation=activationFor(candidate->id,0);
        if(!activation||activation->nativeOutputFrame!=native)return j::Code::Invalid;
        if(deferred&&(!reserved_||reserved_->source!=candidate||
           reserved_->id!=*activation||!reservationPrepared()))
            return j::Code::Poisoned;
        auto permit=j::CoordinatorAccess::permit(*activation,oldRoot(),deferred?serial:++serial);
        std::unique_ptr<j::FieldCommitToken> token;
        staging=true;
        bool mutated=false,committed=false,durableArmed=false;
        auto reject=[&](j::Code why)noexcept{
            if(durableArmed||deferred){durability->abandoned();why=j::Code::Poisoned;}
            if(committed){poison();why=j::Code::Poisoned;}
            else{
                if(mutated&&!restore(*before))why=j::Code::Poisoned;
                if(token)fieldOwner.discard(*token);
                // Caller discards renderer once on precommit rejection.
                // Actual competing publication cannot be declared rolled back
                // merely because native rollback succeeded.
                if(why==j::Code::Conflict||why==j::Code::Poisoned)poison();
            }
            j::CoordinatorAccess::close(permit);staging=false;return closed?j::Code::Poisoned:why;
        };
        try{
            auto bound=fieldOwner.bind(permit,candidate);
            if(bound.code!=j::Code::Ok)return reject(bound.code);
            auto b=bound.lease;
            if(!b||(deferred&&b!=reserved_)||b->source!=candidate||!(b->id==permit.id())||!sameRoot(b->finalRoot,candidate->unboundPreview)||
               b->finalRoot->tick()!=permit.id().activationTick)return reject(j::Code::Invalid);
            auto rs=renderOwner.seal(render,permit,b);
            if(rs.code!=j::Code::Ok)return reject(rs.code);
            auto& rr=rs.receipt;
            if(rr.bound!=b||rr.permitSerial!=permit.serial()||!rr.resourceGeneration||
               rr.ownerCount!=candidate->owners.size()||(rr.evidence!=j::RenderEvidence::PortableMock&&rr.evidence!=j::RenderEvidence::ResourcesReady))return reject(j::Code::NotReady);
            // Capture the exact already accepted next command, while old
            // native support is still valid. No missing-input continuation.
            std::vector<StagedGrip> stagedGrips;
            std::vector<StagedNativeGrip> stagedNative;
            if(active_&&(policy||nativePolicy)&&!loss&&!clock.structuralOccupied()&&!clock.admissionPending()){
                const auto queued=clock.inbox.find(native);
                if(queued!=clock.inbox.end())for(const auto& i:w.intents){
                    const auto input=std::find_if(queued->second.begin(),queued->second.end(),[&](const auto& v){return v.pawn==i.pawn;});
                    if(input!=queued->second.end()){
                        if(auto s=stageGrip(i,*input,b,planned,policy))stagedGrips.push_back(std::move(*s));
                        else if(auto nativeGrip=stageNativeGrip(i,*input,b,nativePolicy))stagedNative.push_back(std::move(*nativeGrip));
                    }
                }
            }
            mutated=true;
            if(loss){
                const auto& g=loss->group;
                // Destroying the exact static mount removes only its validated
                // upper joint. Rod/payload and lower hinge retain native state.
                if(!w.remove(g.bodies[0])||w.valid(g.bodies[0])||w.valid(g.joints[0])||
                   !w.bindingValid(g.bodies[1])||!w.bindingValid(g.bodies[2])||!w.bindingValid(g.joints[1]))
                    return reject(j::Code::Invalid);
            }
            if(!installNative(planned,retired,inject))return reject(j::Code::Invalid);
            // Stage the only approved rebinds against the installed native
            // keys. A failure falls back to CP70 release. Rollback restores
            // the entire old intent/drive, including its original target.
            std::erase_if(stagedGrips,[&](auto& s){return !bindGrip(s,planned,b);});
            std::erase_if(stagedNative,[&](const auto& s){return !w.bindingValid(s.proof.next().nativeFront->body);});
            std::vector<Key> traversalRetired;
            for(auto& i:w.intents){
                if(!active_||!i.action||!fieldDependentTraversal(*i.action))continue;
                if(i.action->ticket.active)traversalRetired.push_back(i.pawn);
                const auto grip=std::find_if(stagedGrips.begin(),stagedGrips.end(),[&](const auto& s){return s.cutover.pawn==i.pawn;});
                if(grip!=stagedGrips.end()){
                    // Private rollback base at completedDomainTick. This
                    // frame is confirmed and not exposed as a new receipt;
                    // the first playable frame is activationTick.
                    i.action=grip->base;i.traversal=grip->baseDrive;
                }else{
                    const auto nativeGrip=std::find_if(stagedNative.begin(),stagedNative.end(),[&](const auto& s){return s.proof.pawn()==i.pawn;});
                    if(nativeGrip!=stagedNative.end()){i.action=nativeGrip->base;i.traversal=nativeGrip->baseDrive;}
                    else{i.action.reset();i.traversal.reset();}
                }
                i.traversalGripLost=false;i.relativeSpeedCm=0;i.active=false;i.jumpCm=0;i.jumpThisFrame=false;
            }
            // Preallocate the replacement queue before canonical CAS, so
            // rollback never changes an accepted old command. Drop all old
            // future frames; only the proven current interval is rewritten.
            auto inbox=clock.inbox;
            std::vector<StaticGripCutover> transfers;
            if(active_)for(auto& [frame,inputs]:inbox){
                (void)frame;
                std::erase_if(inputs,[&](const auto& in){
                    return std::find(traversalRetired.begin(),traversalRetired.end(),in.pawn)!=traversalRetired.end()||
                        (in.traversal&&fieldDependentTraversal(in.traversal->state));
                });
            }
            for(const auto& s:stagedGrips){inbox[native].push_back(s.input);transfers.push_back(s.cutover);}
            std::vector<NativeGripProof> nativeTransfers;
            for(const auto& s:stagedNative){inbox[native].push_back(s.input);nativeTransfers.push_back(s.proof);}
            auto after=snapshot();if(!after)return reject(j::Code::Backpressure);
            auto next=std::make_shared<ActiveBundle>();next->bound=b;next->render=rr;
            next->features.reserve(planned.size());next->keys.reserve(planned.size());
            for(auto& p:planned){next->features.push_back(p.binding);next->keys.push_back(p.binding.key);}
            std::sort(next->keys.begin(),next->keys.end(),[](auto a,auto b){return a.id<b.id;});
            std::shared_ptr<const ActiveBundle> publish=std::move(next);
            std::vector<Event> out;
            for(auto e:w.pending)if(e.frame>w.confirmed&&e.frame<=w.frame)out.push_back(e);
            std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
            std::erase_if(after->pending,[&](auto e){return e.frame<=w.frame;});
            std::deque<World::Entry> hist;hist.push_back(std::move(*after));auto bytes=hist.front().bytes();
            if(bytes>w.limit)return reject(j::Code::Backpressure);
            auto receipts=j::CoordinatorAccess::ready(b,rr,{b,permit.serial(),w.epoch,w.revision,w.high,planned.size(),w.records.size()},
                                                       {b,permit.serial(),planned.size(),retired.size()});
            auto sealed=fieldOwner.seal(permit,b,receipts);
            token=std::move(sealed.token);
            if(sealed.code!=j::Code::Ok)return reject(sealed.code);
            if(!token||token->owner()!=&fieldOwner||token->bound()!=b||token->permitSerial()!=permit.serial())return reject(j::Code::Invalid);
            if(durability){
                const auto durable=durability->before(permit,b);
                if(durable!=j::Code::Ok)return reject(durable);
                durableArmed=true;
            }
            const auto code=fieldOwner.commit(permit,*token);
            if(code!=j::Code::Ok)return reject(code);
            committed=didCommit=true; // No field or native rollback past the CAS.
            fieldOwner.finalizeCommitted(*token);
            std::erase_if(w.pending,[&](auto e){return e.frame<=w.frame;});
            w.confirmed=w.frame;w.history.swap(hist);w.bytes=bytes;
            session.confirmed=w.frame;session.journal.clear();clock.used.clear();
            // Only after successful canonical CAS. All allocations for
            // the exact rebind and queue replacement completed above.
            clock.inbox.swap(inbox);
            if(loss){
                // Publish occupation only after the canonical field CAS; a
                // pre-CAS failure restores the old native snapshot and IDs.
                auto& occupation=*session.rigOccupation_;
                occupation.links[0]={};occupation.joints[0]={};
            }
            active_.swap(publish);viewportReceipt_.reset();events.swap(out);
            if(!renderOwner.publishCommitted(render,b))return reject(j::Code::Poisoned);
            if(durability&&!durability->published(b,b->finalRoot))return reject(j::Code::Poisoned);
            durableArmed=false;reserved_.reset();
            carried.swap(transfers);carriedNative.swap(nativeTransfers);
            j::CoordinatorAccess::close(permit);staging=false;return j::Code::Ok;
        }catch(...){return reject(j::Code::Invalid);}
    }
    // One existing native world and J1 store. Dormant install at fresh
    // startup, no stepping, old intent import, or durable append.
    j::Code installCheckpoint(const j::BoundLease& b,j::RenderToken& render,
                    const j::CheckpointStamp& stamp,bool inject=false){
        if(!b||!b->source||!b->finalRoot||!durability||durability->readyForAdmission()||
           active_||reserved_||!ready()||clock.tick()||stamp.domainEpoch!=w.epoch||
           stamp.nativeFrame!=clock.nextNative()||stamp.domainTick<=b->finalRoot->tick()||
           clock.structuralOccupied()||clock.admissionPending()||!clock.departures.empty()||!clock.inbox.empty()||
           session.members().size()!=2||w.records.size()!=2||
           render.owner()!=&renderOwner||render.source()!=b->source)return j::Code::NotReady;
        for(auto key:session.members()){
            auto* rec=w.find(key);
            if(key.epoch!=stamp.domainEpoch||!rec||!w.bindingValid(key)||!b2Shape_IsValid(rec->shape)||
               b2Shape_GetType(rec->shape)!=b2_capsuleShape)return j::Code::Invalid;
        }
        for(const auto& intent:w.intents)if(intent.action||intent.traversal||intent.active)return j::Code::Invalid;
        std::vector<Planned> planned;std::vector<Key> retired;
        if(!plan(b->source,planned,retired,true,stamp.sameDomainCompacted)||!retired.empty())return j::Code::Invalid;
        auto before=snapshot();if(!before)return j::Code::Backpressure;
        auto permit=j::CoordinatorAccess::checkpoint(b,initial,stamp,++serial);
        // Existing renderer seal authenticates archived content only; the
        // distinct checkpoint permit authenticates fresh native installation.
        auto rp=j::CoordinatorAccess::permit(b->id,initial,serial);
        bool mutated=false,committed=false;staging=true;
        auto reject=[&](j::Code code){
            if(committed){durability->abandoned();poison();}
            else if(mutated&&!restore(*before)){durability->abandoned();poison();}
            renderOwner.discard(render);
            j::CoordinatorAccess::close(rp);j::CoordinatorAccess::close(permit);
            staging=false;return closed?j::Code::Poisoned:code;
        };
        try{
            const auto rr=renderOwner.seal(render,rp,b);
            if(rr.code!=j::Code::Ok)return reject(rr.code);
            mutated=true;
            if(!installNative(planned,retired,inject))return reject(j::Code::Invalid);
            auto after=snapshot();if(!after)return reject(j::Code::Backpressure);
            auto next=std::make_shared<ActiveBundle>();next->bound=b;next->render=rr.receipt;next->checkpoint=stamp;
            next->features.reserve(planned.size());next->keys.reserve(planned.size());
            for(auto& p:planned){next->features.push_back(p.binding);next->keys.push_back(p.binding.key);}
            std::sort(next->keys.begin(),next->keys.end(),[](auto a,auto b){return a.id<b.id;});
            std::shared_ptr<const ActiveBundle> publish=std::move(next);
            std::deque<World::Entry> hist;hist.push_back(std::move(*after));auto bytes=hist.front().bytes();
            if(bytes>w.limit)return reject(j::Code::Backpressure);
            auto receipts=j::CoordinatorAccess::ready(b,rr.receipt,{b,serial,w.epoch,w.revision,w.high,planned.size(),w.records.size()},
                                                       {b,serial,planned.size(),0});
            auto code=fieldOwner.commitCheckpoint(permit,receipts);
            if(code!=j::Code::Ok)return reject(code);
            committed=true;w.history.swap(hist);w.bytes=bytes;session.journal.clear();clock.used.clear();
            active_.swap(publish);viewportReceipt_.reset();
            if(!renderOwner.publishCommitted(render,b))return reject(j::Code::Poisoned);
            j::CoordinatorAccess::close(rp);j::CoordinatorAccess::close(permit);staging=false;return j::Code::Ok;
        }catch(...){return reject(j::Code::Invalid);}
    }
public:
    JointBoundary(Coordinator& c,j::IFieldOwner& f,j::IRenderOwner& r,j::Root initialRoot,j::FixtureLimits l={},field::a2::ActiveSet a=field::a2::ActiveSet::legacy(),field::a2::f5::ICommitGate* gate=nullptr):
        clock(c),session(c.session),w(c.session.world),fieldOwner(f),renderOwner(r),initial(std::move(initialRoot)),limits(l),activeSet(std::move(a)),durability(gate){
        if(!initial||initial->transaction()!=0||initial->tick()!=0||w.frame!=0||!ready()||
           !activeSet.accepts(initial->config())||!limits.maxRuns||limits.maxRuns>activeSet.maxRuns()||limits.maxOwners!=activeSet.owners().size()||limits.maxResidentChunks!=activeSet.resident().size()||limits.maxCells<activeSet.cells()||limits.maxCells>std::max(size_t(512*1024),activeSet.cells())||
           limits.maxPendingRequests!=1)throw std::invalid_argument("joint initial boundary");
    }
    bool healthy()const noexcept{return !closed&&clock.healthy();}
    void stop()noexcept{if(reserved_&&durability)durability->abandoned();poison();}
    // Only the coordinator may use this for physics diagnostics; gameplay
    // must use activeForGameplay(), not raw mutable native-world access.
    std::shared_ptr<const ActiveBundle> committed()const noexcept{return !staging&&!closed?active_:nullptr;}
    std::shared_ptr<const ActiveBundle> activeForGameplay()const noexcept{
        if(!active_||active_->checkpoint||checkpointPairPending_||(durability&&!durability->readyForAdmission()))return {};
        return displayedBundle();
    }
private:
    // Only the dormant bootstrap coordinator may inspect this. No gameplay.
    std::shared_ptr<const ActiveBundle> displayedBundle()const noexcept{
        if(staging||closed||!active_)return {};
        const auto observed=renderOwner.observeCommitted();
        if(observed.code!=j::Code::Ok||!observed.committed||!(*observed.committed==active_->bound->id))return {};
        if(active_->render.evidence==j::RenderEvidence::PortableMock&&observed.evidence==j::RenderEvidence::PortableMock)return active_;
        // A's ResourcesReady is not pixel evidence. The D-owned J2 observer
        // must independently validate a real capture of this exact bound lease.
        if(observed.evidence==j::RenderEvidence::ResourcesReady&&viewportReceipt_&&viewport::matches(*viewportReceipt_,{active_->bound,observed.submittedFrame,observed.styleVersion,durability&&durability->productViewport()}))return active_;
        return observed.evidence==j::RenderEvidence::DisplayedFrame&&observed.displayedFrame?active_:nullptr;
    }
private:
    std::optional<viewport::Target> viewportTarget()const noexcept{
        if(!active_||closed||staging||active_->render.evidence!=j::RenderEvidence::ResourcesReady)return {};
        auto o=renderOwner.observeCommitted();
        if(o.code!=j::Code::Ok||o.evidence!=j::RenderEvidence::ResourcesReady||!o.committed||!(*o.committed==active_->bound->id)||!o.submittedFrame)return {};
        return viewport::Target{active_->bound,o.submittedFrame,o.styleVersion,durability&&durability->productViewport()};
    }
    bool recordViewport(const viewport::Target& target,uint64_t witnessSerial,uint64_t requestFrame,uint64_t captureFrame,
        uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        auto current=viewportTarget();if(!current||!viewport::same(*current,target)||witnessSerial<=viewportSerial_||requestFrame<=target.submitted||captureFrame<requestFrame)return false;
        auto l=viewport::layoutFor(target.bound,bottom,thickness,half,target.product);if(!l)return false;
        viewportSerial_=witnessSerial;
        auto result=viewport::validateVersionedPixels(target,plan,*l,pixels,
            [&](double x,double z){return renderOwner.sampleCommitted(target.bound,x,z);});
        if(!result.pass)return false;
        viewportReceipt_=viewport::Receipt{target,captureFrame,witnessSerial,result};return true;
    }
public:
    std::optional<Key> support(const j::FeatureKey& feature,const std::shared_ptr<const ActiveBundle>& lease)const noexcept{
        if(!lease||lease!=activeForGameplay())return {};
        auto it=std::find_if(lease->features.begin(),lease->features.end(),[&](const auto& f){return f.feature==feature;});
        field::Run r;
        if(it==lease->features.end()||!fieldOwner.resolveFeature(lease->bound->finalRoot,feature,r)||!eqRun(it->descriptor,r)||!w.valid(it->key))return {};
        return it->key;
    }
    // The local basin has no replica or network packet. Verify the same
    // committed native inventory directly, including owner identity and
    // the original ordered contour bindings. This does not open the
    // presentation gate or create anything that could be sent to a peer.
    bool verifyGuidedBasinFrame(int64_t native,Key pawn)const{
        const auto lease=committed();
        if(!activeSet.isGuidedBasinLocal()||!healthy()||durability||reserved_||!lease||!lease->bound||
           !lease->bound->source||!lease->bound->id.content.nextTx||lease->bound->id.content.nextTx>2||
           (lease->bound->id.content.nextTx==1&&lease->keys.size()!=activeSet.guidedInitialRuns())||
           lease->keys.empty()||lease->keys.size()>activeSet.maxRuns()||lease->features.size()!=lease->keys.size()||
           lease->bound->source->totalRuns!=lease->keys.size()||session.members().size()!=1||
           session.members().front()!=pawn||pawn.epoch!=w.epoch||w.frame!=clock.tick()||
           native!=clock.nextNative()-1||w.records.size()!=lease->keys.size()+1)return false;
        const auto counts=b2World_GetCounters(w.w);
        if(counts.bodyCount!=int(w.records.size())||counts.shapeCount!=counts.bodyCount||counts.jointCount)return false;
        for(size_t i=0;i<w.records.size();++i){
            const auto& r=w.records[i];
            const bool local=i==0;
            const auto expected=local?pawn:lease->keys[i-1];
            if(r.key!=expected||r.key.epoch!=w.epoch||B2_IS_NON_NULL(r.joint)||
               !b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||
               b2Body_GetUserData(r.body)!=&r||b2Shape_GetUserData(r.shape)!=&r||
               b2Body_GetType(r.body)!=(local?b2_dynamicBody:b2_staticBody)||
               b2Shape_GetType(r.shape)!=(local?b2_capsuleShape:b2_chainSegmentShape))return false;
        }
        return true;
    }
    std::optional<wire::GeometryStamp> geometryStamp()const{
        if(!committed())return {};
        const auto& id=active_->bound->id;const auto& c=id.content;
        const auto tick=checkpointMap_?checkpointMap_->localActivation(id):std::optional<uint64_t>(id.activationTick);
        if(!tick)return {};
        return wire::GeometryStamp{c.request.world,c.request.fieldEpoch,c.nextTx,c.job,*tick,c.origin.chunk.x,c.origin.chunk.z,c.digest};
    }
    private:
    bool exactOwnerForLoss(const AnchorLoss& loss)const noexcept{
        return clock.attachedOccupied()&&!clock.attachedPending()&&session.rigOccupation_->attachedOwner==loss.owner;
    }
    public:
    // Called exactly once at the existing native output boundary. Pending
    // preparation does not stop an already active world. Initial activation
    // is mandatory before the first playable step. No retry of a native tick.
    JointStep step(int64_t native,const j::ContentLease& candidate,j::RenderToken* render,std::vector<Event>& events,
                   std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr,bool inject=false,bool neutralWhenHidden=false,const AnchorLoss* loss=nullptr,
                   const StaticGripProfile& policy={},const NativeGripPolicy& nativePolicy={},
                   const std::vector<Command>* stance=nullptr){
        // Reuse the ordinary native stance command in an already admitted
        // standalone joint frame. Do not mix it with a new terrain commit,
        // peer ownership, a rig/attachment, or a retained grip cutover.
        if(stance&&(!activeForGameplay()||candidate||render||loss||inject||
           stance->size()!=1||!clock.jointRuntimeClaimed_||clock.peerOwnerClaimed_||
           clock.nativeOwnerClaimed||clock.structuralOccupied()||clock.admissionPending()||
           !clock.departures.empty()||session.members().size()!=1||
           stance->front().type!=Command::ResizePawnCapsule||
           !clock.member(stance->front().key)||!w.validStance(stance->front())))return {j::Code::Invalid};
        if((active_&&active_->checkpoint)||(checkpointPairPending_&&(candidate||render))||
           !ready()||native!=clock.nextNative()||(clock.attachedOccupied()&&(candidate||render)&&
           !(clock.attachedPending()&&!active_&&w.frame==0&&candidate&&render&&!candidate->id.request.id)&&
           !(loss&&candidate&&render&&exactOwnerForLoss(*loss))))return {j::Code::Invalid};
        j::Code code=j::Code::Pending;bool changed=false;
        std::vector<StaticGripCutover> carried;std::vector<NativeGripProof> carriedNative;
        try{
            if(candidate&&render){
                auto status=renderOwner.pollReady(*render);
                if(status==j::Code::Ok){
                    code=transact(candidate,*render,native,events,inject,changed,loss,policy,carried,nativePolicy,carriedNative);
                    if(!changed){renderOwner.discard(*render);if(!closed)fieldOwner.cancel(candidate->id.request);
                        if(code==j::Code::Pending||code==j::Code::NotReady)code=j::Code::Cancelled;}
                }else if(status!=j::Code::Pending&&status!=j::Code::NotReady){code=status;renderOwner.discard(*render);fieldOwner.cancel(candidate->id.request);}
            }
            if(closed)return {j::Code::Poisoned,false,changed,false};
            if(!active_)return {code,false,false,false};
            if(changed){
                retainedGrips_={};retainedNativeGrips_={};
                if(carried.size()>retainedGrips_.size()){poison();return {j::Code::Poisoned,false,true,false};}
                for(size_t i=0;i<carried.size();++i)retainedGrips_[i]=carried[i];
                if(carriedNative.size()>retainedNativeGrips_.size()){poison();return {j::Code::Poisoned,false,true,false};}
                for(size_t i=0;i<carriedNative.size();++i)retainedNativeGrips_[i]=carriedNative[i];
            }
            if(probes)std::erase_if(*probes,[&](const auto& p){return !w.valid(p.a)||!w.valid(p.b);});
            // A previously admitted command may have been queued before a
            // successful cutover closed the visibility gate. Neutralize ONLY
            // the actual current tick; rejection with old visible field keeps it.
            if(checkpointPairPending_){
                // During native catch-up no submitted command may cross the
                // common pair barrier, even if it was queued after bootstrap.
                clock.inbox.erase(native);
            }
            if(neutralWhenHidden&&!activeForGameplay()){
                // Keep ONLY the atomically migrated already held command.
                // No other input or new action is authorized by this proof.
                auto at=clock.inbox.find(native);
                if(at!=clock.inbox.end())std::erase_if(at->second,[&](const auto& in){
                    if(changed)return std::none_of(carried.begin(),carried.end(),[&](const auto& c){return c.pawn==in.pawn;})&&
                        std::none_of(carriedNative.begin(),carriedNative.end(),[&](const auto& c){return c.pawn()==in.pawn;});
                    return !retainedGripInput(in)&&!retainedNativeGripInput(in);
                });
            }
            const bool advanced=stance?clock.advanceFrame(native,events,samples,probes,nullptr,stance):
                clock.advance(native,events,samples,probes);
            if(!advanced){poison();return {j::Code::Poisoned,false,changed,false};}
            return {code,true,changed,bool(activeForGameplay()),std::move(carried),std::move(carriedNative)};
        }catch(...){poison();return {j::Code::Poisoned,false,changed,false};}
    }
};
}
