// Owner-thread runtime composition. One existing world/session/clock.
// A owns canonical field and renderer. This layer has no UE or transport dependency.
#pragma once
#include "JointBoundary32.h"
#include "J3ClientDomain32.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "../GP020Topology/AuthorityReceipt32.h"
#include <chrono>
#include <functional>
namespace d32::terrain {
namespace j3 {class PeerBinding; class Membership;}
class JointRuntime final {
    friend class j3::PeerBinding;
    friend class j3::Membership;
    // One future trusted peer binding per actual runtime epoch; never reset
    // incarnation high-water by reconstructing a portable binding wrapper.
    bool peerBindingClaimed_=false;
    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;
    bool detached_=false,anchorLossPending_=false;
    uint64_t anchorLossRequest_=0;
    topology::Group liveAttachedGroup()const{
        const auto& g=attachedProfile_->group;
        return detached_?*topology::detachedHybrid(g):g;
    }
    // Immutable initial field preparation + owner roster, not a second
    // transaction or clock. Only the existing occupation reserves ownership.
    struct PendingAttached {
        std::shared_ptr<const j3::AttachedAdmission> contract;
        j::ContentLease content;
        j3::Roster roster;
    };
    std::optional<PendingAttached> pendingAttached_;
    using Time=std::chrono::steady_clock;
    std::unique_ptr<j::IFieldOwner> field_;
    std::unique_ptr<j::IRenderOwner> renderer_;
    j::Root initial_;
    field::a2::f5::ICommitGate* durability_=nullptr;
    std::optional<j::ActivationId> replayExpected_;
    std::optional<pwg::gp050::fresh::CheckpointPin> checkpoint_;
    j::BoundLease checkpointBound_;
    std::optional<field::a2::f5::Receipt> compactedReceipt_;
    struct CheckpointEmission {uint64_t frame,recipient;j::Digest digest;};
    mutable std::deque<CheckpointEmission> checkpointEmissions_; // bounded actual emitted authority history
    static constexpr size_t CheckpointEmissionCap=256;
    bool recoveredRemovalClaimed_=false;
    // Local cold-replay caller's explicit work budget. Never from a field
    // packet or client; the default historical pilot scope remains 3600.
    const uint64_t replayTickBudget_;
    j::FixtureLimits limits_;
    const field::a2::ActiveSet activeSet_;
    std::unique_ptr<JointBoundary> boundary_;
    Coordinator* clock_=nullptr;
    std::optional<j::RequestKey> request_;
    j::ContentLease content_;
    std::unique_ptr<j::RenderToken> token_;
    std::function<bool(const j::ContentView&)> verify_;
    Time::time_point deadline_{},displayDeadline_{};
    bool renderReady_=false,failed_=false,waitingDisplay_=false;
    j::Code last_=j::Code::NotReady;
    static constexpr auto Timeout=std::chrono::seconds(15);
    // Only the isolated standalone course may wait through a cold first
    // render. The ordinary timeout and actual pixel/owner gate stay intact.
    const bool stepCourseInitialDisplay_;
    void discard() noexcept{
        if(token_)renderer_->discard(*token_);
        token_.reset();content_.reset();request_.reset();renderReady_=false;anchorLossPending_=false;
    }
    void fail() noexcept{
        if(request_)try{field_->cancel(*request_);}catch(...){}
        discard();failed_=true;last_=j::Code::Poisoned;
        if(boundary_)boundary_->stop();
    }
    j::Code reject(j::Code c){
        if(request_)field_->cancel(*request_);
        discard();last_=c;
        if(!boundary_||boundary_->hasReservation()||!boundary_->committed()||c==j::Code::Poisoned){fail();return last_;}
        return c;
    }
    bool stageNextReplay(){
        if(!durability_||!durability_->replaying()||request_||replayExpected_)return false;
        auto record=durability_->nextReplay();
        if(!record||!record->bound||!record->bound->source)return false;
        const auto& id=record->bound->id;
        // A terrain-only bounded startup replay; never an attached rig, old
        // dynamic player save or arbitrary history/late-join reconstruction.
        // Fail closed on an excessive or differently mapped native timeline.
        if(id.activationTick>replayTickBudget_||(clock_&&id.completedDomainTick<clock_->tick()))return false;
        auto out=field_->stageRecovered(record->bound,id.content.request.domainEpoch,id.content.origin,limits_);
        if(out.code!=j::Code::Pending)return false;
        replayExpected_=id;request_=id.content.request;
        deadline_=Time::now()+Timeout;last_=j::Code::Pending;return true;
    }
public:
    JointRuntime(std::unique_ptr<j::IFieldOwner> f,std::unique_ptr<j::IRenderOwner> r,j::Root initial,
                 std::function<bool(const j::ContentView&)> verify,j::FixtureLimits limits={},field::a2::ActiveSet active=field::a2::ActiveSet::legacy(),field::a2::f5::ICommitGate* gate=nullptr,
                 uint64_t replayTickBudget=3600,bool stepCourseInitialDisplay=false):
        field_(std::move(f)),renderer_(std::move(r)),initial_(std::move(initial)),durability_(gate),replayTickBudget_(replayTickBudget),limits_(limits),activeSet_(std::move(active)),verify_(std::move(verify)),stepCourseInitialDisplay_(stepCourseInitialDisplay){
        if(!field_||!renderer_||!initial_||!verify_||initial_->tick()||initial_->transaction()||
           !replayTickBudget_||replayTickBudget_>uint64_t(INT32_MAX)||(replayTickBudget_!=3600&&!durability_)||
           (stepCourseInitialDisplay_&&(durability_||!activeSet_.isLegacy())))
            throw std::invalid_argument("joint runtime owner");
    }
    ~JointRuntime(){
        if(clock_&&clock_->session.attachedOccupied()&&clock_->session.rigOccupation_->attachedOwner==this){
            // Runtime is destroyed before its referenced clock/session.
            // Terminal old epoch, never transfer or silently drop physical H.
            clock_->session.rigOccupation_->attachedOwner=nullptr;
            fail();
        }
        if(request_)try{field_->cancel(*request_);}catch(...){}discard();
    }
    wire::transport::Profile transportProfile()const noexcept{return activeSet_.isLegacy()?wire::transport::Profile::Legacy:wire::transport::Profile::Scaled;}
    bool healthy()const noexcept{return !failed_&&(!boundary_||boundary_->healthy());}
    j::Code status()const noexcept{return last_;}
    std::optional<j::FieldAccounting> accounting()const noexcept{return field_->accounting();}
    // R4 same-domain dormant restore. No FrameMap or release path is
    // created: an explicit native owner must separately establish admission.
    j::Code stageCompacted(const j::BoundLease& actual,const field::a2::f5::Receipt& witness,
                           const field::a2::j3wire::Identity& id){
        if(!healthy()||boundary_||request_||token_||checkpoint_||compactedReceipt_||!durability_||
           !durability_->compactedReady(actual,witness))return j::Code::NotReady;
        try{
            if(!pwg::gp050::catchup::receiptMatches(actual,witness,id)||!id.generalizedMaterials||
               !verify_(*actual->source))return j::Code::Invalid;
            auto staged=renderer_->stageCheckpoint(actual,initial_);
            if(staged.code!=j::Code::Ok)return staged.code;
            if(!staged.token||staged.token->owner()!=renderer_.get()||staged.token->source()!=actual->source)return j::Code::Invalid;
            compactedReceipt_=witness;checkpointBound_=actual;token_=std::move(staged.token);
            return j::Code::Pending;
        }catch(...){fail();return last_;}
    }
    j::Code compactedStageReady(){
        if(!healthy()||!compactedReceipt_||!checkpointBound_||!token_||boundary_||clock_||
           !durability_->compactedReady(checkpointBound_,*compactedReceipt_))return j::Code::NotReady;
        try{return renderer_->pollReady(*token_);}catch(...){fail();return last_;}
    }
    j::Code installCompacted(Coordinator& clock,bool inject=false){
        if(!healthy()||!compactedReceipt_||!checkpointBound_||!token_||boundary_||clock_||
           clock.tick()||clock.jointRuntimeClaimed_||clock.structuralOccupied()||
           !durability_->compactedReady(checkpointBound_,*compactedReceipt_))return j::Code::NotReady;
        const auto& id=checkpointBound_->id;
        if(clock.epoch!=id.content.request.domainEpoch||id.activationTick==UINT64_MAX||
           clock.nextNative()<0||clock.nextNative()>=INT32_MAX)return j::Code::Invalid;
        try{
            auto code=renderer_->pollReady(*token_);
            if(code==j::Code::Pending||code==j::Code::NotReady)return j::Code::Pending;
            if(code!=j::Code::Ok){fail();return last_;}
            boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_,activeSet_,durability_);
            clock_=&clock;clock.jointRuntimeClaimed_=true;
            code=boundary_->installCheckpoint(checkpointBound_,*token_,{clock.epoch,id.activationTick+1,clock.nextNative(),true},inject);
            if(code!=j::Code::Ok){durability_->abandoned();fail();return code;}
            token_.reset();last_=j::Code::Ok;return last_;
        }catch(...){fail();return last_;}
    }
    j::BoundLease compactedDisplayedBound()const noexcept{
        if(!healthy()||!compactedReceipt_||!boundary_||!durability_)return {};
        if(!durability_->compactedReady(checkpointBound_,*compactedReceipt_)&&
           (!durability_->recoveredHead(checkpointBound_)||
            durability_->publishedReceipt(checkpointBound_)!=*compactedReceipt_))return {};
        auto active=boundary_->displayedBundle();
        return active&&active->checkpoint&&active->checkpoint->sameDomainCompacted&&active->bound==checkpointBound_?active->bound:j::BoundLease{};
    }
    // Explicit R3 path. Exact worker-verified archived pointer + independent
    // supervisor receipt/identity/map. No legacy replay or new Tx.
    j::Code stageCheckpoint(const j::BoundLease& archived,const field::a2::f5::Receipt& receipt,
        const field::a2::j3wire::Identity& old,const pwg::gp050::fresh::Domain& oldDomain,
        const pwg::gp050::fresh::Domain& live,uint64_t domainBase,int64_t nativeBase){
        if(!healthy()||boundary_||request_||token_||checkpoint_||compactedReceipt_||!durability_||
           !durability_->checkpointReady(archived,receipt))return j::Code::NotReady;
        if(!durability_->checkpointScope(oldDomain.session,oldDomain.epoch,live.session,live.epoch,domainBase,nativeBase))
            return j::Code::Invalid;
        try{
            auto pin=pwg::gp050::fresh::CheckpointPin::make(archived,receipt,old,oldDomain,live,domainBase,nativeBase);
            if(!pin||!verify_(*archived->source))return j::Code::Invalid;
            auto staged=renderer_->stageCheckpoint(archived,initial_);
            if(staged.code!=j::Code::Ok)return staged.code;
            if(!staged.token||staged.token->owner()!=renderer_.get()||staged.token->source()!=archived->source)return j::Code::Invalid;
            checkpoint_=std::move(pin);checkpointBound_=archived;token_=std::move(staged.token);
            return j::Code::Pending;
        }catch(...){fail();return last_;}
    }
    // Poll hidden renderer upload before creating the actual native world.
    // No steps and no exposed lease, even when resources are ready.
    j::Code checkpointStageReady(){
        if(!healthy()||!checkpoint_||!checkpointBound_||!token_||boundary_||clock_||
           !durability_->checkpointReady(checkpointBound_,checkpoint_->archivedReceipt))return j::Code::NotReady;
        try{
            const auto code=renderer_->pollReady(*token_);
            if(code==j::Code::Ok||code==j::Code::Pending||code==j::Code::NotReady)return code;
            fail();return last_;
        }catch(...){fail();return last_;}
    }
    j::Code installCheckpoint(Coordinator& clock,bool inject=false){
        if(!healthy()||!checkpoint_||!checkpointBound_||!token_||boundary_||clock_||
           clock.tick()||clock.jointRuntimeClaimed_||clock.structuralOccupied()||
           !durability_->checkpointReady(checkpointBound_,checkpoint_->archivedReceipt))return j::Code::NotReady;
        const auto& map=checkpoint_->liveMap;
        if(clock.epoch!=map.domain().epoch||clock.nextNative()!=map.nativeBase())return j::Code::Invalid;
        try{
            auto code=renderer_->pollReady(*token_);
            if(code==j::Code::Pending||code==j::Code::NotReady)return j::Code::Pending;
            if(code!=j::Code::Ok){fail();return last_;}
            boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_,activeSet_,durability_);
            clock_=&clock;clock.jointRuntimeClaimed_=true;
            code=boundary_->installCheckpoint(checkpointBound_,*token_,{map.domain().epoch,map.domainBase(),map.nativeBase()},inject);
            if(code!=j::Code::Ok){durability_->abandoned();fail();return code;}
            boundary_->checkpointMap_=checkpoint_; // distinct field/native clock, not a release
            token_.reset();last_=j::Code::Ok;return last_;
        }catch(...){fail();return last_;}
    }
    // Diagnostic handoff to the future common native activation barrier.
    // Even exact displayed content is still dormant and cannot advance NP.
    j::BoundLease checkpointDisplayedBound()const noexcept{
        if(!healthy()||!checkpoint_||!boundary_||!durability_||
           (!durability_->checkpointReady(checkpointBound_,checkpoint_->archivedReceipt)&&
            (!durability_->recoveredHead(checkpointBound_)||
             durability_->publishedReceipt(checkpointBound_)!=checkpoint_->archivedReceipt)))return {};
        auto active=boundary_->displayedBundle();
        return active&&active->checkpoint&&active->bound==checkpointBound_?active->bound:j::BoundLease{};
    }
    j::Root checkpointDisplayedRoot()const noexcept{
        auto b=checkpointDisplayedBound();return b?b->finalRoot:j::Root{};
    }
    // Called only by the existing authenticated native owner after the
    // paired dormant presentation report and independent F5 confirmation.
    // The following fixed callback still has to execute a neutral step.
    bool releaseCheckpointNeutral(const pwg::gp050::fresh::Domain& actual,
            const j::BoundLease& expected,int64_t native){
        if(!healthy()||!checkpoint_||!boundary_||!clock_||request_||token_||
           actual!=checkpoint_->liveMap.domain()||expected!=checkpointBound_||
           !boundary_->releaseCheckpointNeutral(*checkpoint_,expected,native))return false;
        checkpoint_.reset();checkpointBound_.reset();return true;
    }
    bool checkpointPairPending()const noexcept{return healthy()&&boundary_&&boundary_->checkpointPairPending_;}
    // Trusted owner must independently match the actual AP-aligned report
    // to an exact previously produced native NP receipt; no RPC can call
    // this directly. Recheck the still-live roster and immutable head here.
    bool completeCheckpointPair(const pwg::gp050::fresh::Domain& actual,
            const j::BoundLease& expected,const wire::Packet& emitted,
            const j3::Roster& roster,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled){
        auto current=bundle();
        if(!checkpointPairPending()||!clock_||!boundary_->checkpointMap_||
           actual!=boundary_->checkpointMap_->liveMap.domain()||!expected||!current||
           expected!=current->bound||!durability_||!durability_->recoveredHead(expected)||
           !clock_->tick()||!clock_->healthy()||clock_->structuralOccupied()||clock_->admissionPending()||
           !clock_->departures.empty()||emitted.seed.epoch!=actual.epoch||
           emitted.seed.nativeOrigin!=clock_->origin()||!emitted.seed.frame||emitted.seed.frame>clock_->tick()||
           emitted.seed.revision!=clock_->session.rev()||emitted.seed.high!=boundary_->w.highWater()||
           emitted.geometry!=boundary_->geometryStamp()||
           !j3::matchesRoster(emitted.seed,roster,emitted.seed.ownPlayer))return false;
        const auto closure=j3::GeometryClosure::deriveVerified(expected,activeSet_,&*boundary_->checkpointMap_);
        if(!closure||!closure->matches(emitted))return false;
        const auto bytes=wire::encode(emitted,wire::Profile::Legacy,transportProfile(),traversal);
        if(!bytes)return false;
        const auto digest=field::a2::j3wire::hash(*bytes);
        if(std::none_of(checkpointEmissions_.begin(),checkpointEmissions_.end(),[&](const auto& e){
            return e.frame==emitted.seed.frame&&e.recipient==emitted.seed.ownPlayer&&e.digest==digest;
        }))return false;
        for(const auto& m:roster)if(!boundary_->w.bindingValid(m.capsule)||
            std::count(clock_->session.members().begin(),clock_->session.members().end(),m.capsule)!=1)return false;
        if(!boundary_->displayedBundle())return false;
        boundary_->checkpointPairPending_=false;checkpointEmissions_.clear();return true;
    }
    bool begin(uint64_t domainEpoch,uint64_t fieldEpoch,j::Origin origin){
        if(failed_||checkpoint_||compactedReceipt_||request_||boundary_||!domainEpoch||!fieldEpoch)return false;
        try{
            if(durability_&&durability_->replaying()){
                if(!stageNextReplay()||replayExpected_->content.request.domainEpoch!=domainEpoch||
                   replayExpected_->content.request.fieldEpoch!=fieldEpoch||replayExpected_->content.origin!=origin){
                    fail();return false;
                }
                return true;
            }
            if(durability_&&!durability_->readyForAdmission()){fail();return false;}
            auto out=field_->beginInitial(domainEpoch,origin,limits_);
            if(out.code!=j::Code::Pending){fail();return false;}
            request_=j::RequestKey{initial_->config().world,fieldEpoch,domainEpoch,0};
            deadline_=Time::now()+Timeout;last_=j::Code::Pending;return true;
        }catch(...){fail();return false;}
    }
    // Game-thread pump: asynchronous work and actual render resources are
    // prepared here, outside the fixed simulation callback. Never waits.
    j::Code pump(const std::function<bool(j::RequestKey)>& beforeDurable={}){
        if(!healthy())return j::Code::Poisoned;
        try{
            if(durability_&&!durability_->pollIO()){fail();return last_;}
            auto present=renderer_->pollRetirement();
            if(present!=j::Code::Ok&&present!=j::Code::Pending&&present!=j::Code::NotReady){fail();return last_;}
            if(waitingDisplay_){
                if(boundary_&&boundary_->activeForGameplay())waitingDisplay_=false;
                else if(Time::now()>=displayDeadline_){fail();return last_;}
            }
            if(!request_&&durability_&&durability_->publicationPending())return j::Code::Pending;
            if(!request_&&durability_&&durability_->replaying()&&!stageNextReplay()){fail();return last_;}
            if(!request_)return present==j::Code::Pending||present==j::Code::NotReady?present:last_;
            if(Time::now()>=deadline_)return reject(j::Code::Cancelled);
            if(!content_){
                auto p=field_->poll(*request_);
                if(p.code==j::Code::Pending||p.code==j::Code::NotReady)return last_=p.code;
                if(p.code!=j::Code::Ok||!p.lease||!(p.lease->id.request==*request_)||!verify_(*p.lease))
                    return reject(p.code==j::Code::Ok?j::Code::Invalid:p.code);
                content_=std::move(p.lease);
            }
            if(!token_){
                auto staged=renderer_->stage(content_);
                if(staged.code==j::Code::Busy||staged.code==j::Code::Pending||staged.code==j::Code::NotReady)return last_=staged.code;
                if(staged.code!=j::Code::Ok||!staged.token||staged.token->owner()!=renderer_.get()||staged.token->source()!=content_)
                    return reject(staged.code==j::Code::Ok?j::Code::Invalid:staged.code);
                token_=std::move(staged.token);
            }
            auto c=renderer_->pollReady(*token_);
            if(c==j::Code::Pending||c==j::Code::NotReady)return last_=c;
            if(c!=j::Code::Ok)return reject(c);
            renderReady_=true;
            if(boundary_&&durability_&&durability_->deferred()){
                // The exact current owner may revoke fresh gameplay work only
                // BEFORE the first durable reservation. Once scheduled, no
                // cancellation or retargeting on a later tick.
                if(!boundary_->hasReservation()&&request_->id&&!durability_->replaying()&&beforeDurable&&!beforeDurable(*request_))
                    return reject(j::Code::Cancelled);
                if(!boundary_->reserveDurable(content_,replayExpected_)){fail();return last_;}
            }
            return last_=j::Code::Ok;
        }catch(...){fail();return last_;}
    }
    j::ContentLease initialContent()const noexcept{return initialReady()?content_:j::ContentLease{};}
    bool initialReady()const noexcept{return healthy()&&!boundary_&&renderReady_&&request_&&request_->id==0&&content_&&token_;}
    bool attach(Coordinator& clock){
        if(checkpoint_||compactedReceipt_||!initialReady()||clock.tick()!=0||clock.jointRuntimeClaimed_||clock.structuralOccupied())return false;
        if(replayExpected_&&replayExpected_->nativeOutputFrame!=clock.nextNative()){fail();return false;}
        try{boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_,activeSet_,durability_);clock_=&clock;clock.jointRuntimeClaimed_=true;
            if(durability_&&durability_->deferred()&&!boundary_->reserveDurable(content_,replayExpected_)){fail();return false;}
            return true;}
        catch(...){fail();return false;}
    }
    // External fixed-step owner must gate STARTUP only, before consuming
    // native frame one. Never pauses already active simulation for disk.
    bool initialStepReady()const noexcept{
        if(checkpoint_||compactedReceipt_||!healthy()||!boundary_)return false;
        if(!durability_||!durability_->deferred())return true;
        if(!boundary_->committed())return boundary_->reservationPrepared();
        // Cold replay has no live player, native NP admission or exposed root.
        // Await the exact historical boundary before consuming its logical tick.
        if(durability_->replaying()){
            if(durability_->publicationPending())return false;
            if(!boundary_->reserved_)return false;
            if(clock_->tick()==boundary_->reserved_->id.completedDomainTick)
                return boundary_->reservationPrepared();
        }
        return true;
    }
    std::shared_ptr<const ActiveBundle> bundle()const noexcept{return !checkpoint_&&!compactedReceipt_&&boundary_&&(!durability_||durability_->readyForAdmission())?boundary_->committed():nullptr;}
    bool interactive()const noexcept{return !pendingAttached_&&boundary_&&(!durability_||durability_->readyForAdmission())&&bool(boundary_->activeForGameplay());}
    // Read-only versioned feature lookup; same gameplay gate as the boundary.
    std::optional<Key> support(const j::FeatureKey& feature,const std::shared_ptr<const ActiveBundle>& lease)const noexcept{
        return healthy()&&boundary_?boundary_->support(feature,lease):std::nullopt;
    }
    // Exact already migrated support only; the general support and
    // interactive gates remain unchanged.
    std::optional<Key> retainedGripSupport(Key pawn,const tr::ActionState& action,
                    const tr::TerrainTargetDescriptor& descriptor)const{
        // Product durable cutover may keep only a proof already minted by
        // the native boundary. No cold replay or legacy F5 admission.
        return healthy()&&boundary_&&(!durability_||(durability_->productViewport()&&
            !durability_->replaying()&&(durability_->readyForAdmission()||durability_->publicationPending())))?
            boundary_->retainedGripSupport(pawn,action,descriptor):std::nullopt;
    }
    // Read-only immutable lease scoped to that exact retained support.
    // Does not open bundle(), interactive(), capture(), or any new action.
    std::shared_ptr<const ActiveBundle> retainedGripBundle(Key pawn,const tr::ActionState& action,
                    const tr::TerrainTargetDescriptor& descriptor)const{
        return retainedGripSupport(pawn,action,descriptor)?boundary_->committed():nullptr;
    }
    bool retainedNativeGrip(Key pawn,const tr::ActionState& state)const{
        return healthy()&&boundary_&&(!durability_||(durability_->productViewport()&&
            !durability_->replaying()&&(durability_->readyForAdmission()||durability_->publicationPending())))&&
            boundary_->retainedNativeGrip(pawn,state);
    }
    // Same exact committed proof as the boundary's retained motor. This is
    // not general publication, interactive admission, or a fresh action.
    std::shared_ptr<const ActiveBundle> retainedNativeGripBundle(Key pawn,const tr::ActionState& state)const{
        return retainedNativeGrip(pawn,state)?boundary_->committed():nullptr;
    }
    // Read only the current native frame of the exact already-held action.
    // Do not expose the pending durable lease via the normal capture gate.
    std::optional<wire::Packet> captureRetainedNativeGrip(Key pawn,const tr::ActionState& state,
                  topology::Registry registry,uint64_t player)const{
        if(!player||!clock_||!retainedNativeGrip(pawn,state))return {};
        const auto m=std::find_if(registry.members.begin(),registry.members.end(),[&](const auto& x){
            return x.player==player&&x.capsule==pawn;});
        if(m==registry.members.end())return {};
        auto packet=captureForNativeFrame(*clock_,clock_->nextNative()-1,std::move(registry),player,wire::TraversalReceipt::Version2Owners);
        if(!packet)return {};
        const auto actual=std::find_if(packet->seed.members.begin(),packet->seed.members.end(),[&](const auto& x){
            return x.player==player&&x.capsule==pawn;});
        return actual!=packet->seed.members.end()&&actual->action&&sameAction(*actual->action,state)?std::move(packet):std::nullopt;
    }
    // J3 authority gate reads the actual already-owned native world; never
    // accepts a second world supplied by a network caller.
    bool ownsClock(const Coordinator& clock)const noexcept{return clock_==&clock;}
    const World* authorityWorld()const noexcept{return !checkpoint_&&!compactedReceipt_&&healthy()&&boundary_&&(!durability_||durability_->readyForAdmission())?&boundary_->w:nullptr;}
    bool busy()const noexcept{return request_.has_value()||(durability_&&durability_->publicationPending());}
    // One recovered authority can seed the removal high-water from the exact
    // observed WAL head, not a received nonce or an arbitrary active root.
    std::optional<uint64_t> claimRecoveredRemovalHighWater(){
        auto active=bundle();
        if(recoveredRemovalClaimed_||!interactive()||busy()||!active||!durability_||
           !durability_->recoveredHead(active->bound)||!active->bound->id.content.request.id)return {};
        recoveredRemovalClaimed_=true;return active->bound->id.content.request.id;
    }
    // A membership boundary wins over an uncommitted terrain edit. No CAS
    // rollback, no geometry revision fabrication. The original intent ledger
    // will observe Aborted and retain its consumed request ID.
    bool cancelForMembership(){
        if(!healthy()||!bundle()||!clock_||clock_->structuralOccupied())return false;
        if(!request_)return true;
        if(!request_->id||boundary_->hasReservation())return false;
        try{
            const auto code=field_->cancel(*request_);
            if(code!=j::Code::Cancelled&&code!=j::Code::Stale){fail();return false;}
            discard();last_=j::Code::Cancelled;return true;
        }catch(...){fail();return false;}
    }
    bool readyForCommit()const noexcept{
        if(!renderReady_||!content_||!token_)return false;
        if(!durability_||!durability_->deferred())return true;
        return boundary_&&boundary_->reserved_&&boundary_->completedFieldTick()==std::optional<uint64_t>(boundary_->reserved_->id.completedDomainTick)&&boundary_->reservationPrepared();
    }
    // Internal solver bookkeeping only. Does not expose a bound lease or
    // authorize replication, support, gameplay, or acknowledgement.
    const std::vector<Key>* nativeCommittedKeys()const noexcept{
        if(!healthy()||!boundary_)return nullptr;
        auto active=boundary_->committed();
        return active?&active->keys:nullptr;
    }
    // An exact accepted display receipt remains valid while the dormant
    // checkpoint waits for the reserved native frame, or for durability.
    // Do not repeatedly submit the same satisfied render target. The
    // boundary's original target accessor still supports explicit negative
    // cutover invalidation and a changed render identity needs new pixels.
    std::optional<viewport::Target> viewportTarget()const noexcept{
        return healthy()&&boundary_&&!boundary_->displayedBundle()?boundary_->viewportTarget():std::nullopt;
    }
    bool recordViewport(const viewport::Target& target,uint64_t serial,uint64_t requestFrame,uint64_t captureFrame,
        uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        return healthy()&&boundary_&&boundary_->recordViewport(target,serial,requestFrame,captureFrame,bottom,thickness,half,plan,pixels);
    }
    // Authority supplies validated player ID, request tick and exact cell
    // stamps; never accepts a remote client geometry packet or mutable root.
    j::Outcome submit(const j::Request& r){
        if(!healthy()||!interactive()||!clock_||!bundle()||!r.authorityPlayer)
            return {j::Code::NotReady,{}};
        const auto fieldTick=boundary_->completedFieldTick();
        const auto domain=boundary_->checkpointMap_?boundary_->checkpointMap_->liveMap.domain().epoch:
            bundle()->bound->id.content.request.domainEpoch;
        if(!fieldTick||r.intentTick>*fieldTick||r.key.domainEpoch!=domain)return {j::Code::NotReady,{}};
        if(clock_->admissionPending()||clock_->structuralOccupied())return {j::Code::Busy,{}};
        try{
            auto result=field_->submit(r);
            if(result.code==j::Code::Pending&&!request_){
                request_=r.key;deadline_=Time::now()+Timeout;last_=j::Code::Pending;
            }
            return result;
        }catch(...){fail();return {last_,{}};}
    }
    // Single authored mount-loss operation. Trusted native caller validates
    // controller identity and exact transaction/tick; cells come from the
    // canonical field, never from a network-supplied geometry payload.
    j::Outcome submitAnchorLoss(uint64_t authorityPlayer,uint64_t baseTx,uint64_t intentTick){
        if(!authorityPlayer||!healthy()||!interactive()||!clock_||!attachedProfile_||detached_||
           pendingAttached_||busy()||waitingDisplay_||clock_->admissionPending()||
           !clock_->departures.empty()||!clock_->attachedOccupied()||clock_->session.rigOccupation_->attachedOwner!=this||
           baseTx!=1||intentTick>clock_->tick()||clock_->tick()-intentTick>30||anchorLossRequest_==UINT64_MAX)
            return {j::Code::NotReady,{}};
        const auto& a=*attachedProfile_;auto active=bundle();
        if(!active||active->bound->id.content.nextTx!=baseTx||support(a.feature,active)!=a.binding.anchorFeature)return {j::Code::Invalid,{}};
        auto root=active->bound->finalRoot;
        if(!activeSet_.accepts(root->config()))return {j::Code::Invalid,{}};
        try{
            j::Request req;req.key=active->bound->id.content.request;req.key.id=++anchorLossRequest_;
            req.authorityPlayer=authorityPlayer;req.intentTick=clock_->tick();req.baseTransaction=baseTx;
            for(float offset:{-.01f,.01f}){
                auto address=field::a2::addressFromLocalCm(root->config(),active->bound->id.content.origin,a.surface.x+offset,a.surface.z+.01f);
                if(!address)return {j::Code::Invalid,{}};
                if(!req.cells.empty()&&req.cells.back().address.chunk==address->chunk&&req.cells.back().address.x==address->x&&req.cells.back().address.z==address->z)continue;
                auto it=root->chunks().find(address->chunk);
                if(it==root->chunks().end()||!root->derivedReady(address->chunk))return {j::Code::Invalid,{}};
                auto material=it->second->at(address->x,address->z);const auto* def=root->registry().find(material);
                if(!def||!def->solid)return {j::Code::Invalid,{}};
                req.cells.push_back({*address,it->second->stamp(),material});
            }
            auto result=field_->submit(req);
            if(result.code==j::Code::Pending){request_=req.key;deadline_=Time::now()+Timeout;last_=j::Code::Pending;anchorLossPending_=true;}
            return result;
        }catch(...){fail();return {j::Code::Poisoned,{}};}
    }
    bool detached()const noexcept{return detached_;}
    bool standaloneStanceReady()const noexcept{
        return healthy()&&interactive()&&clock_&&clock_->session.members().size()==1&&
            !request_&&!attachedProfile_&&!pendingAttached_&&!durability_&&!checkpoint_&&!compactedReceipt_&&
            !clock_->structuralOccupied()&&!clock_->admissionPending()&&clock_->departures.empty();
    }
    JointStep step(int64_t native,std::vector<Event>& events,
                   std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr,bool inject=false,
                   const StaticGripProfile& policy={},const NativeGripPolicy& nativePolicy={},
                   const std::vector<Command>* stance=nullptr){
        if(stance&&!standaloneStanceReady())return {j::Code::NotReady};
        if(checkpoint_||compactedReceipt_)return {j::Code::NotReady};
        if(!healthy()||!boundary_)return {j::Code::Poisoned};
        if(attachedProfile_&&(!clock_->session.attachedOccupied()||
           clock_->session.rigOccupation_->attachedOwner!=this||
           (!detached_&&support(attachedProfile_->feature,bundle())!=attachedProfile_->binding.anchorFeature)||
           (request_&&!anchorLossPending_))){
            fail();return {j::Code::Poisoned};
        }
        if(pendingAttached_){
            if(!clock_->attachedPending()||clock_->session.rigOccupation_->attachedOwner!=this||
               (clock_->tick()==0&&(!readyForCommit()||content_!=pendingAttached_->content))||
               (clock_->tick()>0&&(request_||!bundle()||bundle()->bound->source!=pendingAttached_->content))){
                fail();return {j::Code::Poisoned};
            }
        }
        bool candidate=renderReady_&&content_&&token_;
        const bool replay=durability_&&durability_->replaying();
        if(durability_&&durability_->deferred()){
            if(!initialStepReady())return {j::Code::NotReady};
            if(boundary_->hasReservation()){
                const auto& id=boundary_->reserved_->id;
                const auto completed=boundary_->completedFieldTick();
                if(!completed||*completed>id.completedDomainTick||clock_->structuralOccupied()||
                   clock_->admissionPending()||!clock_->departures.empty()){fail();return {j::Code::Poisoned};}
                if(*completed<id.completedDomainTick)candidate=false;
                else if(!candidate||native!=id.nativeOutputFrame||!boundary_->reservationPrepared()){
                    fail();return {j::Code::Poisoned};
                }
            }else if(candidate)candidate=false; // only pump can reserve/dispatch I/O
        }
        if(replay&&!(durability_&&durability_->publicationPending())){
            if(!replayExpected_||attachedProfile_||pendingAttached_||clock_->structuralOccupied()||
               clock_->tick()>replayExpected_->completedDomainTick){fail();return {j::Code::Poisoned};}
            if(clock_->tick()<replayExpected_->completedDomainTick)candidate=false;
            else if(!candidate||native!=replayExpected_->nativeOutputFrame){fail();return {j::Code::Poisoned};}
            clock_->inbox.erase(native); // no old or current player inputs during replay
        }
        std::optional<JointBoundary::AnchorLoss> loss;
        if(anchorLossPending_&&candidate&&attachedProfile_&&!detached_)
            loss=JointBoundary::AnchorLoss{this,attachedProfile_->feature,attachedProfile_->binding.anchorFeature,
                attachedProfile_->surface,attachedProfile_->group};
        auto result=boundary_->step(native,candidate?content_:j::ContentLease{},candidate?token_.get():nullptr,events,samples,probes,inject,true,loss?&*loss:nullptr,policy,nativePolicy,stance);
        if((replay||boundary_->hasReservation())&&candidate&&!result.committed){fail();return {j::Code::Poisoned};}
        if(result.committed){
            replayExpected_.reset();
            if(loss)detached_=true;
            anchorLossPending_=false;
            token_.reset();content_.reset();request_.reset();renderReady_=false;
            const auto committed=boundary_->committed();
            const bool courseFirst=stepCourseInitialDisplay_&&committed&&committed->bound->id.content.nextTx==1;
            waitingDisplay_=!result.interactive;displayDeadline_=Time::now()+(courseFirst?std::chrono::seconds(60):Timeout);
        }else if(candidate&&result.code!=j::Code::Pending&&result.code!=j::Code::NotReady){
            // JointBoundary already discarded the rejected token; drop only our lease.
            token_.reset();content_.reset();request_.reset();renderReady_=false;anchorLossPending_=false;
            // Negative real-render probe requires fresh evidence of retained old
            // floor, not reuse of the previously accepted viewport receipt.
            if(boundary_->viewportTarget()){
                boundary_->viewportReceipt_.reset();waitingDisplay_=true;displayDeadline_=Time::now()+Timeout;
                result.interactive=false;
            }
        }
        if(pendingAttached_){
            result.interactive=false;
            const auto committed=bundle();
            if(!committed||committed->bound->source!=pendingAttached_->content||
               std::none_of(committed->features.begin(),committed->features.end(),[&](const auto& f){
                   return f.feature==pendingAttached_->contract->feature&&f.key==pendingAttached_->contract->binding.anchorFeature&&
                          boundary_->w.bindingValid(f.key);})){
                fail();return {j::Code::Poisoned};
            }
        }
        if(durability_&&!durability_->readyForAdmission())result.interactive=false;
        last_=result.code;
        if(!result.stepped||!boundary_->healthy()){fail();result.code=j::Code::Poisoned;}
        return result;
    }
    // Current real solver receipt, geometry identity from the committed
    // bundle; never uses hard-coded primitive geometry revision or a fake seed.
