// J1 portable composition, one native solver + A-owned canonical CAS.
// No UObject, extra FieldStore, extra clock, network transport or GPU proof.
#pragma once
#include "TerrainBoundary32.h"
#include "JointViewportWitness32.h"
#include "Integration/GP020GP030J1.h"
#include "WorldField/ActiveSetA.h"
#include "WorldField/Persistence/F5CommitContract.h"
#include "../GP020Wire/TopologyWire32.h"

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
};
struct JointStep {j::Code code=j::Code::NotReady;bool stepped=false,committed=false,interactive=false;};
class JointRuntime;
class JointBoundary final {
    friend class JointRuntime;
    std::optional<viewport::Receipt> viewportReceipt_;
    uint64_t viewportSerial_=0;
    Coordinator& clock;Session& session;World& w;
    j::IFieldOwner& fieldOwner;j::IRenderOwner& renderOwner;
    j::Root initial;
    std::shared_ptr<const ActiveBundle> active_;
    j::FixtureLimits limits;
    const field::a2::ActiveSet activeSet;
    field::a2::f5::ICommitGate* durability=nullptr;
    uint64_t serial=0;
    j::BoundLease reserved_;
    bool hasReservation()const noexcept{return bool(reserved_);}
    bool reservationPrepared()const noexcept{return reserved_&&durability&&durability->prepared(reserved_);}
    bool reserveDurable(const j::ContentLease& c,const std::optional<j::ActivationId>& replay){
        if(!durability||!durability->deferred()||closed||staging||!c)return false;
        if(reserved_)return reserved_->source==c;
        if(!ready()||clock.structuralOccupied()||clock.admissionPending()||!clock.departures.empty()||c->base!=oldRoot())return false;
        std::vector<Planned> planned;std::vector<Key> retired;
        if(!plan(c,planned,retired))return false;
        const auto lead=active_?durability->leadTicks():0;
        if(w.frame>=UINT64_MAX-lead-1||clock.nextNative()<0||
           uint64_t(clock.nextNative())>uint64_t(INT32_MAX)-lead)return false;
        j::ActivationId id{c->id,w.frame+lead,w.frame+lead+1,clock.nextNative()+int64_t(lead)};
        if(replay){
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
    bool plan(const j::ContentLease& c,std::vector<Planned>& out,std::vector<Key>& retired)const{
        if(!c||!c->base||!c->unboundPreview||c->base!=oldRoot())return false;
        const auto& id=c->id;auto next=c->unboundPreview;
        if(!id.request.world||!id.request.fieldEpoch||id.request.domainEpoch!=w.epoch||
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
        }else if(id.request.id||id.geometryRevision!=1||w.frame!=0)return false;
        if(!activeSet.acceptsRoot(*next,id.request.fieldEpoch)||next->chunks().size()*size_t(next->config().side)*next->config().side>limits.maxCells||
           !Boundary::cellsSafeFor(w,c->base,id.origin,active_?1:0,*next,limits.maxCells))return false;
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
                if(!active_||!material||!material->solid||after!=0)return false;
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
        if(retired.size()!=c->invalidated.size())return false;
        for(auto& r:w.records)if(B2_IS_NON_NULL(r.joint)&&
            (std::find(retired.begin(),retired.end(),r.a)!=retired.end()||std::find(retired.begin(),retired.end(),r.b)!=retired.end()))return false;
        size_t added=std::count_if(out.begin(),out.end(),[](const auto& p){return !p.binding.key.id;});
        if(w.records.size()-retired.size()+added>World::maxRecords||w.high>UINT64_MAX-added||w.revision>UINT64_MAX-added-retired.size())return false;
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
    static bool terrainBound(const tr::ActionState& action)noexcept{
        return std::any_of(action.ticket.plan.targets.begin(),action.ticket.plan.targets.end(),
            [](const auto& target){return target.source==tr::Source::Terrain&&target.valid();});
    }
    j::Code transact(const j::ContentLease& candidate,j::RenderToken& render,int64_t native,std::vector<Event>& events,bool inject,bool& didCommit,const AnchorLoss* loss){
        std::vector<Planned> planned;std::vector<Key> retired;
        if(!clock.departures.empty()||render.owner()!=&renderOwner||render.source()!=candidate||!plan(candidate,planned,retired))return j::Code::Invalid;
        if(loss&&(!exactAnchorLoss(*loss,candidate,retired)||w.revision>UINT64_MAX-retired.size()-planned.size()-1))
            return j::Code::Invalid;
        auto before=snapshot();if(!before)return j::Code::Backpressure;
        const bool deferred=durability&&durability->deferred();
        if(deferred&&(!reserved_||reserved_->source!=candidate||
           reserved_->id!=j::ActivationId{candidate->id,w.frame,w.frame+1,native}||!reservationPrepared()))
            return j::Code::Poisoned;
        auto permit=j::CoordinatorAccess::permit({candidate->id,w.frame,w.frame+1,native},oldRoot(),deferred?serial:++serial);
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
            // A Ref is lease-local, even if a run and native body survive.
            // No old terrain action or terminal stamp may enter the new
            // geometry's history. Until an authenticated continuity proof
            // exists, retire it at the CAS boundary, before any microstep.
            // Stage the state with native changes: rejection restores the
            // complete old intent/drive along with the old solver snapshot.
            std::vector<Key> traversalRetired;
            if(active_)for(auto& i:w.intents){
                if(!i.action||!terrainBound(*i.action))continue;
                if(i.action->ticket.active)traversalRetired.push_back(i.pawn);
                i.action.reset();i.traversal.reset();i.traversalGripLost=false;
                i.relativeSpeedCm=0;i.active=false;i.jumpCm=0;i.jumpThisFrame=false;
            }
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
            // The input queue is changed ONLY after successful CAS. Remove
            // every queued old terrain command (including future frames
            // and not-yet-started offers) and neutralize retired holders.
            // A failed CAS leaves all accepted old inputs intact.
            if(active_)for(auto& [frame,inputs]:clock.inbox){
                (void)frame;
                std::erase_if(inputs,[&](const auto& in){
                    return std::find(traversalRetired.begin(),traversalRetired.end(),in.pawn)!=traversalRetired.end()||
                        (in.traversal&&terrainBound(in.traversal->state));
                });
            }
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
            j::CoordinatorAccess::close(permit);staging=false;return j::Code::Ok;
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
        if(staging||closed||!active_||(durability&&!durability->readyForAdmission()))return {};
        const auto observed=renderOwner.observeCommitted();
        if(observed.code!=j::Code::Ok||!observed.committed||!(*observed.committed==active_->bound->id))return {};
        if(active_->render.evidence==j::RenderEvidence::PortableMock&&observed.evidence==j::RenderEvidence::PortableMock)return active_;
        // A's ResourcesReady is not pixel evidence. The D-owned J2 observer
        // must independently validate a real capture of this exact bound lease.
        if(observed.evidence==j::RenderEvidence::ResourcesReady&&viewportReceipt_&&viewport::matches(*viewportReceipt_,{active_->bound,observed.submittedFrame,observed.styleVersion}))return active_;
        return observed.evidence==j::RenderEvidence::DisplayedFrame&&observed.displayedFrame?active_:nullptr;
    }
private:
    std::optional<viewport::Target> viewportTarget()const noexcept{
        if(!active_||closed||staging||active_->render.evidence!=j::RenderEvidence::ResourcesReady)return {};
        auto o=renderOwner.observeCommitted();
        if(o.code!=j::Code::Ok||o.evidence!=j::RenderEvidence::ResourcesReady||!o.committed||!(*o.committed==active_->bound->id)||!o.submittedFrame)return {};
        return viewport::Target{active_->bound,o.submittedFrame,o.styleVersion};
    }
    bool recordViewport(const viewport::Target& target,uint64_t witnessSerial,uint64_t requestFrame,uint64_t captureFrame,
        uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        auto current=viewportTarget();if(!current||!viewport::same(*current,target)||witnessSerial<=viewportSerial_||requestFrame<=target.submitted||captureFrame<requestFrame)return false;
        auto l=viewport::layout(target.bound,bottom,thickness,half);if(!l)return false;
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
    std::optional<wire::GeometryStamp> geometryStamp()const{
        if(!committed())return {};
        const auto& id=active_->bound->id;const auto& c=id.content;
        return wire::GeometryStamp{c.request.world,c.request.fieldEpoch,c.nextTx,c.job,id.activationTick,c.origin.chunk.x,c.origin.chunk.z,c.digest};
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
                   std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr,bool inject=false,bool neutralWhenHidden=false,const AnchorLoss* loss=nullptr){
        if(!ready()||native!=clock.nextNative()||(clock.attachedOccupied()&&(candidate||render)&&
           !(clock.attachedPending()&&!active_&&w.frame==0&&candidate&&render&&!candidate->id.request.id)&&
           !(loss&&candidate&&render&&exactOwnerForLoss(*loss))))return {j::Code::Invalid};
        j::Code code=j::Code::Pending;bool changed=false;
        try{
            if(candidate&&render){
                auto status=renderOwner.pollReady(*render);
                if(status==j::Code::Ok){
                    code=transact(candidate,*render,native,events,inject,changed,loss);
                    if(!changed){renderOwner.discard(*render);if(!closed)fieldOwner.cancel(candidate->id.request);
                        if(code==j::Code::Pending||code==j::Code::NotReady)code=j::Code::Cancelled;}
                }else if(status!=j::Code::Pending&&status!=j::Code::NotReady){code=status;renderOwner.discard(*render);fieldOwner.cancel(candidate->id.request);}
            }
            if(closed)return {j::Code::Poisoned,false,changed,false};
            if(!active_)return {code,false,false,false};
            if(probes)std::erase_if(*probes,[&](const auto& p){return !w.valid(p.a)||!w.valid(p.b);});
            // A previously admitted command may have been queued before a
            // successful cutover closed the visibility gate. Neutralize ONLY
            // the actual current tick; rejection with old visible field keeps it.
            if(neutralWhenHidden&&!activeForGameplay())clock.inbox.erase(native);
            if(!clock.advance(native,events,samples,probes)){poison();return {j::Code::Poisoned,false,changed,false};}
            return {code,true,changed,bool(activeForGameplay())};
        }catch(...){poison();return {j::Code::Poisoned,false,changed,false};}
    }
};
}
