// Native admission prerequisite for a future authenticated J3 rejoin.
// This is NOT a connection or input admission path. Current UE login stays
// closed after activation; the owner must later atomically bind the new roster,
// removal ledger, actual AST possession, client field and NP resume barrier.
// Only portable changed-risk tests invoke this candidate.
#pragma once
#include "J3Membership32.h"
#include "J3NativeRegistry32.h"
#include "WorldField/ScaledFixtureA.h"
#include "J3RemovalAuthority32.h"
#include "J3AdmissionProjection32.h"
#include "J2OwnerBarrier32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3 {
struct JoinExpectation {
    j::BoundLease bound;
    uint64_t frame=0,revision=0,high=0;
};
enum class JoinResult {Rejected,NativeRejected,Admitted,Poisoned};
enum class JoinExpiry {Inactive,Waiting,Retiring,Poisoned};
// Owner-side context obtained from an authenticated existing install ACK,
// not a new client-asserted player/geometry/pose field or wire protocol.
struct JoinInstallAck {
    RemovalIdentity authenticated;
    uint64_t serial=0,transaction=0;
};
class JoinAdmission final{
    using Clock=std::chrono::steady_clock;
    // Portable future owner policy, not a production UE timeout grant.
    // The full admission has one absolute deadline, never extended by retries.
    static constexpr auto JoinBudget=std::chrono::seconds(30);
    static constexpr uint8_t MaxRetries=2;
    static bool ownsPending(const Membership& m,const RemovalIdentity& id)noexcept{
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return false;
        const auto& p=m.joining_->participant;
        return id.player==p.player&&id.generation==p.generation&&id.capsule==p.capsule;
    }
    static bool inTime(const Membership& m,Clock::time_point now)noexcept{
        return m.phase_==MembershipPhase::Joining&&m.joining_&&now<m.joining_->deadline;
    }
    // Conservative fixed J3 fixture clearance: require a half-centimetre
    // margin (the native penetration threshold) and known resident owners.
    // Test the whole rounded capsule against canonical solid cells, not
    // merely the one-sided contour (which cannot detect deep burial).
    static bool clearField(const j::BoundLease& bound,const PawnAdmission& a){
        auto closure=GeometryClosure::deriveVerified(bound);
        if(!closure)return false;
        const auto& id=bound->id.content;
        const auto& root=bound->finalRoot;
        const auto& cfg=root->config();
        if(cfg.side!=128||cfg.cellCmNumerator!=10||cfg.cellCmDenominator!=1||
           id.origin.chunk!=f::Key{0,0})return false;
        for(int x=-1;x<=0;++x){
            f::Key key{x,0};
            const auto it=root->chunks().find(key);
            if(it==root->chunks().end()||!root->derivedReady(key)||
               std::none_of(bound->source->owners.begin(),bound->source->owners.end(),
                   [&](const auto& owner){return owner.key==key&&owner.owner==it->second->stamp();}))return false;
        }
        const double x=a.position.x,z=a.position.z,h=double(a.halfHeight)-a.radius;
        const double r=double(a.radius)+.5;
        const int64_t loX=int64_t(std::floor((x-r)/10)),hiX=int64_t(std::floor((x+r)/10));
        const int64_t loZ=int64_t(std::floor((z-h-r)/10)),hiZ=int64_t(std::floor((z+h+r)/10));
        // Only the two actual derived owners, never the surrounding halo.
        if(loX< -128||hiX>=128||loZ<0||hiZ>=128||loX>hiX||loZ>hiZ)return false;
        for(int64_t iz=loZ;iz<=hiZ;++iz)for(int64_t ix=loX;ix<=hiX;++ix){
            const double dx=std::max({10*double(ix)-x,0.0,x-10*double(ix+1)});
            const double dz=std::max({10*double(iz)-(z+h),0.0,(z-h)-10*double(iz+1)});
            if(dx*dx+dz*dz>r*r)continue;
            const auto& chunk=root->chunks().at({ix<0?-1:0,0});
            const auto* material=root->registry().find(chunk->at(uint16_t(ix<0?ix+128:ix),uint16_t(iz)));
            if(!material||material->solid)return false;
        }
        return true;
    }
    static std::optional<wire::Packet> currentPair(const Membership& m,const JointRuntime& runtime,const Coordinator& clock,topology::Registry registry){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return {};
        const auto& pending=*m.joining_;const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
        if(!w||!b||!runtime.interactive()||runtime.busy()||!runtime.ownsClock(clock)||!clock.healthy()||
           b->bound!=pending.bound||w->tick()!=clock.tick()||w->tick()<=pending.frame||
           w->rev()!=pending.revision||w->highWater()!=pending.high||
           !clock.admissionPending(pending.participant.capsule)||w->valid(m.remote_.capsule))return {};
        const auto& used=clock.lastUsed();const auto key=pending.participant.capsule;
        const auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==key;});
        if(it==used.end()||!it->missing||it->input!=Input{key,0,0,false})return {};
        auto receipt=runtime.capture(std::move(registry),pending.participant.player);
        if(!receipt||!matchesRoster(receipt->seed,Roster{m.host_,pending.participant},pending.participant.player))return {};
        return receipt;
    }