private:
    // Owner-side only. CP04's physical retirement remains a boundary
    // operation; do not admit a second clock or loosen generic retirement.
    bool queueAttachedDeparture(Key host,Key remote){
        return healthy()&&interactive()&&attachedProfile_&&!pendingAttached_&&!busy()&&clock_&&
            clock_->queueAttachedRemoteRetire(*this,host,remote);
    }
    std::optional<wire::Packet> captureRaw(topology::Registry registry,uint64_t player,bool nativeOnly=false,
            wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled)const{
        auto active=nativeOnly&&boundary_?boundary_->committed():bundle();if(!active||!clock_||!healthy())return {};
        auto geometry=boundary_->geometryStamp();if(!geometry)return {};
        registry.terrain=active->keys;
        registry.geometryRevision=active->bound->id.content.geometryRevision;
        registry.originId=active->bound->id.content.origin.revision;
        registry.transportProfile=transportProfile();
        topology::ContinuousDomainState steps;
        auto seed=topology::AuthorityReceipt::capture(*clock_,registry,player,wire::hasSteps(traversal)?&steps:nullptr);
        if(!seed)return {};
        wire::Packet p{*geometry,std::move(*seed)};
        if(wire::hasSteps(traversal))p.steps=std::move(steps);
        return p;
    }
