#pragma once
// J2 content/activation pin owned by the EXISTING native membership owner.
// No registry, solver, clock, admission state machine or wire RPC of its own.
// Ready is staging evidence only; the native owner still observes the channel,
// actual quarantine, current world/roster and performs its one membership commit.
#include "J3ClientDomain32.h"
#include "J3PeerIdentity32.h"
#include "J3ProductJoinPin32.h"
#include "J3GP050JoinTransport32.h"
#include "WorldField/GP050/CatchupCheckpoint.h"
namespace d32::terrain::j3::j2owner {
namespace C=pwg::gp050::catchup;
using Clock=std::chrono::steady_clock;
struct Scope {
    C::TransferScope transfer;
    PeerPossession possession; // server-only; never sent on wire
    uint64_t player=0,capsule=0;
    // Legacy CP38 fixture leaves product empty; product binds the independent
    // Membership serial/generation, not the subscription's numeric fields.
    std::optional<ProductJoinPin> product;
    uint64_t generation()const noexcept{return product?product->generation:transfer.generation;}
    bool valid()const noexcept{
        return transfer.valid()&&possession.valid()&&possession.connection.epoch==transfer.domain&&player&&capsule&&
            (!product||(product->connection==possession.connection&&product->serial&&product->generation));
    }
    bool operator==(const Scope&)const=default;
};
// Value result of a real owner capture; not a new codec or an input grant.
// Only existing transport/admission owners may send/consume this.
struct DomainActivationCheckpoint {
    C::TransferScope scope;
    j::ActivationId field;
    std::optional<C::F::Receipt> durable;
    uint64_t frame=0,revision=0,high=0;
    int64_t nativeOrigin=0,nativeOutput=0,nextNative=0;
    wire::Profile profile=wire::Profile::Legacy;
    wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled;
    wire::Bytes authority;
    j::Digest authorityDigest{};
};
class ContentPin final {
    Scope scope_;
    j::BoundLease bound_;
    std::optional<C::F::Receipt> durable_;
    Clock::time_point deadline_;
    const C::Capture* retained_=nullptr; // borrowed exact owner lifetime
    const gp050join::Sender* sender_=nullptr;
    std::optional<gp050join::Ready> ready_;
    ContentPin(Scope s,j::BoundLease b,std::optional<C::F::Receipt> r,Clock::time_point deadline,const C::Capture* retained=nullptr):
        scope_(std::move(s)),bound_(std::move(b)),durable_(std::move(r)),deadline_(deadline),retained_(retained){}
    static bool valid(const Scope& s,const j::BoundLease& b,Clock::time_point deadline,Clock::time_point now){
        if(!s.valid()||!b||!b->source||!b->finalRoot||now>=deadline)return false;
        const auto& a=b->id;const auto& c=a.content;
        return s.transfer.domain==c.request.domainEpoch&&s.transfer.field==c.request.fieldEpoch&&
            c.nextTx&&c.nextTx==b->finalRoot->transaction()&&a.activationTick==b->finalRoot->tick()&&
            c==b->source->id&&a.activationTick&&a.completedDomainTick==a.activationTick-1;
    }
public:
    // Preserve the existing CP17 Attached fixture. Its Tx1-only transport
    // has no generalized durable receipt. This is NOT a product J1B pass.
    static std::optional<ContentPin> legacy(const Scope& s,const j::BoundLease& b,
            const f::a2::ActiveSet& active,Clock::time_point deadline,Clock::time_point now=Clock::now()){
        if(s.product||!active.isLegacy()||!valid(s,b,deadline,now)||b->id.content.nextTx!=1||b->id.content.baseTx)return {};
        return ContentPin(s,b,{},deadline);
    }
    // Called after the existing J1 capture/tail transport reports READY.
    // The receipt and lease MUST also be independently read from the
    // current authoritative publication. No head inference from peer data.
    // The capture remains retained by that same owner until commit/abort.
private:
    static std::optional<ContentPin> capturedImpl(const Scope& s,const C::Capture& capture,
            const C::F::Receipt& ready,const j::BoundLease& actual,const C::F::Receipt& published,
            const C::W::Identity& identity,Clock::time_point deadline,Clock::time_point now=Clock::now()){
        if(!valid(s,actual,deadline,now)||!identity.generalizedMaterials||!identity.valid()||
           (s.product&&(deadline!=s.product->deadline||now<deadline-std::chrono::seconds(30)))||
           !capture.open()||capture.scope()!=s.transfer||!capture.snapshotBytes()||!capture.retainedMinTx()||
           capture.head()!=published||ready!=published||!C::receiptMatches(actual,published,identity)||
           !C::F::encodeWitnessV2(published,*identity.registry))return {};
        if(capture.tail().empty()){
            if(capture.base()!=actual||capture.baseReceipt()!=published)return {};
        }else{
            const auto& tail=capture.tail().back();
            if(tail.after!=published||tail.activation!=actual->id)return {};
        }
        return ContentPin(s,actual,published,deadline,&capture);
    }
public:
    static std::optional<ContentPin> captured(const Scope& s,const C::Capture& capture,
            const C::F::Receipt& ready,const j::BoundLease& actual,const C::F::Receipt& published,
            const C::W::Identity& identity,Clock::time_point deadline,Clock::time_point now=Clock::now()){
        // Product path MUST present actual Sender-accepted READY.
        if(s.product)return {};
        return capturedImpl(s,capture,ready,actual,published,identity,deadline,now);
    }
    // Bridge B's exact READY to the existing owner pin. This is a read-only
    // prerequisite: no native admission or authority is inferred from READY.
    static std::optional<ContentPin> ready(const Scope& s,const C::Capture& capture,
            const gp050join::Sender& sender,const gp050join::Ready& ready,const j::BoundLease& actual,const C::F::Receipt& published,
            const C::W::Identity& identity,Clock::time_point now=Clock::now()){
        if(!actual||!s.product||!sender.usesCapture(capture)||!sender.readyAccepted(ready,published,now)||!ready.pin.matches(identity)||ready.pin.scope!=s.transfer||
           ready.pin.connection!=s.possession.connection||ready.pin.player!=s.player||
           ready.pin.pawnGeneration!=s.generation()||ready.content!=actual->id||
           ready.wireSerial<ready.pin.firstWireSerial)return {};
        auto pin=capturedImpl(s,capture,ready.head,actual,published,identity,s.product->deadline,now);
        if(pin){pin->sender_=&sender;pin->ready_=ready;}
        return pin;
    }
    const Scope& scope()const noexcept{return scope_;}
    const j::BoundLease& bound()const noexcept{return bound_;}
    const std::optional<C::F::Receipt>& receipt()const noexcept{return durable_;}
    // For a later owner tick, not an assertion that the client is live.
    // A changed scope/head/deadline requires ordinary owner cancel/retry.
    bool matchesIdentity(const Scope& actual,const j::BoundLease& current,
            const std::optional<C::F::Receipt>& published)const noexcept{
        return scope_==actual&&bound_==current&&durable_==published;
    }
    bool matches(const Scope& actual,const j::BoundLease& current,
            const std::optional<C::F::Receipt>& published,Clock::time_point now=Clock::now())const noexcept{
        return now<deadline_&&matchesIdentity(actual,current,published);
    }
    // Re-check the actual sender, exact reservation, retained capture and
    // publication at the next owner callback. Not a new state machine.
    bool productReady(const Scope& actual,const j::BoundLease& current,
            const C::F::Receipt& published,const C::Capture& retained,
            const gp050join::Sender& sender,Clock::time_point now=Clock::now())const noexcept{
        return scope_.product&&sender_==&sender&&ready_&&retained_==&retained&&
            retained.open()&&retained.scope()==scope_.transfer&&retained.head()==published&&
            matches(actual,current,published,now)&&sender.usesCapture(retained)&&
            sender.readyAccepted(*ready_,published,now);
    }
    // Read the native receipt from the actual owner registry, not a received
    // topology packet. Exact independent geometry, bodies, poses, action
    // and command ledger. The caller constructs the registry locally.
    static std::optional<wire::Packet> captureNative(const j::BoundLease& bound,
            const f::a2::ActiveSet& active,const Coordinator& clock,const topology::Registry& registry,
            uint64_t recipient,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled){
        try{
            auto closure=GeometryClosure::deriveVerified(bound,active);
            if(!closure||registry.transportProfile!=closure->transportProfile()||
               registry.geometryRevision!=bound->id.content.geometryRevision||
               registry.originId!=bound->id.content.origin.revision)return {};
            auto seed=topology::AuthorityReceipt::capture(clock,registry,recipient);
            if(!seed)return {};
            wire::Packet p{closure->stamp(),std::move(*seed),{}};
            if(!closure->matches(p)||!wire::encode(p,wire::Profile::Legacy,closure->transportProfile(),traversal))return {};
            return p;
        }catch(...){return {};}
    }
private:
    // Same-domain join (no fresh R3 epoch or guessed native anchor).
    // Call once at the final existing native barrier, using the retained
    // actual authority packet and the actual Coordinator/World. All
    // allocations and rejection precede the existing membership consume.
    std::optional<DomainActivationCheckpoint> sealImpl(const Scope& actual,const j::BoundLease& current,
            const std::optional<C::F::Receipt>& published,const j::ActivationId& staged,
            const f::a2::ActiveSet& active,const Coordinator& clock,const World& world,int64_t nativeFrame,
            const Roster& roster,const wire::Packet& packet,wire::Profile profile,
            wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
            const C::Capture* retained=nullptr,Clock::time_point now=Clock::now())const{
        try{
            if(durable_&&(!retained||retained!=retained_||!retained->open()||retained->scope()!=scope_.transfer||
               retained->head()!=*durable_||!retained->snapshotBytes()||!retained->retainedMinTx()))return {};
            if(!matches(actual,current,published,now)||staged!=bound_->id||!clock.healthy()||!world.healthy()||
               !clock.tick()||world.tick()!=clock.tick()||clock.origin()<0||nativeFrame<=0||
               nativeFrame!=clock.nextNative()||nativeFrame>INT32_MAX||clock.origin()>nativeFrame||
               clock.tick()!=uint64_t(nativeFrame-clock.origin())||
               packet.seed.epoch!=scope_.transfer.domain||packet.seed.nativeOrigin!=clock.origin()||
               packet.seed.frame!=clock.tick()||packet.seed.revision!=world.rev()||packet.seed.high!=world.highWater()||
               packet.seed.ownPlayer!=scope_.player)return {};
            // Exact roster is supplied by the existing owner, not inferred
            // from packet members. Both live capsules must still be valid.
            size_t remote=0;
            for(const auto& r:roster){
                if(!world.bindingValid(r.capsule))return {};
                if(r.player==scope_.player){
                    if(r.generation!=scope_.generation()||r.capsule.id!=scope_.capsule||
                       r.capsule.epoch!=scope_.transfer.domain)return {};
                    ++remote;
                }
            }
            if(remote!=1||!matchesCapsuleMembers(packet.seed,roster,scope_.player))return {};
            if(scope_.product){
                const Key pending{scope_.transfer.domain,scope_.capsule};
                const auto& used=clock.lastUsed();
                const auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==pending;});
                if(!clock.admissionPending(pending)||used.size()!=2||it==used.end()||
                   !it->missing||it->input!=Input{pending,0,0,false})return {};
            }
            auto closure=GeometryClosure::deriveVerified(bound_,active);
            if(!closure||!closure->matches(packet))return {};
            auto bytes=wire::encode(packet,profile,closure->transportProfile(),traversal);
            if(!bytes||bytes->empty()||Clock::now()>=deadline_)return {};
            const auto hash=C::W::hash(*bytes);
            return DomainActivationCheckpoint{scope_.transfer,bound_->id,durable_,clock.tick(),world.rev(),
                world.highWater(),clock.origin(),nativeFrame-1,nativeFrame,profile,traversal,std::move(*bytes),hash};
        }catch(...){return {};}
    }