public:
    static constexpr auto budget()noexcept{return JoinBudget;}
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
    // The existing owner calls this on its actual HostOnly boundary.
    // Product NP9/10 uses scaled Legacy wire, NOT the NP5 Attached wire.
    // No relaxation of the native structural gate or legacy provider path.
    static bool productSlotFree(const Membership& m,const JointRuntime& rt,const Coordinator& clock)noexcept{
        const auto* w=rt.authorityWorld();
        return m.phase_==MembershipPhase::HostOnly&&!m.joining_&&!m.prepared_&&!m.productReserved_&&
            rt.healthy()&&rt.interactive()&&!rt.busy()&&rt.ownsClock(clock)&&clock.healthy()&&
            !clock.structuralOccupied()&&!clock.attachedPending()&&!clock.admissionPending()&&
            !clock.nativeOwnerClaimed&&!clock.peerOwnerClaimed_&&clock.topologyStable()&&
            rt.selectedProfile()==wire::Profile::Legacy&&rt.transportProfile()==wire::transport::Profile::Scaled&&
            w&&w->tick()==clock.tick()&&w->bindingValid(m.host_.capsule)&&!w->valid(m.remote_.capsule);
    }
    template<class Handle> static std::optional<ProductJoinPin> reserveProductLogin(
            Membership& m,const JointRuntime& rt,const Coordinator& clock,
            const NativePeerRegistry<Handle>& native,const PeerConnection& connection,
            const Handle& channel,Clock::time_point now=Clock::now()){
        if(!productSlotFree(m,rt,clock)||!connection.valid()||!channel.valid()||
           connection.epoch!=m.host_.capsule.epoch||
           native.source(connection,channel)!=NativeConnectionSource::DeveloperGrant||
           native.attachment(connection,channel)!=false||m.preparedSerial_>=ProjectionIdMax||
           std::max(m.preparedGeneration_,m.remote_.generation)>=ProjectionIdMax)return {};
        // Burn serial and logical generation now, even on failure before pawn.
        ProductJoinPin pin{connection,++m.preparedSerial_,std::max(m.preparedGeneration_,m.remote_.generation)+1,now+JoinBudget};
        m.preparedGeneration_=pin.generation;m.productReserved_=pin;return pin;
    }
    static bool productReserved(const Membership& m,const ProductJoinPin& p,Clock::time_point now=Clock::now())noexcept{
        return m.productReserved_&&*m.productReserved_==p&&now<p.deadline&&now>=p.deadline-JoinBudget&&
            (m.phase_==MembershipPhase::HostOnly||m.phase_==MembershipPhase::Joining||
             (m.phase_==MembershipPhase::Pair&&m.productPublication_));
    }
    // Bind actual native possession to the SAME reservation. No second
    // reserveAttached call; no snapshot, body, roster or input mutation.
    template<class Handle> static bool bindProductPossession(Membership& m,const ProductJoinPin& pin,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& actual,
            const PeerPossession& proof,Clock::time_point now=Clock::now()){
        if(!productReserved(m,pin,now)||m.phase_!=MembershipPhase::HostOnly||m.productPossession_||
           proof.connection!=pin.connection||native.observe(pin.connection,actual)!=proof||
           native.source(pin.connection,actual.connection)!=NativeConnectionSource::DeveloperGrant)return false;
        m.productPossession_=proof;return true;
    }
    static bool productPossessionMatches(const Membership& m,const ProductJoinPin& p,const PeerPossession& proof,
            Clock::time_point now=Clock::now())noexcept{
        return productReserved(m,p,now)&&m.productPossession_&&*m.productPossession_==proof;
    }
    // The existing Attached-style prepared owner materializes the same
    // pin from actual validated shape/clearance at its current boundary.
    // A new PreparedAdmission is NOT a second reservation: serial and
    // generation are allocated above, deadline unchanged. Content may
    // advance while staging; final owner must independently verify it.
    static bool clearProductSpawn(const j::BoundLease& bound,const PawnAdmission& a){
        if(!bound||!bound->finalRoot||!bound->source||
           !topology::bounded(a.position)||!topology::bounded(a.velocity))return false;
        const auto& root=bound->finalRoot;const auto& cfg=root->config();
        auto fixture=cfg;const auto active=f::a2::scaledfixture::SelectFixture(fixture,cfg.side);
        if(!active||!GeometryClosure::deriveVerified(bound,*active))return false;
        if(cfg.cellCmDenominator!=1||!((cfg.side==128&&cfg.cellCmNumerator==10)||
            (cfg.side==256&&cfg.cellCmNumerator==5)))return false;
        const auto origin=bound->id.content.origin;const double cm=cfg.cellCmNumerator;
        const double x=a.position.x,z=a.position.z,h=double(a.halfHeight)-a.radius,r=double(a.radius)+.5;
        if(!std::isfinite(r)||!std::isfinite(h)||h<1||r<1||r+h>1001)return false;
        const int64_t loX=int64_t(std::floor((x-r)/cm)),hiX=int64_t(std::floor((x+r)/cm));
        const int64_t loZ=int64_t(std::floor((z-h-r)/cm)),hiZ=int64_t(std::floor((z+h+r)/cm));
        if(hiX-loX>401||hiZ-loZ>401)return false;
        auto split=[&](int64_t n){int64_t q=n/cfg.side,v=n%cfg.side;if(v<0){--q;v+=cfg.side;}return std::pair{q,uint16_t(v)};};
        // Fixture has a bounded local origin. Require actual derived owner
        // membership and matching stamp for every touched solid/air cell.
        for(int64_t iz=loZ;iz<=hiZ;++iz)for(int64_t ix=loX;ix<=hiX;++ix){
            const double dx=std::max({cm*double(ix)-x,0.0,x-cm*double(ix+1)});
            const double dz=std::max({cm*double(iz)-(z+h),0.0,(z-h)-cm*double(iz+1)});
            if(dx*dx+dz*dz>r*r)continue;
            const auto [cx,lx]=split(ix);const auto [cz,lz]=split(iz);
            // Bound before adding to origin to avoid signed overflow.
            if(std::abs(cx)>origin.radius||std::abs(cz)>origin.radius||
               origin.chunk.x>INT64_MAX-origin.radius||origin.chunk.x<INT64_MIN+origin.radius||
               origin.chunk.z>INT64_MAX-origin.radius||origin.chunk.z<INT64_MIN+origin.radius)return false;
            const f::Key k{origin.chunk.x+cx,origin.chunk.z+cz};
            const auto it=root->chunks().find(k);
            if(it==root->chunks().end()||!root->derivedReady(k)||
               std::none_of(bound->source->owners.begin(),bound->source->owners.end(),
                   [&](const auto& owner){return owner.key==k&&owner.owner==it->second->stamp();}))return false;
            const auto* material=root->registry().find(it->second->at(lx,lz));
            if(!material||material->solid)return false;
        }
        return true;
    }
    static std::optional<PreparedAdmission> stageProductPrepared(Membership& m,const JointRuntime& rt,
            const Coordinator& clock,const ProductJoinPin& p,const PeerPossession& proof,
            const JoinExpectation& expected,const Participant& observed,const PawnAdmission& actual,Clock::time_point now=Clock::now()){
        const auto* w=rt.authorityWorld();const auto bundle=rt.bundle();
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::HostOnly||m.prepared_||m.joining_||
           !rt.healthy()||!rt.interactive()||rt.busy()||!rt.ownsClock(clock)||!clock.healthy()||
           clock.structuralOccupied()||clock.attachedPending()||clock.admissionPending()||
           !clock.topologyStable()||!w||!bundle||!expected.bound||expected.bound!=bundle->bound||
           expected.frame!=w->tick()||expected.frame!=clock.tick()||expected.revision!=w->rev()||
           expected.high!=w->highWater()||expected.high>=ProjectionCapsuleMax||
           !w->bindingValid(m.host_.capsule)||w->valid(m.remote_.capsule)||
           !observed.player||observed.player==m.host_.player||observed.player>ProjectionIdMax||
           observed.generation!=p.generation||observed.capsule!=Key{p.connection.epoch,expected.high+1}||
           !std::isfinite(observed.radius)||!std::isfinite(observed.half)||!std::isfinite(observed.mass)||
           observed.radius<1||observed.half-observed.radius<1||observed.half>1000||observed.mass<=0||observed.mass>500||
           actual.key!=observed.capsule||actual.radius!=observed.radius||actual.halfHeight!=observed.half||actual.mass!=observed.mass||
           !clearProductSpawn(expected.bound,actual))return {};
        m.prepared_=PreparedAdmission{observed,expected.bound,p.serial,expected.revision,expected.high,p.deadline};
        m.preparedConfirmed_=false;return m.prepared_;
    }
    // Product native admission at the same existing owner boundary.
    // The full content catch-up runs before this call; a changed head
    // invalidates PREPARED without creating a body. The existing grant
    // adapter still owns UE actor quarantine and actual Login rights.
    template<class Handle> static JoinResult admitProductBoundary(
            Membership& m,JointRuntime& rt,Coordinator& clock,RemovalAuthority& removal,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& objects,
            const ProductJoinPin& p,const PeerPossession& proof,const j2owner::ContentPin& cut,
            const j2owner::Scope& scope,const j2owner::C::F::Receipt& published,
            const j2owner::C::Capture& retained,const gp050join::Sender& sender,
            topology::Registry registry,const JoinExpectation& expected,const Participant& actual,
            const PawnAdmission& shape,int64_t nativeFrame,std::vector<Event>& events,
            Clock::time_point now=Clock::now()){
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::HostOnly||
           !m.prepared_||m.joining_||m.preparedConfirmed_||!scope.product||*scope.product!=p||
           scope.possession!=proof||scope.player!=actual.player||scope.capsule!=actual.capsule.id||
           native.observe(p.connection,objects)!=proof||!native.canPublishDeveloper(p.connection,objects)||
           !cut.productReady(scope,expected.bound,published,retained,sender,now)||
           &removal.runtime_!=&rt||rt.selectedProfile()!=wire::Profile::Legacy||
           rt.transportProfile()!=wire::transport::Profile::Scaled||!rt.healthy()||!rt.interactive()||rt.busy()||
           !rt.ownsClock(clock)||!clock.topologyStable()||clock.nativeOwnerClaimed||clock.peerOwnerClaimed_||
           nativeFrame!=clock.nextNative())return JoinResult::Rejected;
        const auto* w=rt.authorityWorld();const auto bundle=rt.bundle();const auto& pin=*m.prepared_;
        if(!w||!bundle||!expected.bound||expected.bound!=bundle->bound||
           expected.frame!=w->tick()||expected.frame!=clock.tick()||
           expected.revision!=w->rev()||expected.high!=w->highWater()||
           expected.high>=ProjectionCapsuleMax||pin.serial!=p.serial||pin.deadline!=p.deadline||
           pin.bound!=expected.bound||pin.revision!=expected.revision||pin.high!=expected.high||
           pin.participant.player!=actual.player||pin.participant.generation!=actual.generation||
           pin.participant.capsule!=actual.capsule||pin.participant.radius!=actual.radius||
           pin.participant.half!=actual.half||pin.participant.mass!=actual.mass||
           actual.generation!=p.generation||actual.capsule!=Key{p.connection.epoch,expected.high+1}||
           shape.key!=actual.capsule||shape.radius!=actual.radius||shape.halfHeight!=actual.half||shape.mass!=actual.mass||
           !w->bindingValid(m.host_.capsule)||w->valid(m.remote_.capsule)||
           !clearProductSpawn(expected.bound,shape))return JoinResult::Rejected;
        auto poison=[&](){m.close();rt.stop();return JoinResult::Poisoned;};
        try{
            if(!removal.reserveJoin(actual,std::move(registry),&p))return JoinResult::Rejected;
            if(!cut.productReady(scope,expected.bound,published,retained,sender,Clock::now())){
                removal.joining_.reset();removal.joiningProduct_.reset();return JoinResult::Rejected;
            }
            TerrainJoinPermit permit(*w,expected.frame,expected.revision,expected.high,shape);
            if(!clock.join(shape,events,&permit)){
                removal.joining_.reset();removal.joiningProduct_.reset();
                return clock.healthy()?JoinResult::NativeRejected:poison();
            }
            if(!w->bindingValid(shape.key)||w->valid(m.remote_.capsule)||w->tick()!=expected.frame||
               w->rev()!=expected.revision+1||w->highWater()!=shape.key.id||
               rt.bundle()->bound!=expected.bound||!clock.admissionPending(shape.key))return poison();
            m.joining_=Membership::PendingJoin{actual,expected.bound,expected.frame,w->rev(),w->highWater(),0,0,0,p.deadline,p.serial};
            m.phase_=MembershipPhase::Joining;return JoinResult::Admitted;
        }catch(...){return poison();}
    }
    // Read-only seal of the first or later completed neutral Joining tick.
    // Do not call ConsumeLiveAtBarrier until B's preflight and native/NP
    // owner commit contract has been integrated. No membership grant here.
    template<class Handle> static std::optional<j2owner::ContentPin::ProductSeal> sealProductJoining(
            const Membership& m,const JointRuntime& rt,const Coordinator& clock,const RemovalAuthority& removal,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& objects,
            const ProductJoinPin& p,const PeerPossession& proof,const j2owner::ContentPin& cut,
            const j2owner::Scope& scope,const j2owner::C::F::Receipt& published,
            const j2owner::C::Capture& retained,const gp050join::Sender& sender,
            const f::a2::ActiveSet& active,const topology::Registry& registry,int64_t nativeFrame,
            wire::TraversalReceipt traversal,Clock::time_point now=Clock::now()){
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::Joining||!m.joining_||
           !scope.product||*scope.product!=p||scope.possession!=proof||native.observe(p.connection,objects)!=proof||
           !native.canPublishDeveloper(p.connection,objects)||&removal.runtime_!=&rt||
           !removal.joining_||!removal.joiningPin(&p)||!rt.ownsClock(clock)||
           !rt.healthy()||!rt.interactive()||rt.busy())return {};
        const auto& pending=*m.joining_;const auto* w=rt.authorityWorld();auto b=rt.bundle();
        if(!w||!b||pending.reservationSerial!=p.serial||pending.bound!=b->bound||
           pending.participant.player!=scope.player||pending.participant.capsule.id!=scope.capsule||
           pending.participant.generation!=p.generation||pending.participant.capsule!=removal.joining_->capsule||
           w->tick()!=clock.tick()||w->tick()<=pending.frame||w->rev()!=pending.revision||w->highWater()!=pending.high||
           w->valid(m.remote_.capsule)||!clock.admissionPending(pending.participant.capsule))return {};
        return cut.sealProduct(scope,b->bound,published,retained,sender,active,clock,*w,nativeFrame,
                               Roster{m.host_,pending.participant},registry,traversal,now);
    }
    // PREPARE: all B serialization before grant consumption and owner
    // commit, at the same completed neutral boundary. No send yet.
    template<class Handle> static std::optional<j2owner::ContentPin::ProductSeal> prepareProductPublication(
            const Membership& m,const JointRuntime& rt,const Coordinator& clock,const RemovalAuthority& removal,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& objects,
            const ProductJoinPin& p,const PeerPossession& proof,const j2owner::ContentPin& cut,
            const j2owner::Scope& scope,const j2owner::C::F::Receipt& published,
            const j2owner::C::Capture& retained,gp050join::Sender& sender,const gp050join::Pin& transport,
            const f::a2::ActiveSet& active,const topology::Registry& registry,int64_t nativeFrame,
            wire::TraversalReceipt traversal,Clock::time_point now=Clock::now()){
        if(m.productPublication_)return {};
        auto seal=sealProductJoining(m,rt,clock,removal,native,objects,p,proof,cut,scope,published,retained,
                                     sender,active,registry,nativeFrame,traversal,now);
        if(!seal||seal->barrier.ready.pin!=transport||
           !sender.prepareBarrier(seal->barrier,seal->checkpoint.authority,published,now))return {};
        return seal;
    }
    // COMMIT: D's existing grant owner invokes this synchronously after
    // exact grant consumption, still at the SAME native boundary. Publish
    // roster+ledger, but KEEP Coordinator admissionPending and quarantine.
    // The AP cannot align before B sends the committed activation.
    template<class Handle> static ProductPublishResult publishProductJoining(
            Membership& m,JointRuntime& rt,Coordinator& clock,RemovalAuthority& removal,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& objects,
            const ProductJoinPin& p,const PeerPossession& proof,const j2owner::ContentPin& cut,
            const j2owner::Scope& scope,const j2owner::C::F::Receipt& published,
            const j2owner::C::Capture& retained,gp050join::Sender& sender,const gp050join::Pin& transport,
            const j2owner::ContentPin::ProductSeal& candidate,const f::a2::ActiveSet& active,
            const topology::Registry& registry,int64_t nativeFrame,wire::TraversalReceipt traversal,
            Clock::time_point now=Clock::now()){
        using Result=ProductPublishResult;
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::Joining||!m.joining_||
           m.productPublication_||!scope.product||*scope.product!=p||scope.possession!=proof||
           native.observe(p.connection,objects)!=proof||!native.canPublishDeveloper(p.connection,objects)||
           &removal.runtime_!=&rt||!rt.ownsClock(clock)||!rt.healthy()||!rt.interactive()||rt.busy()||
           !removal.joining_||!removal.joiningPin(&p))return Result::Rejected;
        const auto pending=*m.joining_;const auto* w=rt.authorityWorld();auto b=rt.bundle();
        const auto incoming=pending.participant;
        if(!w||!b||pending.reservationSerial!=p.serial||pending.bound!=b->bound||
           incoming.player!=scope.player||incoming.generation!=p.generation||incoming.capsule.id!=scope.capsule||
           incoming.capsule!=removal.joining_->capsule||w->valid(m.remote_.capsule)||
           w->tick()!=clock.tick()||w->tick()<=pending.frame||w->rev()!=pending.revision||w->highWater()!=pending.high||
           !clock.admissionPending(incoming.capsule))return Result::Rejected;
        try{
            if(!cut.preparedProduct(scope,b->bound,published,retained,sender,transport,candidate,active,clock,*w,
                                    nativeFrame,Roster{m.host_,incoming},registry,traversal,now)||
               !removal.canPublishProduct(incoming,p))return Result::Rejected;
            // Allocate/copy passive publication witness BEFORE irreversible
            // commit. No fallible work between commit and B notification.
            m.productPublication_.emplace(Membership::ProductPublication{transport,candidate.barrier,&sender,false});
            if(!sender.barrierPrepared(transport,candidate.barrier,published,Clock::now())||
               Clock::now()>=p.deadline){m.productPublication_.reset();return Result::Rejected;}
        }catch(...){m.productPublication_.reset();return Result::Rejected;}
        removal.publishProduct(incoming);
        m.remote_=incoming;m.joining_.reset();m.phase_=MembershipPhase::Pair;
        const auto sent=sender.ownerPublished(transport,&m.productPublication_->barrier,published,Clock::now());
        m.productPublication_->transmitted=sent==gp050join::Result::Accepted;
        return m.productPublication_->transmitted?Result::Published:Result::PublishedRetire;
    }
    // Before native dormant body creation only. If owner already entered
    // Joining use its existing exact retirement, never erase a live body.
    static bool cancelProductLogin(Membership& m,const ProductJoinPin& p)noexcept{
        if(!m.productReserved_||*m.productReserved_!=p||m.phase_!=MembershipPhase::HostOnly||
           m.productPublication_||m.joining_||(m.prepared_&&m.prepared_->serial!=p.serial))return false;
        if(m.prepared_)cancelPrepared(m,p.serial);
        m.productPossession_.reset();m.productReserved_.reset();return true;
    }
    // Actual authenticated AP NP alignment must be matched to the retained
    // authority output by the existing UE owner callback; this function is
    // not an RPC endpoint. Sender byte ACK/READY alone is insufficient.
    // VerifyAlignment must observe the exact pinned native writer and AP
    // receipt (not a client-chosen bool or pose); no live caller yet.
    template<class VerifyAlignment> static bool finishProductLogin(
            Membership& m,JointRuntime& rt,Coordinator& clock,RemovalAuthority& removal,
            const ProductJoinPin& p,const PeerPossession& proof,gp050join::Sender& sender,
            const gp050join::Pin& transport,const gp050join::Barrier& confirmed,int64_t nativeFrame,
            VerifyAlignment&& verifyAlignment,Clock::time_point now=Clock::now()){
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::Pair||m.joining_||
           !m.productPublication_||!m.productPublication_->transmitted||
           m.productPublication_->sender!=&sender||m.productPublication_->transport!=transport||
           m.productPublication_->barrier!=confirmed||confirmed.ready.pin!=transport||
           m.remote_.generation!=p.generation||!rt.ownsClock(clock)||!rt.healthy()||!rt.interactive()||
           rt.busy()||&removal.runtime_!=&rt||!removal.joiningPin(&p)||removal.retired_||removal.joining_||
           !clock.admissionPending(m.remote_.capsule)||nativeFrame!=clock.nextNative())return false;
        const auto b=rt.bundle();const auto* w=rt.authorityWorld();
        if(!b||!w||b->bound->id!=confirmed.ready.content||w->tick()!=clock.tick()||
           w->rev()!=confirmed.rosterRevision||w->tick()<confirmed.domainTick||
           !w->bindingValid(m.host_.capsule)||!w->bindingValid(m.remote_.capsule))return false;
        const auto& used=clock.lastUsed();const auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==m.remote_.capsule;});
        if(used.size()!=2||it==used.end()||!it->missing||it->input!=Input{m.remote_.capsule,0,0,false})return false;
        if(!verifyAlignment(confirmed,m.remote_,nativeFrame)||Clock::now()>=p.deadline||
           !sender.finish(confirmed,Clock::now()))return false;
        // Nothing except the single existing Coordinator may enable input.
        // On failed activation preserve publication marker for retirement.
        if(!clock.activateJoined(m.remote_.capsule))return false;
        removal.joiningProduct_.reset();m.productPublication_.reset();
        m.prepared_.reset();m.preparedConfirmed_=false;m.productPossession_.reset();m.productReserved_.reset();return true;
    }
    // Post-publication timeout/disconnect: same Pair retirement, regardless
    // of Sender failure. Never cancelProductJoining or restore old roster.
    static bool retirePublishedProduct(Membership& m,JointRuntime& rt,Coordinator& clock,
            const ProductJoinPin& p,const PeerPossession& proof){
        if(!m.productPublication_||!m.productReserved_||*m.productReserved_!=p||
           !m.productPossession_||*m.productPossession_!=proof||m.remote_.generation!=p.generation||
           m.phase_!=MembershipPhase::Pair)return false;
        return m.begin(clock,rt,m.remote_.player,m.remote_.generation,m.remote_.capsule);
    }
    static bool finishPublishedProductRetirement(Membership& m,JointRuntime& rt,Coordinator& clock,
            RemovalAuthority& removal,const ProductJoinPin& p,topology::Registry registry){
        if(m.phase_!=MembershipPhase::HostOnly||!m.productPublication_||!m.productReserved_||
           *m.productReserved_!=p||!m.productPossession_||m.remote_.generation!=p.generation||
           &removal.runtime_!=&rt||!rt.ownsClock(clock)||!clock.topologyStable()||
           !removal.joiningPin(&p)||removal.retired_||removal.joining_)return false;
        if(!removal.retire({m.remote_.player,m.remote_.generation,m.remote_.capsule},std::move(registry)))return false;
        m.productPublication_.reset();
        return cancelProductLogin(m,p);
    }
    static bool finishProductRetirement(Membership& m,const ProductJoinPin& p)noexcept{
        if(!m.productReserved_||*m.productReserved_!=p||m.phase_!=MembershipPhase::HostOnly||m.joining_||
           (m.prepared_&&m.prepared_->serial!=p.serial))return false;
        return cancelProductLogin(m,p);
    }