public:
    bool verifyGuidedBasinFrame(const Coordinator& owner,int64_t native,Key pawn)const{
        return activeSet_.isGuidedBasinLocal()&&healthy()&&clock_==&owner&&boundary_&&
            !durability_&&!checkpoint_&&!compactedReceipt_&&!attachedProfile_&&!pendingAttached_&&
            boundary_->verifyGuidedBasinFrame(native,pawn);
    }
    std::optional<wire::Packet> capture(topology::Registry registry,uint64_t player,
             wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled)const{
        if(pendingAttached_||attachedProfile_)return {};
        auto p=captureRaw(std::move(registry),player,false,traversal);
        if(!p)return {};
        const auto bytes=wire::encode(*p,wire::Profile::Legacy,transportProfile(),traversal);
        if(!bytes)return {};
        if(checkpointPairPending()){
            const auto digest=field::a2::j3wire::hash(*bytes);
            if(std::none_of(checkpointEmissions_.begin(),checkpointEmissions_.end(),[&](const auto& e){
                return e.frame==p->seed.frame&&e.recipient==player&&e.digest==digest;
            })){
                if(checkpointEmissions_.size()>=CheckpointEmissionCap)checkpointEmissions_.pop_front();
                checkpointEmissions_.push_back({p->seed.frame,player,digest});
            }
        }
        return p;
    }
    // Current native simulation output only. An async F5 commit has already
    // passed the durable WAL + canonical CAS before this read is possible.
    // The public bundle, interactive gate, field transfer and ACK remain
    // closed until the worker has independently observed publication.
    // No cold replay, pending reservation, attached, or foreign clock/frame.
    std::optional<wire::Packet> captureForNativeFrame(const Coordinator& owner,int64_t native,
                         topology::Registry registry,uint64_t player,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled)const{
        if(checkpoint_||compactedReceipt_||!healthy()||!boundary_||clock_!=&owner||!clock_->tick()||
           native!=clock_->nextNative()-1||pendingAttached_||attachedProfile_)return {};
        if(!durability_||durability_->readyForAdmission())return capture(std::move(registry),player,traversal);
        if(!durability_->deferred()||durability_->replaying()||
           !durability_->publicationPending()||!boundary_->committed())return {};
        auto p=captureRaw(std::move(registry),player,true,traversal);
        return p&&wire::encode(*p,wire::Profile::Legacy,transportProfile(),traversal)?p:std::nullopt;
    }
