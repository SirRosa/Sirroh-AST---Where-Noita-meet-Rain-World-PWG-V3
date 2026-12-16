// J1 declaration contract v1. D4 owns this header. A owns implementations.
#pragma once
#include "WorldField/ConsumerA1.h"
#include <cstddef>
#include <memory>
#include <optional>
#include <array>
#include <vector>
#include <cstdint>
namespace pwg::j1 {
using Root=std::shared_ptr<const field::Snapshot>;
using Origin=field::a1::Origin;
using Digest=std::array<uint8_t,32>;
using RequestId=uint64_t;
struct RequestKey {
    uint64_t world=0,fieldEpoch=0,domainEpoch=0; RequestId id=0;
    bool operator==(const RequestKey&)const=default;
};
struct RemoveCell {
    field::Address address{}; field::Stamp expectedOwner{}; field::MaterialId expectedSolid=0;
};
struct Request {
    RequestKey key; uint64_t authorityPlayer=0,intentTick=0,baseTransaction=0;
    std::vector<RemoveCell> cells;
};
struct FixtureLimits {
    size_t maxOwners=2,maxResidentChunks=12,maxRuns=128,maxCells=512*1024,maxPendingRequests=1;
};
inline constexpr size_t RetainedOutcomes=64;
struct OwnerManifest {
    field::Key key; field::Stamp owner; std::array<field::Stamp,9> halo{};
};
struct FeatureKey {
    uint64_t fieldEpoch=0; field::Key owner; std::array<field::Stamp,9> halo{};
    field::Point start; uint8_t direction=0; uint64_t originRevision=0;
    bool operator==(const FeatureKey&)const=default;
};
struct ContentId {
    RequestKey request; uint64_t baseTx=0,nextTx=0,job=0,geometryRevision=0;
    Origin origin; Digest digest{};
    bool operator==(const ContentId&)const=default;
};
struct ActivationId {
    ContentId content; uint64_t completedDomainTick=0,activationTick=0;
    int64_t nativeOutputFrame=-1;
    bool operator==(const ActivationId&)const=default;
};
struct SinkCount {field::MaterialId id=0;uint64_t removed=0;};
struct ContentView {
    ContentId id; Root base,unboundPreview;
    std::vector<OwnerManifest> owners;
    std::vector<field::a1::GeometryPacket> geometry;
    std::vector<field::a1::RenderPacket> render;
    std::vector<FeatureKey> invalidated;
    std::vector<SinkCount> sink;
    size_t chargedBytes=0,totalCells=0,totalRuns=0;
};
using ContentLease=std::shared_ptr<const ContentView>;
struct BoundView {ActivationId id;ContentLease source;Root finalRoot;};
using BoundLease=std::shared_ptr<const BoundView>;
enum class Code {Ok,Pending,Busy,Backpressure,Invalid,Stale,Conflict,WrongTick,MissingHalo,
                 NotReady,DuplicateCommitted,ExpiredRequest,Cancelled,Poisoned};
struct Outcome {Code code=Code::Invalid;std::optional<ActivationId> committed;};
struct CandidateResult {Code code=Code::Invalid;ContentLease lease;};
struct BindResult {Code code=Code::Invalid;BoundLease lease;};
class CoordinatorAccess; // defined ONLY in D-owned integration implementation
class CommitPermit final {
    friend class CoordinatorAccess;
    ActivationId id_; Root old_; uint64_t serial_=0; bool live_=true;
    CommitPermit(ActivationId id,Root old,uint64_t serial):id_(std::move(id)),old_(std::move(old)),serial_(serial){}
public:
    CommitPermit(const CommitPermit&)=delete;CommitPermit& operator=(const CommitPermit&)=delete;
    CommitPermit(CommitPermit&&)=delete;CommitPermit& operator=(CommitPermit&&)=delete;
    const ActivationId& id()const noexcept{return id_;}
    const Root& oldRoot()const noexcept{return old_;}
    uint64_t serial()const noexcept{return serial_;}
    bool live()const noexcept{return live_;}
};
// Separate live bootstrap coordinates. Historical ActivationId is never
// edited to describe a new domain or a new native output.
struct CheckpointStamp {
    uint64_t domainEpoch=0,domainTick=0;
    int64_t nativeFrame=-1;
    bool sameDomainCompacted=false; // R4 host-only dormant installation, no R3 map
    bool operator==(const CheckpointStamp&)const=default;
};
class CheckpointPermit final {
    friend class CoordinatorAccess;
    BoundLease archived_;Root old_;CheckpointStamp stamp_;uint64_t serial_=0;
    bool live_=true;
    CheckpointPermit(BoundLease b,Root old,CheckpointStamp stamp,uint64_t serial):
        archived_(std::move(b)),old_(std::move(old)),stamp_(stamp),serial_(serial){}
public:
    CheckpointPermit(const CheckpointPermit&)=delete;
    CheckpointPermit& operator=(const CheckpointPermit&)=delete;
    const BoundLease& archived()const noexcept{return archived_;}
    const Root& oldRoot()const noexcept{return old_;}
    const CheckpointStamp& stamp()const noexcept{return stamp_;}
    uint64_t serial()const noexcept{return serial_;}
    bool live()const noexcept{return live_;}
};
enum class RenderEvidence:uint8_t {None,PortableMock,ResourcesReady,DisplayedFrame};
struct RenderReceipt {
    BoundLease bound; uint64_t resourceGeneration=0,permitSerial=0;
    size_t ownerCount=0;RenderEvidence evidence=RenderEvidence::None;
};
struct RenderObservation {
    Code code=Code::NotReady;std::optional<ActivationId> committed;
    RenderEvidence evidence=RenderEvidence::None;
    uint64_t submittedFrame=0,displayedFrame=0;
    uint32_t styleVersion=0; // local presentation only; never serialized
};
struct PhysicsReceipt {
    BoundLease bound;uint64_t permitSerial=0,worldEpoch=0,topologyRevision=0,highWater=0;
    size_t colliderCount=0,recordCount=0;
};
struct TraversalReceipt {
    BoundLease bound;uint64_t permitSerial=0;
    size_t supportCount=0,invalidatedCount=0;
};
class ReadySet final {
    friend class CoordinatorAccess;
    BoundLease bound_;RenderReceipt render_;PhysicsReceipt physics_;TraversalReceipt traversal_;
    ReadySet(BoundLease b,RenderReceipt r,PhysicsReceipt p,TraversalReceipt t):
        bound_(std::move(b)),render_(std::move(r)),physics_(std::move(p)),traversal_(std::move(t)){}
public:
    ReadySet(const ReadySet&)=delete;ReadySet& operator=(const ReadySet&)=delete;
    ReadySet(ReadySet&&)=delete;ReadySet& operator=(ReadySet&&)=delete;
    const BoundLease& bound()const noexcept{return bound_;}
    const RenderReceipt& render()const noexcept{return render_;}
    const PhysicsReceipt& physics()const noexcept{return physics_;}
    const TraversalReceipt& traversal()const noexcept{return traversal_;}
    // Preparation receipts only. Durability, when configured, is checked by the
    // sole joint coordinator after token seal and immediately before CAS.
    bool preparedForCAS()const noexcept{return true;}
};
struct RenderTexel {uint8_t r=0,g=0,b=0,a=0;};
class IFieldOwner;class IRenderOwner;
class FieldCommitToken {
    const IFieldOwner* owner_;BoundLease bound_;uint64_t serial_;
protected:
    FieldCommitToken(const IFieldOwner* o,BoundLease b,uint64_t s):owner_(o),bound_(std::move(b)),serial_(s){}
public:
    virtual ~FieldCommitToken()=default;
    FieldCommitToken(const FieldCommitToken&)=delete;FieldCommitToken& operator=(const FieldCommitToken&)=delete;
    const IFieldOwner* owner()const noexcept{return owner_;}
    const BoundLease& bound()const noexcept{return bound_;}
    uint64_t permitSerial()const noexcept{return serial_;}
};
class RenderToken {
    const IRenderOwner* owner_;ContentLease source_;
protected:
    RenderToken(const IRenderOwner* o,ContentLease s):owner_(o),source_(std::move(s)){}
public:
    virtual ~RenderToken()=default;
    RenderToken(const RenderToken&)=delete;RenderToken& operator=(const RenderToken&)=delete;
    const IRenderOwner* owner()const noexcept{return owner_;}
    const ContentLease& source()const noexcept{return source_;}
};
struct SealResult {Code code=Code::Invalid;std::unique_ptr<FieldCommitToken> token;};
struct RenderStageResult {Code code=Code::Invalid;std::unique_ptr<RenderToken> token;};
struct RenderSealResult {Code code=Code::Invalid;RenderReceipt receipt;};
// Read-only logical allocation accounting; never a receipt, authority, or RSS.
struct FieldAccounting {
    size_t rootCount=0,rootChargeBytes=0,contentCount=0,contentChargeBytes=0,pending=0;
    uint64_t workerJob=0,workerMicros=0;
};
class IFieldOwner {
public:
    virtual ~IFieldOwner()=default;
    // Separate cold bootstrap; default denial for legacy owner types.
    virtual Code commitCheckpoint(const CheckpointPermit&,const ReadySet&)noexcept{return Code::Invalid;}
    virtual Outcome stageRecovered(const BoundLease&,uint64_t,Origin,const FixtureLimits&){return {Code::Invalid,{}};}
    virtual std::optional<FieldAccounting> accounting()const noexcept{return {};}
    virtual Outcome beginInitial(uint64_t domainEpoch,Origin,const FixtureLimits&)=0;
    virtual Outcome submit(const Request&)=0;
    virtual CandidateResult poll(RequestKey)=0;
    virtual Code cancel(RequestKey)=0;
    virtual BindResult bind(const CommitPermit&,const ContentLease&)=0;
    virtual SealResult seal(const CommitPermit&,const BoundLease&,const ReadySet&)=0;
    virtual Code commit(const CommitPermit&,FieldCommitToken&) noexcept=0;
    virtual void finalizeCommitted(FieldCommitToken&) noexcept=0;
    virtual void discard(FieldCommitToken&) noexcept=0;
    virtual bool resolveFeature(const Root&,const FeatureKey&,field::Run&)const noexcept=0;
};
class IRenderOwner {
public:
    virtual ~IRenderOwner()=default;
    virtual RenderStageResult stage(const ContentLease&)=0;
    virtual RenderStageResult stageCheckpoint(const BoundLease&,const Root&){return {Code::Invalid,{}};}
    virtual Code pollReady(RenderToken&)=0;
    virtual RenderSealResult seal(RenderToken&,const CommitPermit&,const BoundLease&)=0;
    virtual bool publishCommitted(RenderToken&,const BoundLease&) noexcept=0;
    virtual void discard(RenderToken&) noexcept=0;
    virtual RenderObservation observeCommitted()const noexcept=0;
    virtual std::optional<RenderTexel> sampleCommitted(const BoundLease&,double,double)const noexcept{return {};}
    virtual Code pollRetirement()=0;
};
} // namespace pwg::j1