#endif
    // The authoritative caller supplies exact actual actor identity/pose,
    // never a client-asserted transform. This prerequisite has no UE caller.
    static std::optional<JoinExpectation> expect(const JointRuntime& runtime){
        const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
        if(!w||!b||!runtime.interactive()||runtime.busy())return {};
        return JoinExpectation{b->bound,w->tick(),w->rev(),w->highWater()};
    }
    static bool verifyNativeExpectation(const Membership& membership,const JointRuntime& runtime,const Coordinator& clock,
                       topology::Registry registry,const JoinExpectation& expected,const Participant& incoming,const PawnAdmission& a){
        try{
            const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
            const auto& host=membership.host();const auto& retired=membership.remote();
            if(membership.phase()!=MembershipPhase::HostOnly||!w||!b||!runtime.healthy()||
               !runtime.interactive()||runtime.busy()||!clock.topologyStable()||!runtime.ownsClock(clock)||
               expected.bound!=b->bound||expected.frame!=w->tick()||expected.revision!=w->rev()||
               expected.high!=w->highWater()||clock.tick()!=w->tick()||
               !w->bindingValid(host.capsule)||w->valid(retired.capsule)||
               !incoming.player||!incoming.generation||incoming.player==host.player||
               incoming.player!=retired.player||incoming.generation<=retired.generation||
               incoming.capsule!=a.key||a.key.epoch!=host.capsule.epoch||
               expected.high>=UINT64_MAX-1||a.key.id!=expected.high+1||
               incoming.radius!=a.radius||incoming.half!=a.halfHeight||incoming.mass!=a.mass||
               !topology::bounded(a.position)||!topology::bounded(a.velocity)||
               !std::isfinite(a.radius)||!std::isfinite(a.halfHeight)||!std::isfinite(a.mass)||
               a.radius<1||a.halfHeight-a.radius<1||a.halfHeight>1000||a.mass<=0||a.mass>500)return false;
            auto current=runtime.capture(std::move(registry),host.player);
            if(!current||current->seed.frame!=expected.frame||current->seed.revision!=expected.revision||
               current->seed.high!=expected.high||current->seed.nativeOrigin!=clock.origin()||
               !matchesParticipants(current->seed,std::span<const Participant>(&host,1),host.player))return false;
            return clearField(expected.bound,a);
        }catch(...){return false;}
    }
    // A candidate only: the future trusted UE adapter must independently
    // authenticate and bind this exact fresh generation to real PC/PS/pawn.
    // It may not treat a client-supplied ID or this value as authentication.
    static std::optional<Participant> prepareAttachedIdentity(const Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,topology::Registry registry,const JoinExpectation& expected,
            uint64_t actualPlayer,const PawnAdmission& a){
        try{
            const auto* w=runtime.authorityWorld();const auto active=runtime.bundle();
            const auto& host=m.host();const auto& retired=m.remote();
            if(m.phase()!=MembershipPhase::HostOnly||m.joining_||!w||!active||!runtime.ownsClock(clock)||
               !clock.healthy()||!runtime.healthy()||!runtime.interactive()||runtime.busy()||
               runtime.selectedProfile()!=wire::Profile::Attached||!clock.attachedOccupied()||clock.attachedPending()||
               clock.admissionPending()||clock.nativeOwnerClaimed||clock.peerOwnerClaimed_||!clock.departures.empty()||
               expected.bound!=active->bound||expected.frame!=clock.tick()||expected.frame!=w->tick()||
               expected.revision!=w->rev()||expected.high!=w->highWater()||expected.revision>=ProjectionIdMax||
               expected.high>=ProjectionCapsuleMax||std::max(retired.generation,m.preparedGeneration_)>=ProjectionIdMax||
               !actualPlayer||actualPlayer==host.player||actualPlayer>ProjectionIdMax||
               a.key!=Key{host.capsule.epoch,expected.high+1}||!w->bindingValid(host.capsule)||w->valid(retired.capsule)||
               !topology::bounded(a.position)||!topology::bounded(a.velocity)||
               !std::isfinite(a.radius)||!std::isfinite(a.halfHeight)||!std::isfinite(a.mass)||
               a.radius<1||a.halfHeight-a.radius<1||a.halfHeight>1000||a.mass<=0||a.mass>500)return {};
            auto local=runtime.captureHostOnlyLocal(std::move(registry),host,retired.capsule);
            if(!local||!npSeedFits(*local,2)||local->frame!=expected.frame||local->revision!=expected.revision||
               local->high!=expected.high||local->nativeOrigin!=clock.origin()||!clearField(expected.bound,a))return {};
            Participant fresh{actualPlayer,std::max(retired.generation,m.preparedGeneration_)+1,a.key,a.radius,a.halfHeight,a.mass};
            if(!projectAdmission({host.player,host.generation,host.capsule},{fresh.player,fresh.generation,fresh.capsule},
                                 ActorAdmissionStage::Dormant))return {};
            return fresh;
        }catch(...){return {};}
    }
    // A trusted owner calls this after verified actual possession. No
    // member, native body, input, clock or high-water mutation. HostOnly
    // keeps its ordinary local receipt and actual simulation while waiting.
    static std::optional<PreparedAdmission> reserveAttached(Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,topology::Registry registry,const JoinExpectation& expected,
            uint64_t actualPlayer,const PawnAdmission& a,Clock::time_point now=Clock::now()){
        if(m.prepared_||m.productReserved_||m.preparedSerial_>=ProjectionIdMax)return {};
        auto fresh=prepareAttachedIdentity(m,runtime,clock,std::move(registry),expected,actualPlayer,a);
        if(!fresh)return {};
        m.prepared_=PreparedAdmission{*fresh,expected.bound,++m.preparedSerial_,expected.revision,expected.high,now+JoinBudget};
        m.preparedConfirmed_=false;
        return m.prepared_;
    }
    // Canonical FIELD snapshot only, no pair topology/NP5 receipt. The
    // caller must use an authenticated channel independently bound to pin.
    static std::optional<std::vector<uint8_t>> preparedField(const Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,uint64_t serial,Clock::time_point now=Clock::now()){
        const auto* w=runtime.authorityWorld();auto b=runtime.bundle();
        if(m.phase_!=MembershipPhase::HostOnly||!m.prepared_||!w||!b||!runtime.ownsClock(clock)||
           !runtime.interactive()||!clock.healthy()||clock.admissionPending()||
           serial!=m.prepared_->serial||now>=m.prepared_->deadline||
           b->bound!=m.prepared_->bound||w->rev()!=m.prepared_->revision||
           w->highWater()!=m.prepared_->high||w->valid(m.prepared_->participant.capsule))return {};
        return f::a2::J3FieldCodec::encode(b->bound,f::a2::j3wire::Kind::Snapshot);
    }
    // ACK must be mapped by the trusted owner to its stored exact PC/PS/pawn,
    // not to IDs supplied by an untrusted client. Only field PREPARED, not
    // the final CAS/display or NP-ready ACK. No admission here.
    static bool confirmPrepared(Membership& m,const RemovalIdentity& owner,uint64_t serial,
            const j::ActivationId& activation,Clock::time_point now=Clock::now()){
        if(m.phase_!=MembershipPhase::HostOnly||!m.prepared_||m.preparedConfirmed_||
           now>=m.prepared_->deadline||serial!=m.prepared_->serial||!m.prepared_->bound||
           !(activation==m.prepared_->bound->id))return false;
        const auto& p=m.prepared_->participant;
        if(owner.player!=p.player||owner.generation!=p.generation||owner.capsule!=p.capsule)return false;
        m.preparedConfirmed_=true;return true;
    }
    static bool cancelPrepared(Membership& m,uint64_t serial)noexcept{
        if(m.phase_!=MembershipPhase::HostOnly||!m.prepared_||serial!=m.prepared_->serial)return false;
        m.preparedGeneration_=std::max(m.preparedGeneration_,m.prepared_->participant.generation);
        m.prepared_.reset();m.preparedConfirmed_=false;return true;
    }
    static bool expirePrepared(Membership& m,Clock::time_point now=Clock::now())noexcept{
        return m.prepared_&&now>=m.prepared_->deadline&&cancelPrepared(m,m.prepared_->serial);
    }
    // Build a complete genuine native pair candidate without mutating the
    // live host World/Session/Coordinator or advancing any simulation.
    // Reservation + owner-observed pawn is necessary but not a packet.
    static std::optional<wire::Packet> prepareAttachedPairOffer(const Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,topology::Registry registry,const JoinExpectation& expected,
            const PawnAdmission& a,Clock::time_point now=Clock::now()){
        if(!m.prepared_||!m.preparedConfirmed_||m.phase_!=MembershipPhase::HostOnly)return {};
        const auto& pin=*m.prepared_;const auto& fresh=pin.participant;const auto& host=m.host_;
        if(now>=pin.deadline||pin.bound!=expected.bound||pin.revision!=expected.revision||pin.high!=expected.high||
           a.key!=fresh.capsule||a.radius!=fresh.radius||a.halfHeight!=fresh.half||a.mass!=fresh.mass)return {};
        try{
            const auto* live=runtime.authorityWorld();const auto* admitted=runtime.selectedAttached();
            if(!live||!admitted)return {};
            const auto before=live->stateHash();
            auto identity=prepareAttachedIdentity(m,runtime,clock,registry,expected,fresh.player,a);
            if(!identity||identity->player!=fresh.player||identity->generation!=fresh.generation||
               identity->capsule!=fresh.capsule||identity->radius!=fresh.radius||
               identity->half!=fresh.half||identity->mass!=fresh.mass)return {};
            auto local=runtime.captureHostOnlyLocal(std::move(registry),host,m.remote_.capsule);
            if(!local||!npSeedFits(*local,2)||local->frame!=expected.frame||
               local->revision!=expected.revision||local->high!=expected.high||!clearField(pin.bound,a))return {};
            auto native=topology::AuthorityReceipt::detachedHost(clock,*local);
            if(!native)return {};
            // Existing actual native penetration checks and capsule creation
            // against the FULL detached world. Canonical field clearance above
            // is for precisely this geometry/pose, not a bypass of joinPawn.
            TerrainJoinPermit permit(*native,expected.frame,expected.revision,expected.high,a);
            std::vector<Event> ignored;
            if(!native->joinPawn(expected.frame,a,ignored,&permit)||!ignored.empty()||
               native->rev()!=expected.revision+1||native->highWater()!=fresh.capsule.id||
               native->tick()!=expected.frame||!native->bindingValid(fresh.capsule))return {};
            topology::Registry full;
            full.geometryRevision=local->geometryRevision;full.originId=local->originId;
            for(const auto& S:local->segments)full.terrain.push_back(S.key);
            for(const auto& B:local->bodies)full.bodies.push_back(B.key);
            for(const auto& J:local->joints)full.joints.push_back(J.key);
            full.groups=local->groups;full.members=local->members;
            full.bodies.push_back(fresh.capsule);
            full.members.push_back({fresh.player,fresh.generation,fresh.capsule,0,{fresh.capsule,0,0,false},0});
            std::vector<Key> players{host.capsule,fresh.capsule};
            std::sort(players.begin(),players.end(),[](Key x,Key y){return x.id<y.id;});
            auto pair=topology::AuthorityReceipt::captureWorld(*native,full,fresh.player,clock.origin(),players);
            auto closure=GeometryClosure::deriveVerified(pin.bound);
            if(!pair||!closure||!npSeedFits(*pair)||pair->members.size()!=2||pair->bodies.size()!=5||
               pair->frame!=expected.frame||pair->revision!=expected.revision+1||
               pair->high!=fresh.capsule.id)return {};
            wire::Packet p{closure->stamp(),std::move(*pair),admitted->binding};
            const Roster roster{host,fresh};
            if(!admitted->descriptor(p,roster,fresh.player)||!admitted->geometry(p,*closure)||
               !wire::encode(p,wire::Profile::Attached))return {};
            // Detached capture is preparation only. Ensure the source tick
            // and live solver are still precisely the observed HostOnly.
            if(live->stateHash()!=before||clock.tick()!=expected.frame||live->rev()!=expected.revision||
               live->highWater()!=expected.high||live->valid(fresh.capsule)||clock.admissionPending()||
               m.phase_!=MembershipPhase::HostOnly||!m.prepared_||m.prepared_->serial!=pin.serial||
               Clock::now()>=pin.deadline)return {};
            return p;
        }catch(...){return {};}
    }
    // Actual LIVE common-world receipt, never the detached PairOffer.
    // Joining does not grant remote input and the original host remains
    // the same Session/Coordinator member. All ordinary Attached checks.
    static std::optional<wire::Packet> captureAttachedJoining(const Membership& m,const JointRuntime& runtime,
            const Coordinator& clock,topology::Registry registry,uint64_t recipient){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_)return {};
        const auto& p=*m.joining_;const auto* w=runtime.authorityWorld();auto B=runtime.bundle();
        if(!w||!B||!runtime.ownsClock(clock)||!runtime.healthy()||!runtime.interactive()||runtime.busy()||
           runtime.selectedProfile()!=wire::Profile::Attached||!clock.healthy()||!clock.attachedOccupied()||
           clock.attachedPending()||!clock.admissionPending(p.participant.capsule)||B->bound!=p.bound||
           w->tick()!=clock.tick()||w->tick()<=p.frame||w->rev()!=p.revision||w->highWater()!=p.high||
           !w->bindingValid(m.host_.capsule)||!w->bindingValid(p.participant.capsule)||w->valid(m.remote_.capsule)||
           (recipient!=m.host_.player&&recipient!=p.participant.player))return {};
        const auto& used=clock.lastUsed();const auto key=p.participant.capsule;
        const auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==key;});
        if(used.size()!=2||it==used.end()||!it->missing||it->input!=Input{key,0,0,false})return {};
        const Roster roster{m.host_,p.participant};
        auto actual=runtime.captureSelected(std::move(registry),recipient,roster);
        if(!actual||!npSeedFits(actual->seed)||actual->seed.frame!=clock.tick()||
           actual->seed.revision!=p.revision||actual->seed.high!=p.high||actual->seed.nativeOrigin!=clock.origin()||
           !matchesCapsuleMembers(actual->seed,roster,recipient)||!wire::encode(*actual,wire::Profile::Attached))return {};
        return actual;
    }
    // Exact native pending retirement on the existing clock. Caller must
    // prove the original channel/possession is revoked or expired and retain
    // physical UE quarantine through teardown. Serial is server-owned.
    static bool matchesAttachedJoiningReservation(const Membership& m,const RemovalIdentity& id,
            uint64_t serial,const j::BoundLease& bound,uint64_t revision,uint64_t high){
        return serial&&ownsPending(m,id)&&m.joining_->reservationSerial==serial&&
            m.joining_->bound==bound&&m.joining_->revision==revision&&m.joining_->high==high;
    }
    // Actual Attached finalization, not Legacy RemovalAuthority rebind.
    // The caller already owns an exact accepted CP29 aligned report and
    // preallocated adopted transport owner. Re-observe the live packet
    // before consuming the single pending membership at this boundary.
    static bool finalizeAttachedPrepared(Membership& m,JointRuntime& runtime,Coordinator& clock,
            topology::Registry registry,const RemovalIdentity& id,uint64_t serial,
            const j::BoundLease& bound,uint64_t revision,uint64_t high,
            const wire::Packet& witnessed,int64_t nativeFrame){
        if(!inTime(m,Clock::now())||!matchesAttachedJoiningReservation(m,id,serial,bound,revision,high)||
           nativeFrame!=clock.nextNative()||witnessed.seed.frame!=clock.tick()||
           witnessed.seed.ownPlayer!=id.player||witnessed.seed.nativeOrigin!=clock.origin())return false;
        try{
            auto Current=captureAttachedJoining(m,runtime,clock,std::move(registry),id.player);
            if(!Current)return false;
            auto A=wire::encode(*Current,wire::Profile::Attached),B=wire::encode(witnessed,wire::Profile::Attached);
            if(!A||!B||*A!=*B||!inTime(m,Clock::now()))return false;
        }catch(...){return false;}
        const auto p=m.joining_->participant;
        if(!clock.activateJoined(p.capsule))return false;
        // No allocation, rebootstrap, geometry CAS or second solver step
        // after activateJoined. Membership consumption is one-way.
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Pair;
        return true;
    }
    static bool cancelAttachedJoining(Membership& m,JointRuntime& runtime,Coordinator& clock,
            const RemovalIdentity& id,uint64_t serial){
        if(!ownsPending(m,id)||!serial||m.joining_->reservationSerial!=serial||
           !runtime.ownsClock(clock)||runtime.selectedProfile()!=wire::Profile::Attached||
           !runtime.healthy()||!runtime.interactive()||runtime.busy()||!clock.healthy()||
           !clock.attachedOccupied()||clock.attachedPending())return false;
        const auto p=m.joining_->participant;const auto* w=runtime.authorityWorld();
        if(!w||w->tick()!=clock.tick()||w->rev()!=m.joining_->revision||w->highWater()!=m.joining_->high||
           !clock.admissionPending(p.capsule)||!w->bindingValid(m.host_.capsule)||!w->bindingValid(p.capsule)||
           !clock.queueAttachedJoiningRetire(runtime,m.host_.capsule,p.capsule))return false;
        m.before_=clock.tick();m.revision_=w->rev();m.high_=w->highWater();
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Departing;return true;
    }
    // The old immediate path is now gated by the exact PREPARED reservation.
    // The owner must independently re-observe actual possession and shape,
    // at a fresh completed native boundary (host frame may have advanced).
    static JoinResult admitAttachedBoundary(Membership& m,JointRuntime& runtime,Coordinator& clock,
            topology::Registry registry,const JoinExpectation& expected,const Participant& actual,
            const PawnAdmission& a,std::vector<Event>& events,Clock::time_point now=Clock::now()){
        if(!m.prepared_||!m.preparedConfirmed_||m.phase_!=MembershipPhase::HostOnly)return JoinResult::Rejected;
        const auto pin=*m.prepared_;
        if(now>=pin.deadline||pin.bound!=expected.bound||pin.revision!=expected.revision||pin.high!=expected.high||
           pin.participant.player!=actual.player||pin.participant.generation!=actual.generation||
           pin.participant.capsule!=actual.capsule||pin.participant.radius!=actual.radius||
           pin.participant.half!=actual.half||pin.participant.mass!=actual.mass){
            cancelPrepared(m,pin.serial);return JoinResult::Rejected;
        }
        auto fresh=prepareAttachedIdentity(m,runtime,clock,std::move(registry),expected,actual.player,a);
        if(!fresh||fresh->generation!=actual.generation||fresh->capsule!=actual.capsule||
           fresh->radius!=actual.radius||fresh->half!=actual.half||fresh->mass!=actual.mass){
            cancelPrepared(m,pin.serial);return JoinResult::Rejected;
        }
        // Consume once before any native mutation. No second admission on
        // repeated ACK, native rejection or expired reservation.
        cancelPrepared(m,pin.serial);
        const auto* w=runtime.authorityWorld();
        auto poison=[&](){m.close();runtime.stop();return JoinResult::Poisoned;};
        try{
            TerrainJoinPermit permit(*w,expected.frame,expected.revision,expected.high,a);
            if(!clock.joinAttachedRemote(runtime,m.host_.capsule,m.remote_.capsule,a,events,permit))
                return clock.healthy()?JoinResult::NativeRejected:poison();
            if(!w->bindingValid(a.key)||w->valid(m.remote_.capsule)||w->tick()!=expected.frame||
               w->rev()!=expected.revision+1||w->highWater()!=a.key.id||runtime.bundle()->bound!=expected.bound||
               !clock.admissionPending(a.key))return poison();
            m.joining_=Membership::PendingJoin{*fresh,expected.bound,expected.frame,w->rev(),w->highWater(),0,0,0,pin.deadline,pin.serial};
            m.phase_=MembershipPhase::Joining;return JoinResult::Admitted;
        }catch(...){return poison();}
    }
    // Synchronous native boundary ONLY. Never expose a permit or cache it
    // across a step. Ordinary native join still rejects chains. Successful
    // callers must complete a coherent membership/NP handoff before exposing
    // gameplay; existing production fixed-member gates deliberately stay shut.
    static JoinResult admitNativeBoundary(Membership& membership,JointRuntime& runtime,Coordinator& clock,RemovalAuthority& removal,
            topology::Registry registry,const JoinExpectation& expected,const Participant& incoming,const PawnAdmission& a,
            std::vector<Event>& events,Clock::time_point now=Clock::now()){
        if(membership.productReserved_||&removal.runtime_!=&runtime||!verifyNativeExpectation(membership,runtime,clock,registry,expected,incoming,a)||
           !removal.reserveJoin(incoming,std::move(registry)))return JoinResult::Rejected;
        const auto* w=runtime.authorityWorld();
        if(!w)return JoinResult::Rejected;
        TerrainJoinPermit permit(*w,expected.frame,expected.revision,expected.high,a);
        if(!clock.join(a,events,&permit)){
            removal.joining_.reset();return clock.healthy()?JoinResult::NativeRejected:JoinResult::Poisoned;
        }
        if(!w->bindingValid(a.key)||w->valid(membership.remote().capsule)||w->tick()!=expected.frame||
           w->rev()<=expected.revision||w->highWater()!=a.key.id||runtime.bundle()->bound!=expected.bound){
            runtime.stop();return JoinResult::Poisoned;
        }
        // Native existence is not permission to send movement. The common
        // Coordinator marks this exact key dormant, and the old removal
        // authority slot remains retired until finalize().
        membership.joining_=Membership::PendingJoin{incoming,expected.bound,expected.frame,w->rev(),w->highWater(),0,0,0,now+JoinBudget};
        membership.phase_=MembershipPhase::Joining;
        return JoinResult::Admitted;
    }
    // Existing owner transport would use this exact common-frame packet
    // alongside the full snapshot. The current portable prerequisite has no UE RPC
    // caller; the owner transport must authenticate all retry/install requests.
    template<class Prepare> static std::optional<wire::Packet> offerPrepared(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,uint64_t serial,Prepare&& prepare,Clock::time_point now=Clock::now()){
        if(m.productReserved_||!serial||!inTime(m,now)||m.joining_->serial)return {};
        auto receipt=currentPair(m,runtime,clock,std::move(registry));
        if(!receipt||!prepare(*receipt))return {};
        m.joining_->serial=serial;m.joining_->offeredFrame=receipt->seed.frame;return receipt;
    }
    static std::optional<wire::Packet> offer(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,uint64_t serial,Clock::time_point now=Clock::now()){
        return offerPrepared(m,runtime,clock,std::move(registry),serial,[](const wire::Packet&){return true;},now);
    }
    // Explicit recovery of the current uninstalled offer. Old serials cannot
    // activate or reset the budget. The server chooses exactly the next serial.
    // The identity is derived by the future owner channel, never by wire data.
    template<class Prepare> static std::optional<wire::Packet> retryPrepared(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,const RemovalIdentity& authenticated,uint64_t refusedSerial,uint64_t nextSerial,
            Prepare&& prepare,Clock::time_point now=Clock::now()){
        if(m.productReserved_||!inTime(m,now)||!ownsPending(m,authenticated))return {};
        auto& pending=*m.joining_;
        if(!refusedSerial||refusedSerial!=pending.serial||pending.serial==UINT64_MAX||
           nextSerial!=pending.serial+1||pending.retries>=MaxRetries)return {};
        auto receipt=currentPair(m,runtime,clock,std::move(registry));
        if(!receipt||receipt->seed.frame<pending.offeredFrame||!prepare(*receipt))return {};
        ++pending.retries;pending.serial=nextSerial;pending.offeredFrame=receipt->seed.frame;
        return receipt;
    }
    static std::optional<wire::Packet> retryOffer(Membership& m,const JointRuntime& runtime,const Coordinator& clock,
            topology::Registry registry,const RemovalIdentity& authenticated,uint64_t refusedSerial,uint64_t nextSerial,
            Clock::time_point now=Clock::now()){
        return retryPrepared(m,runtime,clock,std::move(registry),authenticated,refusedSerial,nextSerial,
            [](const wire::Packet&){return true;},now);
    }
    // ACK is only authenticated owner-channel pacing evidence. The client
    // still independently requires the measured display and fresh real NP
    // alignment. Preserve the single existing removal ledger and high-water.
    static bool finalize(Membership& m,JointRuntime& runtime,Coordinator& clock,RemovalAuthority& removal,
                         topology::Registry registry,const JoinInstallAck& ack,Clock::time_point now=Clock::now()){
        if(m.productReserved_||!inTime(m,now)||!ownsPending(m,ack.authenticated)||&removal.runtime_!=&runtime)return false;
        const auto p=m.joining_->participant;const auto& id=ack.authenticated;
        if(!m.joining_->serial||ack.serial!=m.joining_->serial||
           ack.transaction!=m.joining_->bound->id.content.nextTx||
           id.player!=p.player||id.generation!=p.generation||id.capsule!=p.capsule)return false;
        auto actual=currentPair(m,runtime,clock,registry);
        if(!actual||actual->seed.frame<m.joining_->offeredFrame)return false;
        if(!removal.rebind(p,std::move(registry)))return false;
        if(!clock.activateJoined(p.capsule)){
            removal.closed_=true;m.close();runtime.stop();return false;
        }
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Pair;return true;
    }
    // Cancellation before activation: retire the dormant native capsule on
    // the same clock, preserve the old removal ledger and advance the logical
    // generation tombstone even though this attempt never became interactive.
