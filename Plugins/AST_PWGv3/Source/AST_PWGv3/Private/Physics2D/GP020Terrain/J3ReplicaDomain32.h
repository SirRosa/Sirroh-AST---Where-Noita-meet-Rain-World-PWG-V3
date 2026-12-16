// D-owned client coordinator. Template permits compiling the D-only seam
// before importing A's reviewed implementation. Concrete instantiation uses
// A::J3ReplicaOwner, A::J1RenderOwner, A::J3FieldCodec::Lease.
#pragma once
#include "J3CutoverReceipt32.h"
#include "J3GP050JoinTransport32.h"
#include "R3ClientCheckpoint32.h"
#include "WorldField/GP050/R3ToolClock.h"
#include "JointBoundary32.h"
#include "WorldField/J3ReplicaOwnerA.h"
namespace d32::terrain::j3 {
template<class ReplicaOwner,class ReplicaRenderer,class VerifiedLease>
class ReplicaDomain final {
    using Clock=std::chrono::steady_clock;
    const uint64_t recipient_;
    const bool productViewport_;
    const f::a2::ActiveSet activeSet_;
    wire::transport::Profile transportProfile()const{return activeSet_.isLegacy()?wire::transport::Profile::Legacy:wire::transport::Profile::Scaled;}
    std::unique_ptr<ReplicaOwner> field_;
    std::unique_ptr<ReplicaRenderer> renderer_;
    std::unique_ptr<ClientDomain> active_,prepared_;
    std::shared_ptr<const GeometryClosure> closure_,stagedClosure_;
    std::unique_ptr<j::RenderToken> token_;
    VerifiedLease verified_;
    wire::Bytes receipt_;
    uint64_t serial_=0,viewportSerial_=0;
    Clock::time_point deadline_{};
    std::optional<viewport::Receipt> display_;
    bool closed_=false,waitingDisplay_=false,allowMock_=false,requireNP_=false,fieldPrepared_=false;
    std::optional<Clock::time_point> preparedLimit_;
    std::unique_ptr<World> preparedTerrain_; // actual static geometry only; never stepped
    bool fieldOnlyCommitted_=false,fieldOnlyPresented_=false;
    R3ClientCheckpoint::Lease checkpoint_; // exact worker result, no NP authorization
    uint8_t checkpointWaitPhase_=0; // transfer -> presented -> neutral; never renew the same phase
    // Retained immutable mapping for successor closures after the R3 pair
    // opens. The archive root/activation themselves never become live IDs.
    std::optional<pwg::gp050::fresh::CheckpointPin> checkpointProjection_;
    // Separate frozen candidate; never the active gameplay owner while
    // PREPARED. The field-only world and display remain untouched.
    std::unique_ptr<ClientDomain> preparedPair_;
    NPResumeBarrier resume_;
    // Same-domain J2 uses the existing replica and NP barrier. This value
    // pins the one authenticated owner activation until actual alignment.
    struct ProductJoinPending {
        gp050join::Barrier barrier;
        uint64_t serial=0;
        Clock::time_point deadline;
    };
    std::optional<ProductJoinPending> productJoin_;
    const std::shared_ptr<gripcutover::IndexOwner> gripIndex_;
    const gripcutover::ProfileLookup gripProfile_;
    std::shared_ptr<traversalwire::Dependencies> stagedGripIndex_;