private:
    // BoundView, source, root, chunks and contours are immutable leases.
    // Re-derive canonical bytes and geometry only on a new committed lease.
    // A fresh live receipt and all descriptor/geometry/wire checks below
    // are still required for every recipient and every native tick.
    mutable std::shared_ptr<const j3::GeometryClosure> verifiedGeometry_;
    std::optional<wire::Packet> checkedAttached(topology::Registry registry,uint64_t player,
          const j3::AttachedAdmission& admitted,const j3::Roster& roster)const{
        const auto active=bundle();
        if(!active||(!detached_&&support(admitted.feature,active)!=admitted.binding.anchorFeature))return {};
        auto p=captureRaw(std::move(registry),player);
        if(!p)return {};
        p->assembly=detached_?wire::AssemblyBinding{admitted.binding.generation,{}}:admitted.binding;
        if(!verifiedGeometry_||verifiedGeometry_->bound()!=active->bound){
            verifiedGeometry_.reset();
            verifiedGeometry_=j3::GeometryClosure::deriveVerified(active->bound,activeSet_);
        }
        const auto& geometry=verifiedGeometry_;
        if(!geometry||!admitted.descriptor(*p,roster,player)||!admitted.geometry(*p,*geometry)||
           !wire::encode(*p,wire::Profile::Attached,transportProfile()))return {};
        return p;
    }