public:
    // Existing Attached owner independently re-captures and compares the
    // complete assembly receipt in finalizeAttachedPrepared. Preserve that
    // path. For a scaled diagnostic, require a locally captured registry.
    std::optional<DomainActivationCheckpoint> seal(const Scope& actual,const j::BoundLease& current,
            const std::optional<C::F::Receipt>& published,const j::ActivationId& staged,
            const f::a2::ActiveSet& active,const Coordinator& clock,const World& world,int64_t nativeFrame,
            const Roster& roster,const wire::Packet& packet,wire::Profile profile,
            wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
            const C::Capture* retained=nullptr,Clock::time_point now=Clock::now(),
            const topology::Registry* ownerRegistry=nullptr)const{
        if(scope_.product)return {}; // cannot use the fixture seal for product
        if(durable_){
            if(!ownerRegistry||profile!=wire::Profile::Legacy)return {};
            auto actualPacket=captureNative(current,active,clock,*ownerRegistry,scope_.player,traversal);
            if(!actualPacket)return {};
            auto a=wire::encode(*actualPacket,profile,ownerRegistry->transportProfile,traversal);
            auto b=wire::encode(packet,profile,ownerRegistry->transportProfile,traversal);
            if(!a||!b||*a!=*b)return {};
        }else if(profile!=wire::Profile::Attached)return {};
        return sealImpl(actual,current,published,staged,active,clock,world,nativeFrame,
                        roster,packet,profile,traversal,retained,now);
    }
    struct ProductSeal {DomainActivationCheckpoint checkpoint;gp050join::Barrier barrier;};
    // After B encoded its activation, the same owner verifies the actual
    // neutral native boundary AGAIN, before publication. No world freeze
    // while transmitting; the prepared candidate only lives this callback.
    bool preparedProduct(const Scope& actual,const j::BoundLease& current,
            const C::F::Receipt& published,const C::Capture& retained,const gp050join::Sender& sender,
            const gp050join::Pin& transport,const ProductSeal& candidate,
            const f::a2::ActiveSet& active,const Coordinator& clock,const World& world,int64_t nativeFrame,
            const Roster& roster,const topology::Registry& registry,
            wire::TraversalReceipt traversal,Clock::time_point now=Clock::now())const{
        if(!scope_.product||!ready_||ready_->pin!=transport||candidate.barrier.ready!=*ready_||
           retained_!=&retained||sender_!=&sender||!sender.usesCapture(retained)||
           !matches(actual,current,published,now)||active.isLegacy()||
           traversal==wire::TraversalReceipt::Version2Owners||
           !sender.barrierPrepared(transport,candidate.barrier,published,now))return false;
        auto packet=captureNative(current,active,clock,registry,scope_.player,traversal);
        if(!packet)return false;
        auto fresh=sealImpl(actual,current,published,ready_->content,active,clock,world,nativeFrame,
                           roster,*packet,wire::Profile::Legacy,traversal,&retained,now);
        if(!fresh)return false;
        const auto& old=candidate.checkpoint;
        return old.scope==fresh->scope&&old.field==fresh->field&&old.durable==fresh->durable&&
           old.frame==fresh->frame&&old.revision==fresh->revision&&old.high==fresh->high&&
           old.nativeOrigin==fresh->nativeOrigin&&old.nativeOutput==fresh->nativeOutput&&old.nextNative==fresh->nextNative&&
           old.profile==fresh->profile&&old.traversal==fresh->traversal&&old.authority==fresh->authority&&
           old.authorityDigest==fresh->authorityDigest&&candidate.barrier.domainTick==fresh->frame&&
           candidate.barrier.rosterRevision==fresh->revision&&candidate.barrier.nativeOutputFrame==fresh->nativeOutput&&
           candidate.barrier.nativeDigest==fresh->authorityDigest;
    }
    // Product owner captures its actual pending member at the completed
    // neutral native tick. No arbitrary packet or caller-chosen digest.
    // Preparation only: D's real grant/NP/membership consume still follows.
    std::optional<ProductSeal> sealProduct(const Scope& actual,const j::BoundLease& current,
            const C::F::Receipt& published,const C::Capture& retained,const gp050join::Sender& sender,
            const f::a2::ActiveSet& active,const Coordinator& clock,const World& world,int64_t nativeFrame,
            const Roster& roster,const topology::Registry& registry,
            wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,Clock::time_point now=Clock::now())const{
        if(!productReady(actual,current,published,retained,sender,now)||active.isLegacy()||
           traversal==wire::TraversalReceipt::Version2Owners)return {}; // distinct native object contract not yet admitted
        auto packet=captureNative(current,active,clock,registry,scope_.player,traversal);
        if(!packet)return {};
        auto checkpoint=sealImpl(actual,current,published,ready_->content,active,clock,world,nativeFrame,
                                 roster,*packet,wire::Profile::Legacy,traversal,&retained,now);
        if(!checkpoint||!productReady(actual,current,published,retained,sender,Clock::now()))return {};
        gp050join::Barrier barrier{*ready_,checkpoint->frame,checkpoint->revision,
                                   checkpoint->nativeOutput,payloadHash(checkpoint->authority)};
        if(!barrier.valid()||barrier.nativeDigest!=checkpoint->authorityDigest)return {};
        return ProductSeal{std::move(*checkpoint),std::move(barrier)};
    }
};
}