    void discard()noexcept{
        if(token_)renderer_->discard(*token_);
        token_.reset();if(field_)field_->discard();
        prepared_.reset();stagedClosure_.reset();verified_={};receipt_.clear();stagedGripIndex_.reset();
        fieldPrepared_=false;preparedLimit_.reset();preparedTerrain_.reset();
        fieldOnlyCommitted_=false;fieldOnlyPresented_=false;preparedPair_.reset();checkpoint_.reset();checkpointWaitPhase_=0;checkpointProjection_.reset();productJoin_.reset();
    }
    void close()noexcept{
        discard();closed_=true;waitingDisplay_=false;resume_.suspend();
        if(active_)active_->closeForCutover();
    }
    InstalledField installed()const noexcept{
        InstalledField f;f.closure=closure_;
        if(!field_||!closure_||closed_)return f;
        f.committedRoot=field_->committedRoot();
        auto o=renderer_->observeCommitted();auto b=closure_->bound();
        if(o.code!=j::Code::Ok||!o.committed||*o.committed!=b->id)return f;
        if((allowMock_&&o.evidence==j::RenderEvidence::PortableMock)||
           (o.evidence==j::RenderEvidence::DisplayedFrame&&o.displayedFrame)||
           (o.evidence==j::RenderEvidence::ResourcesReady&&display_&&viewport::matches(*display_,{b,o.submittedFrame,o.styleVersion,productViewport_})))
            f.observedRender=b;
        return f;
    }
public:
    ReplicaDomain(uint64_t recipient,std::unique_ptr<ReplicaRenderer> renderer,bool portableMock=false,bool requireNP=false,
                  std::shared_ptr<const AttachedAdmission> attached={},wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy,f::a2::ActiveSet active=f::a2::ActiveSet::legacy(),
                  wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
                  wire::TraversalReceipt peerTraversal=wire::TraversalReceipt::Disabled,wire::ActionResolver resolve={},
                  std::shared_ptr<gripcutover::IndexOwner> gripIndex={},gripcutover::ProfileLookup gripProfile={},
                   std::shared_ptr<const ObjectAdmission> objects={},bool productViewport=false):
        recipient_(recipient),productViewport_(productViewport),activeSet_(std::move(active)),renderer_(std::move(renderer)),active_(std::make_unique<ClientDomain>(recipient,std::move(attached),selected,peer,transportProfile(),traversal,peerTraversal,std::move(resolve),std::move(objects))),allowMock_(portableMock),requireNP_(requireNP),gripIndex_(std::move(gripIndex)),gripProfile_(std::move(gripProfile)){
        if(!recipient_||!renderer_)throw std::invalid_argument("replica owner");
    }
    ~ReplicaDomain(){discard();}
    bool healthy()const noexcept{return !closed_&&(!field_||field_->healthy());}
    bool busy()const noexcept{return bool(verified_)||waitingDisplay_;}
    bool presentationReady()const noexcept{return healthy()&&!fieldOnlyCommitted_&&!busy()&&active_->ready()&&installed().coherent();}
    bool npAuthorized()const noexcept{return !checkpoint_&&!productJoin_&&(!requireNP_||(closure_&&resume_.allows(closure_->bound()->id.content.nextTx)));}
    bool interactive()const noexcept{return presentationReady()&&npAuthorized();}
    j::Root committedRoot()const noexcept{return field_?field_->committedRoot():j::Root{};}
    std::optional<j::FieldAccounting> accounting()const noexcept{return field_?field_->accounting():std::nullopt;}
    size_t historyBytes()const noexcept{return active_?active_->historyBytes():0;}
    j::BoundLease committedBound()const noexcept{return closure_?closure_->bound():j::BoundLease{};}
    std::optional<uint64_t> toolDomainEpoch()const noexcept{
        return interactive()?pwg::gp050::fresh::toolDomainEpoch(committedBound(),checkpointProjection_?&*checkpointProjection_:nullptr):std::nullopt;
    }
    std::shared_ptr<const GeometryClosure> traversalClosure()const noexcept{
        return interactive()?closure_:nullptr;
    }
    // Existing verified geometry closure; do not rebuild or trust packet
    // geometry solely from its transaction number.
    bool matchesCommittedAuthority(const wire::Packet& packet)const{return healthy()&&closure_&&closure_->matches(packet);}
    bool matchesCommittedAuthority(const wire::Packet& packet,const Roster& roster)const{
        return healthy()&&closure_&&active_->admits(packet,roster,*closure_);
    }
    j::Code inspectField(std::span<const uint8_t> bytes)const noexcept{return !healthy()?j::Code::Poisoned:field_?field_->inspect(bytes):j::Code::Ok;}
    // New network geometry closes the old game path immediately. Receipt may
    // arrive before field bytes. Only one bounded verified transition retained.
    void suspend()noexcept{resume_.suspend();active_->closeForCutover();}
    // Terminal membership owner only: abandon staged work, never rollback a
    // committed field. Existing ordinary v3 suspend/recovery stays unchanged.
    void closeMembership()noexcept{close();}
    // R3 field-only preparation through the SAME replica owner and existing
    // renderer. No wire seed, no second field store, no gameplay or NP.
    j::Code prepareCheckpoint(R3ClientCheckpoint::Lease checkpoint,
            const pwg::gp050::catchup::TransferScope& actualScope,Clock::time_point limit){
        const auto now=Clock::now();
        if(!healthy()||busy()||field_||closure_||checkpoint_||!requireNP_||!productViewport_||
           active_->profile()!=wire::Profile::Legacy||activeSet_.isLegacy()||active_->authority()||
           limit<=now||limit-now>std::chrono::seconds(30)||!checkpoint||
           checkpoint->recipient()!=recipient_||checkpoint->scope()!=actualScope)return j::Code::Invalid;
        try{
            const auto& v=checkpoint->field();const auto& pin=checkpoint->pin();
            auto next=GeometryClosure::deriveVerified(v->bound(),activeSet_,&pin);
            if(!next)return j::Code::Invalid;
            auto terrain=next->prepareCheckpointTerrain(pin);if(!terrain)return j::Code::Invalid;
            field_=ReplicaOwner::create(v,allowMock_,{},activeSet_);
            if(!field_)return j::Code::Invalid;
            auto code=field_->stage(v);
            if(code!=j::Code::Ok){field_.reset();return code;}
            auto render=renderer_->stageReplica(v,field_->expectedLocal());
            if(render.code!=j::Code::Ok||!render.token){
                if(render.token)renderer_->discard(*render.token);
                field_->discard();field_.reset();return render.code==j::Code::Ok?j::Code::Invalid:render.code;
            }
            token_=std::move(render.token);stagedClosure_=std::move(next);verified_=v;
            preparedTerrain_=std::move(terrain);checkpoint_=std::move(checkpoint);
            fieldPrepared_=true;preparedLimit_=limit;deadline_=std::min(limit,now+std::chrono::seconds(10));
            return j::Code::Pending;
        }catch(...){discard();field_.reset();return j::Code::Invalid;}
    }
    // Diagnostic AP witness only, minted from exact staged native records,
    // the real CAS and displayed renderer. No barrier/ACK permission.
    bool checkpointPresented(const R3ClientCheckpoint::Lease& expected,
            const pwg::gp050::catchup::TransferScope& actualScope)const{
        if(!healthy()||!checkpoint_||checkpoint_!=expected||checkpoint_->scope()!=actualScope||
           !fieldOnlyCommitted_||!fieldOnlyPresented_||!preparedLimit_||Clock::now()>=*preparedLimit_||
           !preparedTerrain_||!closure_||!field_||!installed().coherent()||npAuthorized()||active_->authority()||
           closure_->bound()!=checkpoint_->field()->bound())return false;
        try{
            return bool(closure_->proveCheckpointTerrain(*preparedTerrain_,checkpoint_->pin(),[&](const j::FeatureKey& key,f::Run& out){
                return field_->resolveFeature(closure_->bound()->finalRoot,key,out);
            }));
        }catch(...){return false;}
    }
    // Each distinct native phase owns one bounded interval. A completed
    // transfer must not consume the later neutral alignment interval. This
    // changes time accounting only; the same checkpoint/field/owner proof
    // must remain true, and no NP or gameplay permission is granted here.
    std::optional<Clock::time_point> beginCheckpointWait(const R3ClientCheckpoint::Lease& expected,
            const pwg::gp050::catchup::TransferScope& actualScope,bool neutral){
        if(checkpointWaitPhase_!=(neutral?1:0)||!checkpointPresented(expected,actualScope))return {};
        preparedLimit_=Clock::now()+std::chrono::seconds(neutral?15:35);
        ++checkpointWaitPhase_;return preparedLimit_;
    }
    // Only the actual NP call site may stage the aligned candidate after
    // checking the real Mover/native pose and frame. Still no AP gameplay.
    bool stageCheckpointPair(const R3ClientCheckpoint::Lease& expected,
            const pwg::gp050::catchup::TransferScope& actualScope,std::span<const uint8_t> bytes,const Roster& roster){
        if(preparedPair_||!checkpointPresented(expected,actualScope)||bytes.empty()||bytes.size()>active_->receiptCap())return false;
        try{
            auto next=active_->prepareDetachedCheckpoint(bytes,roster,closure_,expected->pin());
            if(!next||next->ready()||!next->authority()||active_->authority()||npAuthorized())return false;
            auto local=installed();local.kind=FieldInstall::Snapshot;
            if(!next->openCutover(roster,local)||!next->alignExact(bytes,roster,local))return false;
            preparedPair_=std::move(next);return true;
        }catch(...){return false;}
    }
    // Separate authenticated host release, followed by another real aligned
    // NP receipt. No new CAS or renderer install; atomically adopt candidate.
    bool commitCheckpointPair(const R3ClientCheckpoint::Lease& expected,
            const pwg::gp050::catchup::TransferScope& actualScope,std::span<const uint8_t> actual,const Roster& roster){
        if(!preparedPair_||!checkpointPresented(expected,actualScope))return false;
        try{
            const auto* staged=preparedPair_->authority();auto p=preparedPair_->decodeReceipt(actual);
            if(!staged||!p||!preparedPair_->admits(*p,roster,*closure_)||
               p->geometry!=staged->geometry||p->seed.epoch!=staged->seed.epoch||
               p->seed.nativeOrigin!=staged->seed.nativeOrigin||p->seed.revision!=staged->seed.revision||
               p->seed.high!=staged->seed.high||p->seed.frame<staged->seed.frame)return false;
            auto local=installed();local.kind=FieldInstall::Snapshot;
            auto barrier=resume_;
            if(!barrier.installed(p->geometry.transaction,staged->seed.frame))return false;
            const auto outcome=preparedPair_->receive(actual,roster,local);
            if(outcome==Receive::Rejected||outcome==Receive::WaitingGeometry||outcome==Receive::NeedSnapshot||
               !preparedPair_->alignExact(actual,roster,local)||
               !barrier.alignedAuthority(p->geometry.transaction,p->seed.frame)){close();return false;}
            checkpointProjection_=expected->pin();
            active_.swap(preparedPair_);preparedPair_.reset();resume_=barrier;
            preparedTerrain_.reset();fieldOnlyCommitted_=false;fieldOnlyPresented_=false;preparedLimit_.reset();checkpoint_.reset();checkpointWaitPhase_=0;
            return interactive();
        }catch(...){return false;}
    }
    // Initial Attached field preparation, before native member admission.
    // Reuse the SAME field owner/render token; no ClientDomain replacement,
    // synthetic physics ReadySet, CAS, gameplay root or NP authorization.
    j::Code prepareAttachedField(VerifiedLease v,const j::ActivationId& expected,Clock::time_point limit){
        const auto now=Clock::now();
        if(!healthy()||busy()||field_||closure_||allowMock_||!requireNP_||
           active_->profile()!=wire::Profile::Attached||limit<=now||limit-now>std::chrono::seconds(30)||
           !v||v->kind()!=f::a2::j3wire::Kind::Snapshot||!v->bound()||!(v->bound()->id==expected))return j::Code::Invalid;
        try{
            auto next=GeometryClosure::deriveVerified(v->bound(),activeSet_);
            if(!next)return j::Code::Invalid;
            auto terrain=next->prepareTerrainOnly();if(!terrain)return j::Code::Invalid;
            field_=ReplicaOwner::create(v,false,{},activeSet_);
            if(!field_)return j::Code::Invalid;
            auto c=field_->stage(v);
            if(c!=j::Code::Ok){field_.reset();return c;}
            auto render=renderer_->stageReplica(v,field_->expectedLocal());
            if(render.code!=j::Code::Ok||!render.token){
                if(render.token)renderer_->discard(*render.token);
                field_->discard();field_.reset();return render.code==j::Code::Ok?j::Code::Invalid:render.code;
            }
            token_=std::move(render.token);stagedClosure_=std::move(next);verified_=std::move(v);
            preparedTerrain_=std::move(terrain);
            fieldPrepared_=true;preparedLimit_=limit;deadline_=std::min(limit,now+std::chrono::seconds(10));
            return j::Code::Pending;
        }catch(...){discard();field_.reset();return j::Code::Invalid;}
    }
    // Only staged native renderer resources and verified terrain version.
    // This is NOT a committed/displayed field or final install ACK.
    bool preparedFieldReady(const j::ActivationId& expected){
        if(!healthy()||checkpoint_||!fieldPrepared_||!preparedLimit_||Clock::now()>=*preparedLimit_||
           Clock::now()>=deadline_||!verified_||!token_||!field_||!stagedClosure_||
           field_->committedRoot()||field_->stagedBound()!=stagedClosure_->bound()||
           !(verified_->bound()->id==expected)||npAuthorized())return false;
        return renderer_->pollReady(*token_)==j::Code::Ok;
    }
    bool preparedFieldPresented(const j::ActivationId& expected){
        if(!healthy()||checkpoint_||!fieldOnlyCommitted_||!fieldOnlyPresented_||!preparedLimit_||
           Clock::now()>=*preparedLimit_||!preparedTerrain_||!closure_||!field_||
           !(closure_->bound()->id==expected)||!installed().coherent()||npAuthorized()||active_->authority())return false;
        try{
            return bool(closure_->proveTerrainOnly(*preparedTerrain_,[&](const j::FeatureKey& key,f::Run& out){
                return field_->resolveFeature(closure_->bound()->finalRoot,key,out);
            }));
        }catch(...){return false;}
    }
    // Actual full Attached receipt, same verified field. Construct a
    // frozen replacement using the unchanged descriptor/native reconstruction
    // checks. No active pointer move, no openCutover, no NP watermark.
    bool stagePreparedPair(VerifiedLease v,std::span<const uint8_t> bytes,const Roster& roster){
        if(preparedPair_||!v||!v->bound()||!closure_||v->bound()!=closure_->bound()||
           !preparedFieldPresented(v->bound()->id)||bytes.empty()||bytes.size()>active_->receiptCap())return false;
        try{
            auto p=active_->decodeReceipt(bytes);
            if(!p||!active_->admits(*p,roster,*closure_))return false;
            auto next=active_->prepareDetachedInitial(bytes,roster,closure_);
            if(!next||next->ready()||!next->authority()||active_->authority()||npAuthorized())return false;
            preparedPair_=std::move(next);return true;
        }catch(...){return false;}
    }
    // Called only by the prepared owner's commit gate AFTER a separate
    // server commit authorization and actual authoritative NP/native
    // alignment observation. Recheck candidate and real boundary packet.
    bool commitPreparedPair(std::span<const uint8_t> actual,const Roster& roster){
        if(!preparedPair_||!closure_||!preparedFieldPresented(closure_->bound()->id))return false;
        try{
            const auto* staged=preparedPair_->authority();auto p=preparedPair_->decodeReceipt(actual);
            if(!staged||!p||!preparedPair_->admits(*p,roster,*closure_)||
               p->geometry!=staged->geometry||p->assembly!=staged->assembly||
               p->seed.epoch!=staged->seed.epoch||p->seed.revision!=staged->seed.revision||
               p->seed.high!=staged->seed.high||p->seed.nativeOrigin!=staged->seed.nativeOrigin||
               p->seed.frame<staged->seed.frame)return false;
            // Do not install an earlier frozen frame as the actual current
            // authority. The ordinary receive/align path verifies real NP
            // before any motion. Open only the candidate, then swap once.
            auto barrier=resume_;auto local=installed();local.kind=FieldInstall::Snapshot;
            if(!barrier.installed(closure_->bound()->id.content.nextTx,staged->seed.frame)||
               !preparedPair_->openCutover(roster,local))return false;
            // Validate/reconstruct the REAL current authority in the
            // detached candidate BEFORE publishing. This also rejects
            // conflicting bytes for the same frame and checks history IDs.
            const auto outcome=preparedPair_->receive(actual,roster,local);
            if(outcome==Receive::Rejected||outcome==Receive::WaitingGeometry||outcome==Receive::NeedSnapshot||
               !preparedPair_->alignExact(actual,roster,local)){close();return false;}
            active_.swap(preparedPair_);preparedPair_.reset();resume_=barrier;
            preparedTerrain_.reset();fieldOnlyCommitted_=false;fieldOnlyPresented_=false;preparedLimit_.reset();
            return !npAuthorized(); // normal NP alignment remains required
        }catch(...){return false;}
    }
    // Called by the existing authenticated AP owner after B validated the
    // exact announced barrier and received the complete native checkpoint.
    // No prior field store, no R3 map, no new solver/NP authority.
    j::Code stageProductJoin(gp050join::Receiver& receiver,const gp050join::Pin& pin,
            const gp050join::Barrier& authorized,const Roster& roster,Clock::time_point limit){
        const auto now=Clock::now();
        limit=std::min(limit,receiver.expiresAt());
        if(!healthy()||busy()||field_||closure_||productJoin_||checkpoint_||
           !requireNP_||!productViewport_||activeSet_.isLegacy()||
           active_->profile()!=wire::Profile::Legacy||active_->authority()||
           pin.player!=recipient_||authorized.ready.pin!=pin||!authorized.valid()||
           receiver.expired(now)||limit<=now||limit-now>gp050join::Lifetime)return j::Code::Invalid;
        try{
            auto received=receiver.prepared(pin);
            if(!received||received->barrier!=authorized||
               received->lastWireSerial!=authorized.ready.wireSerial+1||
               !received->initial||!received->verified||
               received->initial->bound()!=received->verified->bound()||
               received->initial->kind()!=f::a2::j3wire::Kind::Snapshot||
               received->initial->expectedLocal()||
               received->initial->bound()->finalRoot!=received->root||
               received->initial->bound()->id!=authorized.ready.content||
               gp050join::W::rootHash(*received->root)!=authorized.ready.head.root||
               payloadHash(received->native)!=authorized.nativeDigest)return j::Code::Stale;
            auto packet=active_->decodeReceipt(received->native);
            if(!packet||packet->seed.epoch!=pin.scope.domain||
               packet->seed.ownPlayer!=recipient_||packet->seed.frame!=authorized.domainTick||
               packet->seed.revision!=authorized.rosterRevision||
               packet->seed.nativeOrigin<0||uint64_t(packet->seed.nativeOrigin)+packet->seed.frame-1!=
                 uint64_t(authorized.nativeOutputFrame))return j::Code::Stale;
            auto closure=GeometryClosure::deriveVerified(received->initial->bound(),activeSet_);
            if(!closure||!active_->admits(*packet,roster,*closure))return j::Code::Stale;
            auto result=stage(received->initial,received->native,roster);
            if(result!=j::Code::Pending)return result;
            productJoin_.emplace(ProductJoinPending{authorized,received->lastWireSerial,limit});
            deadline_=std::min(deadline_,limit);
            return result;
        }catch(...){close();return j::Code::Invalid;}
    }
    // Terminal acknowledgement only after the actual NP callsite has
    // completed alignAuthority. Byte READY/renderer upload alone cannot open.
    bool finishProductJoin(gp050join::Receiver& receiver,const gp050join::Pin& pin,
                           const gp050join::Barrier& authorized){
        if(!productJoin_||productJoin_->barrier!=authorized||authorized.ready.pin!=pin||
           Clock::now()>=productJoin_->deadline||receiver.expired(Clock::now())||
           !presentationReady()||!closure_||
           closure_->bound()->id!=authorized.ready.content||
           !resume_.allows(authorized.ready.head.tx))return false;
        auto r=receiver.prepared(pin);
        if(!r||r->barrier!=authorized||r->lastWireSerial!=productJoin_->serial||
           r->initial->bound()!=closure_->bound()||!receiver.finish(authorized))return false;
        productJoin_.reset();return true;
    }
    j::Code stage(VerifiedLease v,std::span<const uint8_t> topologyBytes,const Roster& roster,const char** rejection=nullptr){
        auto note=[&](const char* why){if(rejection)*rejection=why;};
        note("owner_readiness");
        if(!healthy())return j::Code::Poisoned;
        if(productJoin_)return j::Code::NotReady; // exact initial join has not finished NP/ACK
        if(fieldPrepared_)return j::Code::NotReady; // real field CAS/display first
        if(fieldOnlyCommitted_)return j::Code::NotReady; // explicit prepared-pair path only
        if(busy())return j::Code::Busy;
        if(active_->profile()==wire::Profile::Attached){
            try{
                if(!v||!v->bound()||topologyBytes.empty()||topologyBytes.size()>active_->receiptCap())return j::Code::Invalid;
                auto p=active_->decodeReceipt(topologyBytes);
                auto candidate=GeometryClosure::deriveVerified(v->bound(),activeSet_);
                if(!p||!candidate||!active_->admits(*p,roster,*candidate))return j::Code::Stale;
                // Only the independently validated mount loss may advance
                // this fixed profile; ClientDomain::prepareCutover still
                // verifies the monotonic one-way topology transition.
                if(closure_&&closure_->stamp()!=candidate->stamp()&&
                   (closure_->stamp().transaction!=1||candidate->stamp().transaction!=2||
                    p->seed.groups.front().kind!=topology::Assembly::DetachedHybridPendulum))return j::Code::Stale;
            }catch(...){return j::Code::Invalid;}
        }
        suspend();
        try{
            note("verified_receipt");
            if(!v||!v->bound()||topologyBytes.empty()||topologyBytes.size()>transport::cutover(transportProfile()))return j::Code::Invalid;
            const auto kind=v->kind()==f::a2::j3wire::Kind::Snapshot?FieldInstall::Snapshot:FieldInstall::Delta;
            note("geometry_closure");
            auto next=GeometryClosure::deriveVerified(v->bound(),activeSet_,checkpointProjection_?&*checkpointProjection_:nullptr);
            if(!next)return j::Code::Invalid;
            std::optional<gripcutover::Envelope> envelope;
            std::optional<gripcutover::NativeEnvelope> nativeEnvelope;
            std::shared_ptr<traversalwire::Dependencies> gripCandidate;
            wire::ActionResolver candidateResolve;
            if(gripcutover::isEnvelope(topologyBytes)){
                if(!gripIndex_||!gripIndex_->current||!gripProfile_||!closure_||!active_->authority()||
                   active_->traversalReceipt()!=wire::TraversalReceipt::Version1)return j::Code::Stale;
                envelope=gripcutover::decode(topologyBytes,active_->profile(),transportProfile(),active_->traversalReceipt());
                if(!envelope)return j::Code::Invalid;
                gripCandidate=gripcutover::stage(*envelope,*gripIndex_->current,*closure_,*next,*active_->authority(),roster,recipient_,gripProfile_);
                if(!gripCandidate)return j::Code::Stale;
                candidateResolve=[candidate=gripCandidate](const auto& g,const auto& m,uint64_t tick,const auto& a){return candidate->resolve(g,m,tick,a);};
                topologyBytes=envelope->topology;
            }else if(gripcutover::isNativeEnvelope(topologyBytes)){
                if(!gripIndex_||!gripIndex_->current||!closure_||!active_->authority()||!active_->objectContract()||
                   active_->traversalReceipt()!=wire::TraversalReceipt::Version2Owners)return j::Code::Stale;
                nativeEnvelope=gripcutover::decodeNative(topologyBytes,active_->profile(),transportProfile(),active_->traversalReceipt());
                if(!nativeEnvelope)return j::Code::Invalid;
                gripCandidate=gripcutover::stageNative(*nativeEnvelope,*gripIndex_->current,*closure_,*next,*active_->authority(),*active_->objectContract(),roster,recipient_);
                if(!gripCandidate)return j::Code::Stale;
                candidateResolve=[candidate=gripCandidate](const auto& g,const auto& m,uint64_t tick,const auto& a){return candidate->resolve(g,m,tick,a);};
                topologyBytes=nativeEnvelope->topology;
            }
            note("receipt_cap");
            if(topologyBytes.size()>active_->receiptCap())return j::Code::Invalid;
            auto replacement=active_->prepareCutover(topologyBytes,roster,next,kind,std::move(candidateResolve),rejection);
            if(!replacement)return j::Code::Stale;
            note("field_owner");
            if(!field_){
                if(kind!=FieldInstall::Snapshot)return j::Code::Stale;
                field_=ReplicaOwner::create(v,allowMock_,{},activeSet_);
                if(!field_)return j::Code::Invalid;
            }
            note("field_stage");
            auto c=field_->stage(v);
            if(c!=j::Code::Ok){if(!field_->committedRoot())field_.reset();return c;}
            note("renderer_stage");
            auto render=renderer_->stageReplica(v,field_->expectedLocal());
            if(render.code!=j::Code::Ok||!render.token){
                if(render.token)renderer_->discard(*render.token);
                field_->discard();if(!field_->committedRoot())field_.reset();
                return render.code==j::Code::Ok?j::Code::Invalid:render.code;
            }
            token_=std::move(render.token);prepared_=std::move(replacement);stagedClosure_=std::move(next);
            stagedGripIndex_=std::move(gripCandidate);
            verified_=std::move(v);receipt_.assign(topologyBytes.begin(),topologyBytes.end());
            deadline_=Clock::now()+std::chrono::seconds(10);
            return j::Code::Pending;
        }catch(...){discard();if(field_&&!field_->committedRoot())field_.reset();return j::Code::Invalid;}
    }
    j::Code pump(const Roster& roster){
        if(!healthy())return j::Code::Poisoned;
        if(productJoin_&&Clock::now()>=productJoin_->deadline){close();return j::Code::Cancelled;}
        try{
            auto retire=renderer_->pollRetirement();
            if(retire!=j::Code::Ok&&retire!=j::Code::Pending&&retire!=j::Code::NotReady){close();return j::Code::Poisoned;}
            if(waitingDisplay_){
                auto local=installed();
                if(fieldOnlyCommitted_){
                    auto resolve=[&](const j::FeatureKey& key,f::Run& out){return field_->resolveFeature(local.committedRoot,key,out);};
                    if(local.coherent()&&preparedTerrain_&&
                       (checkpoint_?closure_->proveCheckpointTerrain(*preparedTerrain_,checkpoint_->pin(),resolve):
                           closure_->proveTerrainOnly(*preparedTerrain_,resolve))){
                        waitingDisplay_=false;fieldOnlyPresented_=true;return j::Code::Pending;
                    }
                    if(Clock::now()>=deadline_){close();return j::Code::Poisoned;}
                    return j::Code::Pending;
                }
                if(local.coherent()&&active_->openCutover(roster,local)){
                    if(requireNP_&&!resume_.installed(closure_->bound()->id.content.nextTx,confirmedFrame())){close();return j::Code::Poisoned;}
                    waitingDisplay_=false;return j::Code::Ok;
                }
                if(Clock::now()>=deadline_){close();return j::Code::Poisoned;}
                return j::Code::Pending;
            }
            if(!verified_)return retire;
            if(fieldPrepared_){
                if(Clock::now()>=deadline_){discard();field_.reset();return j::Code::Cancelled;}
                if(!preparedTerrain_||!stagedClosure_||!field_||!token_||!preparedLimit_||
                   field_->stagedBound()!=stagedClosure_->bound()||serial_==UINT64_MAX){close();return j::Code::Invalid;}
                const auto ready=renderer_->pollReady(*token_);
                if(ready==j::Code::Pending||ready==j::Code::NotReady)return j::Code::Pending;
                if(ready!=j::Code::Ok){close();return ready;}
                const auto b=stagedClosure_->bound();
                auto resolve=[&](const j::FeatureKey& key,f::Run& out){return field_->resolveStagedFeature(b,key,out);};
                auto proof=checkpoint_?stagedClosure_->proveCheckpointTerrain(*preparedTerrain_,checkpoint_->pin(),resolve):
                    stagedClosure_->proveTerrainOnly(*preparedTerrain_,resolve);
                if(!proof){close();return j::Code::Invalid;}
                auto permit=j::CoordinatorAccess::permit(b->id,field_->expectedLocal(),++serial_);
                auto seal=renderer_->seal(*token_,permit,b);
                if(seal.code!=j::Code::Ok){j::CoordinatorAccess::close(permit);close();return seal.code;}
                // These are actual native static records and exact J1
                // feature resolutions. No pawn, traversal motion or seed.
                auto receipts=j::CoordinatorAccess::ready(b,seal.receipt,
                    {b,serial_,proof->epoch,proof->revision,proof->high,proof->segments.size(),proof->records},
                    {b,serial_,proof->segments.size(),0});
                j::Code c;
                if(checkpoint_){
                    const auto& map=checkpoint_->pin().liveMap;
                    auto cp=j::CoordinatorAccess::checkpoint(b,field_->expectedLocal(),
                        {map.domain().epoch,map.domainBase(),map.nativeBase()},serial_);
                    c=field_->commitCheckpoint(cp,receipts);
                    j::CoordinatorAccess::close(cp);
                }else{
                    c=field_->seal(permit,receipts);
                    if(c==j::Code::Ok)c=field_->commit(permit);
                }
                if(c!=j::Code::Ok){j::CoordinatorAccess::close(permit);close();return c;}
                closure_.swap(stagedClosure_);display_.reset();
                const bool published=renderer_->publishCommitted(*token_,b);
                j::CoordinatorAccess::close(permit);
                token_.reset();stagedClosure_.reset();verified_={};receipt_.clear();
                if(!published){close();return j::Code::Poisoned;}
                fieldPrepared_=false;fieldOnlyCommitted_=true;waitingDisplay_=true;
                deadline_=std::min(*preparedLimit_,Clock::now()+std::chrono::seconds(15));
                return j::Code::Pending;
            }
            if(Clock::now()>=deadline_){discard();if(!field_->committedRoot())field_.reset();return j::Code::Cancelled;}
            auto ready=renderer_->pollReady(*token_);
            if(ready==j::Code::Pending||ready==j::Code::NotReady)return j::Code::Pending;
            auto reject=[&](j::Code c){discard();if(field_&&!field_->committedRoot())field_.reset();return c;};
            if(ready!=j::Code::Ok)return reject(ready);
            const auto b=stagedClosure_->bound();
            const auto* packet=prepared_->authority();
            if(!packet||!prepared_->admits(*packet,roster,*stagedClosure_)||
               field_->stagedBound()!=b||serial_==UINT64_MAX)return reject(j::Code::Stale);
            auto permit=j::CoordinatorAccess::permit(b->id,field_->expectedLocal(),++serial_);
            auto seal=renderer_->seal(*token_,permit,b);
            if(seal.code!=j::Code::Ok){j::CoordinatorAccess::close(permit);return reject(seal.code);}
            const auto& seed=packet->seed;
            auto receipts=j::CoordinatorAccess::ready(b,seal.receipt,
                {b,serial_,seed.epoch,seed.revision,seed.high,seed.segments.size(),
                    seed.segments.size()+seed.bodies.size()+seed.joints.size()},
                {b,serial_,seed.segments.size(),b->source->invalidated.size()});
            auto c=field_->seal(permit,receipts);
            if(c!=j::Code::Ok){j::CoordinatorAccess::close(permit);return reject(c);}
            c=field_->commit(permit);
            if(c!=j::Code::Ok){j::CoordinatorAccess::close(permit);if(!field_->healthy()){close();return j::Code::Poisoned;}return reject(c);}
            // CAS succeeded. Only no-fail pointer moves and sealed renderer
            // publication remain. Never rollback canonical field after CAS.
            if(stagedGripIndex_)gripIndex_->current.swap(stagedGripIndex_);
            stagedGripIndex_.reset();
            active_.swap(prepared_);closure_.swap(stagedClosure_);display_.reset();
            const bool published=renderer_->publishCommitted(*token_,b);
            j::CoordinatorAccess::close(permit);
            token_.reset();prepared_.reset();stagedClosure_.reset();verified_={};receipt_.clear();
            if(!published){close();return j::Code::Poisoned;}
            waitingDisplay_=true;deadline_=Clock::now()+std::chrono::seconds(15);
            if(preparedLimit_)deadline_=std::min(deadline_,*preparedLimit_);
            if(productJoin_)deadline_=std::min(deadline_,productJoin_->deadline);
            return j::Code::Pending;
        }catch(...){close();return j::Code::Poisoned;}
    }
    // Same exact measured witness as J2; no synthetic ResourcesReady success.
    std::optional<viewport::Target> viewportTarget()const noexcept{
        if(!healthy()||!waitingDisplay_||!closure_)return {};
        auto o=renderer_->observeCommitted();auto b=closure_->bound();
        if(o.code!=j::Code::Ok||o.evidence!=j::RenderEvidence::ResourcesReady||
           !o.committed||*o.committed!=b->id||!o.submittedFrame)return {};
        return viewport::Target{b,o.submittedFrame,o.styleVersion,productViewport_};
    }
    bool recordViewport(const viewport::Target& target,uint64_t serial,uint64_t requestFrame,uint64_t captureFrame,
        uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        auto current=viewportTarget();
        if(!current||!viewport::same(*current,target)||serial<=viewportSerial_||
           requestFrame<=target.submitted||captureFrame<requestFrame)return false;
        auto layout=viewport::layoutFor(target.bound,bottom,thickness,half,target.product);if(!layout)return false;
        viewportSerial_=serial;
        auto result=viewport::validateVersionedPixels(target,plan,*layout,pixels,
            [&](double x,double z){return renderer_->sampleCommitted(target.bound,x,z);});
        if(!result.pass)return false;
        display_=viewport::Receipt{target,captureFrame,serial,result};return true;
    }
    Receive receive(std::span<const uint8_t> b,const Roster& roster){
        if(!healthy()||busy()||fieldOnlyCommitted_)return Receive::WaitingGeometry;
        auto f=installed();f.kind=FieldInstall::Snapshot;
        return active_->receive(b,roster,f);
    }
    // Only the actual NP correction call site invokes this AFTER checking
    // native frame, actual Mover start pose/velocity and local identity.
    bool alignAuthority(std::span<const uint8_t> bytes,const Roster& roster){
        if(!presentationReady()||(productJoin_&&Clock::now()>=productJoin_->deadline))return false;
        auto p=active_->decodeReceipt(bytes);
        if(!p||p->geometry.transaction!=closure_->bound()->id.content.nextTx)return false;
        if(productJoin_&&(p->seed.epoch!=productJoin_->barrier.ready.pin.scope.domain||
           p->seed.revision!=productJoin_->barrier.rosterRevision||
           p->seed.frame<productJoin_->barrier.domainTick))return false;
        const auto result=receive(bytes,roster);
        if(result==Receive::Rejected||result==Receive::WaitingGeometry||result==Receive::NeedSnapshot||
           !active_->alignExact(bytes,roster,installed()))return false;
        return !requireNP_||resume_.alignedAuthority(p->geometry.transaction,p->seed.frame);
    }
    // One scoped neutral prediction while the product join is still
    // quarantined. No ordinary npAuthorized()/interactive() relaxation,
    // command, traversal or tool admission. Actual authority alignment
    // and the exact installed barrier must already be observed.
    struct ProductNeutralOutput {topology::Seed seed;ContactView ground;};
    std::optional<ProductNeutralOutput> productNeutralAdvance(const gp050join::Barrier& authorized,
            uint64_t frame,const Roster& roster){
        if(!productJoin_||productJoin_->barrier!=authorized||Clock::now()>=productJoin_->deadline||
           !presentationReady()||!closure_||closure_->bound()->id!=authorized.ready.content||
           !resume_.allows(authorized.ready.head.tx))return {};
        const auto* receipt=active_->authority();
        if(!receipt||receipt->seed.frame!=frame||receipt->seed.revision!=authorized.rosterRevision||
           receipt->seed.epoch!=authorized.ready.pin.scope.domain||receipt->seed.ownPlayer!=recipient_||
           receipt->geometry.transaction!=authorized.ready.head.tx)return {};
        const auto it=std::find_if(roster.begin(),roster.end(),[&](const auto& member){
            return member.player==recipient_&&member.generation==authorized.ready.pin.pawnGeneration;
        });
        if(it==roster.end()||frame<authorized.domainTick||frame>=INT32_MAX)return {};
        const auto key=it->capsule;
        const auto before=active_->gameplay(roster,installed());
        if(!before||before->frame!=frame)return {};
        if(!active_->advance(Input{key,0,0,false},roster,installed()))return {};
        const auto* next=active_->gameplay(roster,installed());
        if(!next||next->frame!=frame+1||next->revision!=authorized.rosterRevision)return {};
        return ProductNeutralOutput{*next,active_->ground(key,roster,installed())};
    }
    const topology::Seed* gameplay(const Roster& roster){
        if(!healthy()||busy()||!npAuthorized())return nullptr;
        return active_->gameplay(roster,installed());
    }
    std::optional<ClientDomain::RemoteGroundFrame> remoteGroundFrame(uint64_t player,uint64_t generation,uint64_t start,const Roster& roster){
        return interactive()&&!busy()&&healthy()?active_->remoteGroundFrame(player,generation,start,roster,installed()):std::nullopt;
    }
    std::optional<topology::ContinuousDomainState> currentSteps(const topology::Seed& seed,const Roster& roster){
        if(!healthy()||busy()||!npAuthorized())return {};
        return active_->currentSteps(seed,roster,installed());
    }
    std::optional<ContinuousFootPlan> currentFootPlan(const topology::Seed& seed,Key k,const Roster& roster){
        if(!healthy()||busy()||!npAuthorized())return {};
        return active_->currentFootPlan(seed,k,roster,installed());
    }
    bool currentStaticFloor(const topology::Seed& seed,Key k,float x,float& z,Key& surface,const Roster& roster){
        return healthy()&&!busy()&&npAuthorized()&&active_->currentStaticFloor(seed,k,x,z,surface,roster,installed());
    }
    std::optional<ClientDomain::RemoteStepVisual> remoteStepVisual(const wire::Packet& p,uint64_t player,uint64_t generation,XZ center,const Roster& roster,bool allowFloorOnly=false){
        if(!interactive()||busy()||!healthy())return {};
        return active_->remoteStepVisual(p,player,generation,center,roster,installed(),allowFloorOnly);
    }
    bool remoteStepFloor(const ClientDomain::RemoteStepVisual& view,float x,float& z,Key& surface,const Roster& roster){
        return interactive()&&!busy()&&healthy()&&active_->remoteStepFloor(view,x,z,surface,roster,installed());
    }
    std::optional<ClientDomain::HeldFloorVisual> heldFloorVisual(std::span<const uint8_t> bytes,uint64_t player,uint64_t generation,Key pawn,
            XZ center,uint64_t ticks,const Roster& roster){
        if(!interactive()||busy()||!healthy()||!npAuthorized())return {};
        return active_->heldFloorVisual(bytes,player,generation,pawn,center,ticks,roster,installed());
    }
    bool heldStepFloor(const ClientDomain::HeldFloorVisual& view,uint64_t ticks,float x,float& z,Key& surface,const Roster& roster){
        return interactive()&&!busy()&&healthy()&&npAuthorized()&&active_->heldStepFloor(view,ticks,x,z,surface,roster,installed());
    }
    bool advance(const Input& input,const Roster& roster){return !busy()&&healthy()&&npAuthorized()&&active_->advance(input,roster,installed());}
    uint64_t confirmedFrame()const noexcept{const auto* p=active_->authority();return p?p->seed.frame:0;}
    bool confirmExact(std::span<const uint8_t> bytes,const Roster& roster){return !busy()&&healthy()&&npAuthorized()&&active_->confirmExact(bytes,roster,installed());}
    bool alignExact(std::span<const uint8_t> bytes,const Roster& roster){return !busy()&&healthy()&&npAuthorized()&&active_->alignExact(bytes,roster,installed());}
    bool restore(uint64_t frame,const wire::GeometryStamp& stamp,const Roster& roster){
        return !busy()&&healthy()&&npAuthorized()&&active_->restoreLocal(frame,stamp,roster,installed());
    }
    ContactView ground(Key key,const Roster& roster){return !busy()&&healthy()&&npAuthorized()?active_->ground(key,roster,installed()):ContactView{};}
    bool beamEntryRay(Key pawn,Key beam,XZ start,XZ delta,const Roster& roster){
        return interactive()&&!busy()&&healthy()&&npAuthorized()&&active_->beamEntryRay(pawn,beam,start,delta,roster,installed());
    }
    std::optional<std::vector<Key>> terrainPairBindings(const topology::Seed& seed,const wire::GeometryStamp& stamp,const Roster& roster){
        if(!interactive()||busy()||!healthy())return {};
        return active_->terrainPairBindings(seed,stamp,roster,installed());
    }
    std::optional<std::vector<Key>> nativeObjectBindings(const topology::Seed& seed,const wire::GeometryStamp& stamp,const Roster& roster){
        if(!interactive()||busy()||!healthy())return {};
        return active_->nativeObjectBindings(seed,stamp,roster,installed());
    }
    bool supportBinding(Key key,const Roster& roster){
        return interactive()&&!busy()&&healthy()&&active_->supportBinding(key,roster,installed());
    }
    std::optional<XZ> terrainLocalAnchor(Key key,XZ point,uint64_t frame,const wire::GeometryStamp& stamp,const Roster& roster){
        if(!interactive()||busy()||!healthy())return {};
        return active_->terrainLocalAnchor(key,point,frame,stamp,roster,installed());
    }
};
using ClientReplica=ReplicaDomain<f::a2::J3ReplicaOwner,f::a2::J1RenderOwner,f::a2::J3FieldCodec::Lease>;
} // namespace d32::terrain::j3