private:
    static bool cancelImpl(Membership& m,JointRuntime& runtime,Coordinator& clock,const RemovalIdentity& id){
        if(m.phase_!=MembershipPhase::Joining||!m.joining_||!runtime.ownsClock(clock)||clock.structuralOccupied())return false;
        const auto p=m.joining_->participant;const auto* w=runtime.authorityWorld();
        if(!w||!clock.healthy()||id.player!=p.player||id.generation!=p.generation||id.capsule!=p.capsule||
           !clock.admissionPending(p.capsule)||!w->bindingValid(p.capsule)||!w->bindingValid(m.host_.capsule)||
           !runtime.cancelForMembership()||!clock.queueRetire(p.capsule))return false;
        m.before_=clock.tick();m.revision_=w->rev();m.high_=w->highWater();
        m.remote_=p;m.joining_.reset();m.phase_=MembershipPhase::Departing;return true;
    }
public:
    static bool cancel(Membership& m,JointRuntime& runtime,Coordinator& clock,const RemovalIdentity& id){
        return !m.productReserved_&&cancelImpl(m,runtime,clock,id);
    }
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
    // Exact pin is required even for expired/revoked connections. Cleanup
    // never depends on a live remote actor or a new grant.
    static bool cancelProductJoining(Membership& m,JointRuntime& rt,Coordinator& clock,
            RemovalAuthority& removal,const ProductJoinPin& p,const PeerPossession& proof){
        if(!m.productReserved_||*m.productReserved_!=p||!m.productPossession_||*m.productPossession_!=proof||
           !m.joining_||m.joining_->reservationSerial!=p.serial||&removal.runtime_!=&rt||
           !removal.joining_||!removal.joiningPin(&p))return false;
        const auto& pending=m.joining_->participant;
        if(pending.generation!=p.generation||pending.capsule!=removal.joining_->capsule)return false;
        return cancelImpl(m,rt,clock,{pending.player,pending.generation,pending.capsule});
    }
    // After actual Membership::finish observed retirement on the same
    // clock. Preserve the surviving host's ledger; only free exact slot.
    static bool finishCancelledProductJoining(Membership& m,JointRuntime& rt,Coordinator& clock,
            RemovalAuthority& removal,const ProductJoinPin& p,topology::Registry registry){
        if(m.phase_!=MembershipPhase::HostOnly||m.joining_||!m.productReserved_||*m.productReserved_!=p||
           !m.prepared_||m.prepared_->serial!=p.serial||!m.productPossession_||
           m.remote_.generation!=p.generation||m.remote_.capsule!=m.prepared_->participant.capsule||
           &removal.runtime_!=&rt||!rt.ownsClock(clock)||!clock.topologyStable()||
           !removal.joining_||!removal.joiningPin(&p))return false;
        if(!removal.finishCancelledJoin(m.remote_,std::move(registry),&p))return false;
        return finishProductRetirement(m,p);
    }
#endif
    // Owner watchdog: no peer cooperation needed. It only queues retirement
    // on the existing clock; the normal membership boundary must finish it.
    // A caller must use the runtime's actual Coordinator.
    static JoinExpiry expire(Membership& m,JointRuntime& runtime,Coordinator& clock,Clock::time_point now=Clock::now()){
        if(m.productReserved_||m.phase_!=MembershipPhase::Joining||!m.joining_)return JoinExpiry::Inactive;
        if(!runtime.ownsClock(clock))return JoinExpiry::Poisoned;
        if(now<m.joining_->deadline)return JoinExpiry::Waiting;
        const auto p=m.joining_->participant;
        if(cancel(m,runtime,clock,{p.player,p.generation,p.capsule}))return JoinExpiry::Retiring;
        m.close();runtime.stop();return JoinExpiry::Poisoned;
    }
};
}