public:
    // Trusted owner supplies authored layout and independently selected
    // canonical FeatureKey before the first tick. Existing plan determines
    // exact native segment identity; no guessed key or receipt-derived input.
    bool reserveAttached(j3::AttachedAdmission desired,const j3::Roster& roster,
                         wire::Profile selected,wire::Profile peer){
        if(pendingAttached_||attachedProfile_||!clock_||clock_->tick()!=0||!boundary_||
           !readyForCommit()||!request_||request_->id||!clock_->topologyStable()||
           clock_->nativeOwnerClaimed||clock_->peerOwnerClaimed_||!clock_->inbox.empty()||
           selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer)||
           !desired.semanticFeature||!desired.binding.generation||desired.binding.anchorFeature!=Key{}||
           desired.group.kind!=topology::Assembly::HybridPendulum||!desired.group.id)return false;
        const auto& id=content_->id;
        if(desired.world!=id.request.world||desired.fieldEpoch!=id.request.fieldEpoch||
           desired.domainEpoch!=id.request.domainEpoch||desired.origin!=id.origin.revision||
           desired.feature.fieldEpoch!=desired.fieldEpoch||desired.feature.originRevision!=desired.origin)return false;
        try{
            std::vector<Key> caps;
            for(const auto& r:roster){
                if(!r.player||!r.generation||!boundary_->w.bindingValid(r.capsule))return false;
                caps.push_back(r.capsule);
            }
            std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
            if(roster[0].player==roster[1].player||caps!=clock_->session.members())return false;
            for(size_t n=0;n<3;++n)if(desired.bodies[n].key!=desired.group.bodies[n]||
                !boundary_->w.bindingValid(desired.bodies[n].key))return false;
            for(size_t n=0;n<2;++n)if(desired.joints[n].key!=desired.group.joints[n]||
                !boundary_->w.bindingValid(desired.joints[n].key))return false;
            std::vector<JointBoundary::Planned> plan;std::vector<Key> retired;
            if(!boundary_->plan(content_,plan,retired)||!retired.empty())return false;
            auto at=std::find_if(plan.begin(),plan.end(),[&](const auto& p){return p.binding.feature==desired.feature;});
            if(at==plan.end()||std::count_if(plan.begin(),plan.end(),[&](const auto& p){return p.binding.feature==desired.feature;})!=1)return false;
            const auto a=cm(at->native.shape.segment.point1),b=cm(at->native.shape.segment.point2);
            const auto dx=b.x-a.x,dz=b.z-a.z,len2=dx*dx+dz*dz;
            if(!(len2>0)||!topology::bounded(desired.surface))return false;
            const auto t=((desired.surface.x-a.x)*dx+(desired.surface.z-a.z)*dz)/len2;
            if(t<0||t>1||std::hypot(desired.surface.x-a.x-t*dx,desired.surface.z-a.z-t*dz)>.01f)return false;
            const auto x=desired.bodies[0].pose.p.x-desired.surface.x,z=desired.bodies[0].pose.p.z-desired.surface.z;
            const auto len=std::sqrt(len2),normal=(x*dz-z*dx)/len,tangent=(x*dx+z*dz)/len;
            if(!std::isfinite(normal)||!std::isfinite(tangent)||normal<0||normal>10.f||std::abs(tangent)>.01f)return false;
            desired.binding.anchorFeature={desired.domainEpoch,boundary_->w.highWater()+size_t(at-plan.begin())+1};
            if(desired.fixedContent&&*desired.fixedContent!=id.digest)return false;
            desired.fixedContent=id.digest;
            auto next=std::make_shared<const j3::AttachedAdmission>(std::move(desired));
            pendingAttached_=PendingAttached{next,content_,roster};
            clock_->session.rigOccupation_=Session::StructuralOccupation{nullptr,0,next->binding.generation,
                next->group.id,next->group.bodies,next->group.joints,false,this,true};
            return true;
        }catch(...){return false;}
    }
    const j3::AttachedAdmission* reservedAttached()const noexcept{return pendingAttached_?pendingAttached_->contract.get():nullptr;}
    const j3::AttachedAdmission* selectedAttached()const noexcept{return attachedProfile_?attachedProfile_.get():reservedAttached();}
    bool attachedDisplayReady()const noexcept{return pendingAttached_&&boundary_&&bool(boundary_->activeForGameplay());}
    // No late adoption. A reserved epoch may finish only after actual
    // existing renderer witness and exact actual capture, at the CURRENT
    // completed common frame (not necessarily frame 1).
    bool finalizeAttached(topology::Registry base,uint64_t player,const j3::Roster& roster,std::vector<Event>& events){
        if(!pendingAttached_||attachedProfile_||!clock_||!clock_->attachedPending()||
           clock_->session.rigOccupation_->attachedOwner!=this||busy()||!boundary_->activeForGameplay())return false;
        const auto& p=*pendingAttached_;auto active=bundle();
        if(!active||active->bound->source!=p.content||base.bodies.size()!=roster.size()||
           !base.groups.empty()||!base.joints.empty())return false;
        for(size_t i=0;i<roster.size();++i){
            const auto& a=roster[i];const auto& b=p.roster[i];
            if(a.player!=b.player||a.generation!=b.generation||a.capsule!=b.capsule||
               a.radius!=b.radius||a.half!=b.half||a.mass!=b.mass||
               std::count(base.bodies.begin(),base.bodies.end(),a.capsule)!=1)return false;
        }
        const auto& g=p.contract->group;
        base.bodies.insert(base.bodies.end(),g.bodies.begin(),g.bodies.end());
        base.joints.assign(g.joints.begin(),g.joints.end());base.groups.push_back(g);
        if(!checkedAttached(std::move(base),player,*p.contract,roster))return false;
        try{
            auto confirmed=clock_->session.confirm(clock_->tick());
            // No correction across the startup-neutral history after opening.
            attachedProfile_=p.contract;clock_->session.rigOccupation_->pendingAttached=false;
            pendingAttached_.reset();events.swap(confirmed);return true;
        }catch(...){fail();return false;}
    }
    std::optional<wire::Packet> captureAttached(topology::Registry registry,uint64_t player,
          const j3::Roster& roster,wire::Profile selected,wire::Profile peer)const{
        if(!attachedProfile_||!clock_||!clock_->session.attachedOccupied()||
           clock_->session.rigOccupation_->attachedOwner!=this||
           selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer))return {};
        return checkedAttached(std::move(registry),player,*attachedProfile_,roster);
    }
    wire::Profile selectedProfile()const noexcept{return (attachedProfile_||pendingAttached_)?wire::Profile::Attached:wire::Profile::Legacy;}
    // Local presentation only, never a wire::Packet or NP5 receipt. The
    // original immutable assembly and active canonical field remain owned by
    // this same runtime. Only a genuinely retired peer permits one member.
    std::optional<topology::Seed> captureHostOnlyLocal(topology::Registry base,
            const j3::Participant& host,Key retired)const{
        const auto active=bundle();const auto* w=authorityWorld();
        if(!active||!w||!clock_||!healthy()||!interactive()||!attachedProfile_||pendingAttached_||busy()||
           !clock_->attachedOccupied()||clock_->attachedPending()||clock_->admissionPending()||
           clock_->session.rigOccupation_->attachedOwner!=this||!clock_->departures.empty()||
           host.capsule==retired||retired.epoch!=host.capsule.epoch||w->valid(retired)||
           clock_->session.members().size()!=1||clock_->session.members().front()!=host.capsule||
           clock_->lastUsed().size()!=1||clock_->lastUsed().front().input.pawn!=host.capsule||
           base.bodies.size()!=1||base.bodies.front()!=host.capsule||base.members.size()!=1||
           !base.groups.empty()||!base.joints.empty())return {};
        const auto& c=*attachedProfile_;const auto& id=active->bound->id.content;
        if(id.request.world!=c.world||id.request.fieldEpoch!=c.fieldEpoch||id.request.domainEpoch!=c.domainEpoch||
           id.origin.revision!=c.origin||!c.fixedContent||
           (!detached_&&(id.nextTx!=1||id.digest!=*c.fixedContent||support(c.feature,active)!=c.binding.anchorFeature))||
           (detached_&&id.nextTx!=2)||!boundary_->geometryStamp())return {};
        base.terrain=active->keys;base.geometryRevision=id.geometryRevision;base.originId=id.origin.revision;
        const auto g=liveAttachedGroup();
        for(auto k:g.bodies)if(k.id)base.bodies.push_back(k);
        for(auto k:g.joints)if(k.id)base.joints.push_back(k);
        base.groups.push_back(g);
        base.transportProfile=transportProfile();
        auto local=topology::AuthorityReceipt::capture(*clock_,base,host.player);
        if(!local||local->epoch!=c.domainEpoch||local->frame!=clock_->tick()||local->nativeOrigin!=clock_->origin()||
           local->bodies.size()!=(detached_?3:4)||local->joints.size()!=(detached_?1:2)||local->groups.size()!=1||
           !j3::matchesCapsuleMembers(*local,std::span<const j3::Participant>(&host,1),host.player))return {};
        return local;
    }
    std::optional<wire::Packet> captureSelected(topology::Registry base,uint64_t player,const j3::Roster& roster)const{
        if(pendingAttached_)return {};
        if(!attachedProfile_)return capture(std::move(base),player);
        if(base.bodies.size()!=roster.size()||!base.groups.empty()||!base.joints.empty())return {};
        for(const auto& r:roster)
            if(std::count(base.bodies.begin(),base.bodies.end(),r.capsule)!=1)return {};
        const auto g=liveAttachedGroup();
        for(auto k:g.bodies)if(k.id)base.bodies.push_back(k);
        for(auto k:g.joints)if(k.id)base.joints.push_back(k);
        base.groups.push_back(g);
        return captureAttached(std::move(base),player,roster,selectedProfile(),selectedProfile());
    }
    // Only the finalized Attached fixture may seal the occupied epoch.
    // No new field/renderer, membership or solver is created here.
    bool sealAttachedForFixtureReset(std::vector<Event>& events){
        if(!clock_||!healthy()||!interactive()||!attachedProfile_||pendingAttached_||
           busy()||waitingDisplay_||!clock_->attachedOccupied())return false;
        const auto& occupation=*clock_->session.rigOccupation_;
        const auto& contract=*attachedProfile_;
        if(occupation.attachedOwner!=this||occupation.generation!=contract.binding.generation||
           occupation.sequence!=contract.group.id||occupation.links!=liveAttachedGroup().bodies||
           occupation.joints!=liveAttachedGroup().joints||contract.domainEpoch!=clock_->epoch||
           (!detached_&&support(contract.feature,bundle())!=contract.binding.anchorFeature))return false;
        try{
            std::vector<Event> confirmed;
            if(!clock_->sealAttachedForReset(this,confirmed)){fail();return false;}
            // No old geometry lease, interaction or receipt after sealing.
            boundary_->closed=true;waitingDisplay_=false;last_=j::Code::NotReady;
            events.swap(confirmed);return true;
        }catch(...){fail();return false;}
    }
    bool resumeAttachedReset(uint64_t epoch,int64_t origin,int64_t physical){
        return clock_&&healthy()&&interactive()&&attachedProfile_&&!pendingAttached_&&!busy()&&!waitingDisplay_&&
            clock_->resumeAttachedReset(this,epoch,origin,physical);
    }
    void stop()noexcept{fail();}
};
}
