#pragma once
// F5 terrain-only bounded WAL, derived from accepted cf72867b donor.
// Journal stores immutable canonical transitions, never a second live FieldStore.
#include "WorldField/J3FieldWireA.h"
#include "WorldField/Persistence/F5CommitContract.h"
#include "WorldField/GP050/F5MaterialLedgerV2.h"
#include "Persistence/PWGv3PersistenceCore.h"
#include <cerrno>
#include <fcntl.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#pragma push_macro("near")
#pragma push_macro("far")
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <windows.h>
#endif
#pragma pop_macro("far")
#pragma pop_macro("near")
#include <share.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#endif

namespace pwg::gp050::catchup {class Capture;}
namespace pwg::field::a2::f5 {
namespace W=j3wire;
namespace J=pwg::j1;
namespace P=PWGv3Persistence;
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
using Codec=J3FieldCodec;
inline constexpr uint64_t MaxTransactions=8; // admitted fixed terrain slice; explicit Full, no unsafe eviction
inline constexpr size_t LegacyMarkerBytes=4+2+8+32+32+16+32;
inline constexpr size_t ProductMarkerBytes=4+2+8+32+32+2+10*Ledger::MaxMaterials+32;
inline constexpr size_t MaxRecord=4*W::MaxMessage+640;
inline constexpr size_t MaxMetadata=32+2+2*gp050::ExactIdentity::MaxBytes+8+16+52;
inline constexpr uint16_t format(const W::Identity& id)noexcept{return id.generalizedMaterials?2:1;}
inline Ledger emptyLedger(const W::Identity& id){return id.generalizedMaterials?Ledger::v2():Ledger{};}
inline size_t markerLimit(const W::Identity& id){return id.generalizedMaterials?ProductMarkerBytes:LegacyMarkerBytes;}
enum class Status { Ok, Denied, Invalid, Conflict, Duplicate, Full, Corrupt, Io, Interrupted, NotReady };
enum class Fault { None, BeforePrepare, PartialRecord, AfterPrepare, AfterCommit, AfterManifest, FlushError };
using Stop=std::function<void(Fault)>;
inline bool equal(std::span<const uint8_t> a,std::span<const uint8_t> b){
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());
}
inline void seal(W::Writer& w){w.digest(W::hash(w.bytes));}
inline bool sealed(std::span<const uint8_t> b){
    if(b.size()<32)return false;
    const auto h=W::hash(b.first(b.size()-32));
    return equal(h,b.last(32));
}
struct IoMetrics {uint64_t flushMicros=0,renameMicros=0;uint32_t flushes=0,renames=0;};
inline thread_local IoMetrics* CurrentIoMetrics=nullptr;
class MeasureIo final {
    IoMetrics* prior_;
public:
    explicit MeasureIo(IoMetrics& metrics):prior_(CurrentIoMetrics){CurrentIoMetrics=&metrics;}
    ~MeasureIo(){CurrentIoMetrics=prior_;}
    MeasureIo(const MeasureIo&)=delete;MeasureIo& operator=(const MeasureIo&)=delete;
};
inline bool writeFile(const fs::path& p,std::span<const uint8_t> b,bool simulateFlushError=false){
#ifdef _WIN32
    int fd=-1;
    if(::_wsopen_s(&fd,p.c_str(),_O_WRONLY|_O_CREAT|_O_EXCL|_O_BINARY,_SH_DENYRW,_S_IREAD|_S_IWRITE)!=0)return false;
#else
    int fd=::open(p.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
#endif
    if(fd<0)return false;
    size_t off=0;
    while(off<b.size()){
#ifdef _WIN32
        int n=::_write(fd,b.data()+off,static_cast<unsigned>(b.size()-off));
#else
        auto n=::write(fd,b.data()+off,b.size()-off);
#endif
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        off+=static_cast<size_t>(n);
    }
    const auto flushStart=std::chrono::steady_clock::now();
#ifdef _WIN32
    const bool flushed=::_commit(fd)==0;const bool closed=::_close(fd)==0;
#else
    const bool flushed=::fsync(fd)==0;const bool closed=::close(fd)==0;
#endif
    if(CurrentIoMetrics){++CurrentIoMetrics->flushes;CurrentIoMetrics->flushMicros+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-flushStart).count());}
    return off==b.size()&&flushed&&closed&&!simulateFlushError;
}
inline bool syncDirectory(const fs::path& p){
#ifdef _WIN32
    // MoveFileExW WRITE_THROUGH below; no portable Windows directory fsync.
    (void)p;return true;
#else
    int fd=::open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0)return false;
    const bool synced=::fsync(fd)==0;const bool closed=::close(fd)==0;
    return synced&&closed;
#endif
}
inline bool publish(const fs::path& from,const fs::path& to){
    if(!P::IsAbsent(to))return false;
    const auto renameStart=std::chrono::steady_clock::now();
#ifdef _WIN32
    const bool ok=::MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
#else
    std::error_code ec;fs::rename(from,to,ec);
    const bool ok=!ec&&syncDirectory(to.parent_path());
#endif
    if(CurrentIoMetrics){++CurrentIoMetrics->renames;CurrentIoMetrics->renameMicros+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-renameStart).count());}
    return ok;
}
// Commit metadata is sealed in the same canonical F5 record as terrain.
// No separate gameplay WAL. All v2 non-initial mutations require metadata.
inline bool validMetadata(const RequestMetadata& m,const J::ActivationId& a)noexcept {
    const auto& k=m.key;const auto& sc=k.scope;
    uint64_t payloadCost=0;for(size_t n=0;n<4;++n)payloadCost|=uint64_t(m.payload[48+n])<<(8*n);
    return sc.principal&&sc.connectionIncarnation.valid()&&sc.pawnGeneration&&sc.sessionEpoch.valid()&&
           sc.domainEpoch==a.content.request.domainEpoch&&k.sequence&&m.request==a.content.request&&
           m.request.id&&m.acceptedTick&&m.acceptedTick<=a.completedDomainTick&&m.cost==payloadCost;
}
inline Bytes metadataBytes(const RequestMetadata& m){
    W::Writer w;const auto& sc=m.key.scope;
    w.u(sc.principal,8);w.u(sc.pawnGeneration,8);w.u(m.key.sequence,8);w.u(sc.domainEpoch,8);
    for(const auto& v:{sc.connectionIncarnation,sc.sessionEpoch}){
        w.u(v.bytes,1);for(size_t n=0;n<v.bytes;++n)w.u(uint8_t(v.value[n]),1);
    }
    w.u(m.request.id,8);w.u(m.acceptedTick,8);w.u(m.cost,8);
    w.bytes.insert(w.bytes.end(),m.payload.begin(),m.payload.end());
    return std::move(w.bytes);
}
inline std::optional<RequestMetadata> readMetadata(std::span<const uint8_t> bytes,const J::ActivationId& a){
    if(bytes.empty()||bytes.size()>MaxMetadata)return {};
    W::Reader r{bytes};RequestMetadata m;auto& sc=m.key.scope;
    sc.principal=r.u(8);sc.pawnGeneration=r.u(8);m.key.sequence=r.u(8);sc.domainEpoch=r.u(8);
    for(auto* v:{&sc.connectionIncarnation,&sc.sessionEpoch}){
        auto n=r.u(1);if(!r.ok||!n||n>v->MaxBytes||n>r.bytes.size()-r.pos)return {};
        std::array<char,gp050::ExactIdentity::MaxBytes> text{};
        for(size_t j=0;j<n;++j)text[j]=char(r.u(1));
        *v=gp050::ExactIdentity(std::string_view(text.data(),size_t(n)));
    }
    m.request=a.content.request;m.request.id=r.u(8);m.acceptedTick=r.u(8);m.cost=r.u(8);
    for(auto& v:m.payload)v=uint8_t(r.u(1));
    if(!r.ok||r.pos!=bytes.size()||!validMetadata(m,a)||!equal(metadataBytes(m),bytes))return {};
    return m;
}
inline std::optional<Ledger> accumulate(const Ledger& prior,std::span<const J::SinkCount> sink,const W::Identity& id){
    if(prior.isV2()!=id.generalizedMaterials)return {};
    if(!prior.isV2()){
        Ledger next=prior;MaterialId prev=0;
        for(const auto& item:sink){
            if((item.id!=7&&item.id!=42)||!item.removed||item.id<=prev)return {};
            prev=item.id;
            auto& v=next[item.id==7?0:1];
            if(item.removed>UINT64_MAX-v)return {};v+=item.removed;
        }
        return next;
    }
    auto* g=prior.generalized();
    if(!g||g->count>Ledger::MaxMaterials)return {};
    f5v2::Ledger input;input.reserve(g->count);
    for(size_t n=0;n<g->count;++n)input.push_back({g->entries[n].id,g->entries[n].removed});
    auto next=f5v2::add(input,sink,*id.registry);if(!next)return {};
    Ledger result=Ledger::v2();auto* out=result.generalized();
    out->count=next->size();
    for(size_t n=0;n<next->size();++n)out->entries[n]={(*next)[n].id,(*next)[n].removed};
    return result;
}
struct Envelope {
    J::BoundLease bound;
    Digest recordHash{};
    std::optional<RequestMetadata> metadata;
};
inline std::optional<Bytes> encode(const J::BoundLease& b,const W::Identity& id,
                                    const std::optional<RequestMetadata>& metadata={},Digest previous={}){
    if(!b||!b->source||!b->source->base||!b->finalRoot||!id.valid())return {};
    const auto& a=b->id;const auto& old=*b->source->base;
    if(!W::validPrior(old,id)||!W::validPrior(*b->finalRoot,id)||!W::validId(a,id,old.tick()))return {};
    if(id.generalizedMaterials){
        if(bool(metadata)!=bool(old.transaction())||(metadata&&!validMetadata(*metadata,a))||
           (!old.transaction()&&previous!=Digest{})||(old.transaction()&&previous==Digest{}))return {};
    }else if(metadata)return {};
    auto payload=Codec::encode(b,old.transaction()?W::Kind::Delta:W::Kind::Snapshot,id.active,id.generalizedMaterials);
    if(!payload)return {};
    W::Writer w;w.u(0x35465750u,4);w.u(format(id),2);w.u(W::version(id.active),2);
    w.digest(W::identityHash(id.config,*id.registry));w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
    w.u(old.transaction(),8);w.u(b->finalRoot->transaction(),8);w.u(b->finalRoot->tick(),8);
    w.digest(W::rootHash(old));w.digest(W::rootHash(*b->finalRoot));
    if(id.generalizedMaterials)w.digest(previous);
    w.u(payload->size(),4);w.bytes.insert(w.bytes.end(),payload->begin(),payload->end());
    if(id.generalizedMaterials){
        auto meta=metadata?metadataBytes(*metadata):Bytes{};
        w.u(meta.size(),2);w.bytes.insert(w.bytes.end(),meta.begin(),meta.end());
    }
    seal(w);return std::move(w.bytes);
}
inline std::optional<Envelope> decode(std::span<const uint8_t> b,const W::Identity& id,const J::Root& old,Digest previous={}){
    if(!old||!id.valid()||b.size()>W::messageLimit(id.active)+(id.generalizedMaterials?640:256)||!sealed(b))return {};
    W::Reader r{b.first(b.size()-32)};
    if(r.u(4)!=0x35465750u||r.u(2)!=format(id)||r.u(2)!=W::version(id.active)||
       r.digest()!=W::identityHash(id.config,*id.registry)||r.u(8)!=id.fieldEpoch||
       r.u(8)!=id.domainEpoch||r.u(8)!=old->transaction())return {};
    auto tx=r.u(8),tick=r.u(8);auto base=r.digest(),next=r.digest();
    if(id.generalizedMaterials&&r.digest()!=previous)return {};
    auto n=r.u(4);
    if(!r.ok||n>W::messageLimit(id.active)||n>r.bytes.size()-r.pos||base!=W::rootHash(*old))return {};
    auto d=Codec::decode(r.bytes.subspan(r.pos,size_t(n)),id,old,!old->transaction());r.pos+=size_t(n);
    if(d.status!=W::Status::Ok||!d.value)return {};
    auto bound=d.value->bound();
    if(bound->source->base!=old||bound->finalRoot->transaction()!=tx||
       bound->finalRoot->tick()!=tick||W::rootHash(*bound->finalRoot)!=next)return {};
    std::optional<RequestMetadata> metadata;
    if(id.generalizedMaterials){
        auto len=r.u(2);
        if(!r.ok||len>MaxMetadata||len!=r.bytes.size()-r.pos||bool(len)!=bool(old->transaction()))return {};
        if(len){metadata=readMetadata(r.bytes.subspan(r.pos,size_t(len)),bound->id);if(!metadata)return {};}
        r.pos+=size_t(len);
    }
    if(!r.ok||r.pos!=r.bytes.size())return {};
    auto canonical=encode(bound,id,metadata,previous);
    if(!canonical||!equal(*canonical,b)||!accumulate(emptyLedger(id),bound->source->sink,id))return {};
    return Envelope{bound,W::hash(b),metadata};
}
inline Bytes marker(uint32_t magic,uint64_t tx,const Digest& record,const Digest& root,const Ledger& ledger){
    W::Writer w;w.u(magic,4);w.u(ledger.isV2()?2:1,2);w.u(tx,8);w.digest(record);w.digest(root);
    if(const auto* g=ledger.generalized()){
        w.u(g->count,2);
        for(size_t n=0;n<g->count;++n){w.u(g->entries[n].id,2);w.u(g->entries[n].removed,8);}
    }else{w.u(ledger[0],8);w.u(ledger[1],8);}
    seal(w);return std::move(w.bytes);
}
inline Bytes marker(uint32_t magic,uint64_t tx,const Envelope& e,const Ledger& ledger){
    return marker(magic,tx,e.recordHash,W::rootHash(*e.bound->finalRoot),ledger);
}
inline constexpr uint32_t CommitMagic=0x35434d50u,ManifestMagic=0x35464d50u;
// Serialization only: the caller must independently own/trust the ACK witness.
// Do not treat a copy read from the same WAL as evidence of its completeness.
inline std::optional<Bytes> encodeWitnessV2(const Receipt& receipt,const Registry& reg){
    auto* g=receipt.ledger.generalized();
    if(!receipt.tx||receipt.tx>MaxTransactions||receipt.record==Digest{}||receipt.root==Digest{}||
       !g||g->count>Ledger::MaxMaterials)return {};
    f5v2::Ledger values;values.reserve(g->count);
    for(size_t n=0;n<g->count;++n)values.push_back({g->entries[n].id,g->entries[n].removed});
    if(!f5v2::valid(values,reg))return {};
    for(size_t n=g->count;n<g->entries.size();++n)if(g->entries[n]!=LedgerTotal{})return {};
    return marker(ManifestMagic,receipt.tx,receipt.record,receipt.root,receipt.ledger);
}
inline std::optional<Receipt> decodeWitnessV2(std::span<const uint8_t> bytes,const Registry& reg){
    if(bytes.size()>ProductMarkerBytes||!sealed(bytes))return {};
    W::Reader r{bytes.first(bytes.size()-32)};
    if(r.u(4)!=ManifestMagic||r.u(2)!=2)return {};
    Receipt receipt;receipt.tx=r.u(8);receipt.record=r.digest();receipt.root=r.digest();
    if(!r.ok)return {};
    auto values=f5v2::decode(2,r.bytes.subspan(r.pos),reg);if(!values)return {};
    receipt.ledger=Ledger::v2();auto* g=receipt.ledger.generalized();
    g->count=values->size();
    for(size_t n=0;n<g->count;++n)g->entries[n]={(*values)[n].id,(*values)[n].removed};
    auto canonical=encodeWitnessV2(receipt,reg);
    if(!canonical||!equal(*canonical,bytes))return {};
    return receipt;
}
struct RecoveredRequest {RequestMetadata metadata;J::ActivationId activation;Receipt receipt;};
// Independently selected trusted server policy for ONE fresh-domain
// boundary in this bounded journal. Never selected by record bytes.
// Legacy callers do not supply a policy. This is not a new WAL owner.
class DomainBoundaryPolicy {
public:
    virtual ~DomainBoundaryPolicy()=default;
    virtual const W::Identity& successorIdentity()const noexcept=0;
    virtual const Receipt& priorReceipt()const noexcept=0;
    virtual uint64_t priorRequestHighwater()const noexcept=0;
    virtual bool matchesCheckpoint(const gp050::ExactIdentity&,uint64_t,const gp050::ExactIdentity&,
                                   uint64_t,uint64_t,int64_t)const noexcept{return false;}
    virtual bool matchesArchive(const W::Identity&)const noexcept=0;
    virtual bool validateArchive(const J::BoundLease&,const Receipt&,
        const std::optional<RequestMetadata>&,uint64_t)const=0;
    virtual bool validateLive(const J::BoundLease&,const RequestMetadata&)const noexcept=0;
    virtual std::optional<Bytes> encodeBoundary(const J::BoundLease&,const J::BoundLease&,
        const RequestMetadata&)const=0;
    virtual std::optional<Envelope> decodeBoundary(std::span<const uint8_t>,const J::BoundLease&)const=0;
};
// Owner-thread retention authority shared by the actual gate and every
// J1/J2 capture using its WAL. Weak holds allow a detached consumer to
// finish without touching mutable owner state. No worker reads this fence.
class RetentionFence;
class RetentionPermit final {
    friend class RetentionFence;
    const Digest identity_;
    const uint64_t field_,domain_;
    explicit RetentionPermit(const W::Identity& id):
        identity_(W::identityHash(id.config,*id.registry)),field_(id.fieldEpoch),domain_(id.domainEpoch){}
public:
    RetentionPermit(const RetentionPermit&)=delete;
    RetentionPermit& operator=(const RetentionPermit&)=delete;
    bool matches(const W::Identity& id)const noexcept{
        return id.valid()&&id.generalizedMaterials&&field_==id.fieldEpoch&&domain_==id.domainEpoch&&
            identity_==W::identityHash(id.config,*id.registry);
    }
};
using RetentionLease=std::shared_ptr<const RetentionPermit>;
class CaptureHold final {
    friend class RetentionFence;
    const uint64_t minimum_;
    explicit CaptureHold(uint64_t minimum):minimum_(minimum){}
public:
    uint64_t minimum()const noexcept{return minimum_;}
};
using CaptureRetention=std::shared_ptr<const CaptureHold>;
class RetentionFence final {
    const std::thread::id thread_=std::this_thread::get_id();
    const W::Identity identity_;
    std::weak_ptr<const RetentionPermit> rotation_;
    std::vector<std::weak_ptr<const CaptureHold>> holds_;
    bool owner()const noexcept{return thread_==std::this_thread::get_id();}
    void collect(){
        holds_.erase(std::remove_if(holds_.begin(),holds_.end(),[](const auto& w){return w.expired();}),holds_.end());
    }
public:
    static constexpr size_t MaxHolds=64;
    explicit RetentionFence(W::Identity id):identity_(std::move(id)){
        if(!identity_.valid()||!identity_.generalizedMaterials)throw std::invalid_argument("F5 retention identity");
        holds_.reserve(MaxHolds);
    }
    RetentionFence(const RetentionFence&)=delete;RetentionFence& operator=(const RetentionFence&)=delete;
    bool matches(const W::Identity& id)const noexcept{
        return owner()&&id.valid()&&id.generalizedMaterials&&identity_.fieldEpoch==id.fieldEpoch&&
            identity_.domainEpoch==id.domainEpoch&&identity_.origin==id.origin&&
            identity_.active.side()==id.active.side()&&
            W::identityHash(identity_.config,*identity_.registry)==W::identityHash(id.config,*id.registry);
    }
    CaptureRetention retain(uint64_t minimum){
        if(!owner()||!minimum||minimum>MaxTransactions||!rotation_.expired())return {};
        collect();if(holds_.size()>=MaxHolds)return {};
        CaptureRetention hold(new CaptureHold(minimum));holds_.push_back(hold);return hold;
    }
    // A worker-held immutable copy pins the minimum even if the transfer
    // object is canceled or destroyed; its weak slot expires on last release.
    std::optional<uint64_t> retainedMinTx()const noexcept{
        if(!owner())return uint64_t(0); // fail closed; never a usable grant
        std::optional<uint64_t> minimum;
        for(const auto& weak:holds_)if(auto hold=weak.lock())
            if(!minimum||hold->minimum()<*minimum)minimum=hold->minimum();
        return minimum;
    }
    RetentionLease freeze(){
        if(!owner()||!rotation_.expired()||retainedMinTx())return {};
        RetentionLease lease(new RetentionPermit(identity_));rotation_=lease;return lease;
    }
    bool owns(const RetentionLease& lease)const noexcept{
        return owner()&&lease&&rotation_.lock()==lease;
    }
};
// Independently persisted by the trusted local supervisor BEFORE publishing
// the rotation marker. Original ACK Receipt remains unchanged.
struct RotationPin {
    Receipt head;
    Digest checkpoint{};
    bool operator==(const RotationPin&)const=default;
};
struct RotationTrust {
    std::optional<RotationPin> active,prepared;
    bool operator==(const RotationTrust&)const=default;
};
// Serial is independently maintained by the trusted supervisor. A checksum
// is not authorization or protection against replay of an older trust file.
struct RotationTrustRecord {
    uint64_t generation=0;
    RotationTrust pins;
    bool operator==(const RotationTrustRecord&)const=default;
};
enum class RotationFault { None, BeforeMarker, AfterMarker, DuringPrune };
using RotationStop=std::function<void(RotationFault)>;
struct Recovery {
    Status status=Status::Corrupt;
    J::Root root;Ledger ledger{};
    Digest lastRecord{};bool tail=false,needsManifest=false;uint64_t highestRequest=0;
    // Derived only from the bounded committed prefix of this same WAL.
    std::vector<RecoveredRequest> requests;
    // Only the explicit mixed-domain recovery needs this immutable prior
    // lease. The default v1/v2 path retains no additional bound root.
    J::BoundLease boundaryPrior;
    // All exact ACK witnesses in this bounded pilot, including initial Tx1.
    // Once compacted, these are read from the same sealed checkpoint,
    // not from a separate gameplay ledger.
    std::vector<Receipt> witnesses;
    std::optional<RotationPin> rotation;
    J::BoundLease compactedBound;
    uint64_t sequenceHighwater(const gp050::RequestScope& s)const noexcept{
        uint64_t high=0;
        for(const auto& r:requests)if(r.metadata.key.scope==s)high=std::max(high,r.metadata.key.sequence);
        return high;
    }
    const RecoveredRequest* find(const gp050::RequestKey& k)const noexcept{
        for(const auto& r:requests)if(r.metadata.key==k)return &r;
        return nullptr;
    }
};
// Canonical R4 checkpoint: the existing J3 snapshot of the exact last
// activation, original receipt chain and bounded dedup metadata. The
// independently pinned digest authenticates historical summaries after
// their full WAL records have been retired. No change to root/ACK hashes.
inline constexpr uint32_t RotationCheckpointMagic=0x34504350u,RotationManifestMagic=0x344d5250u;
inline constexpr size_t RotationLimit=MaxRecord+MaxTransactions*(ProductMarkerBytes+MaxMetadata+256)+256;
inline constexpr size_t RotationMarkerLimit=ProductMarkerBytes+80;
inline bool validRotationPin(const RotationPin& pin,const W::Identity& id){
    return id.valid()&&id.generalizedMaterials&&pin.head.tx>1&&pin.checkpoint!=Digest{}&&
        bool(encodeWitnessV2(pin.head,*id.registry));
}
inline bool validRotationTrust(const RotationTrust& trust,const W::Identity& id){
    if(trust.active&&!validRotationPin(*trust.active,id))return false;
    if(trust.prepared&&!validRotationPin(*trust.prepared,id))return false;
    return !trust.active||!trust.prepared||trust.active->head.tx<trust.prepared->head.tx;
}
// External supervisor format only. Never read a trust pin from TerrainJournal
// itself. The caller supplies the independently known generation on decode.
inline constexpr uint32_t RotationTrustMagic=0x34545250u;
inline constexpr size_t RotationTrustLimit=2*(ProductMarkerBytes+34)+160;
inline std::optional<Bytes> encodeRotationTrust(const RotationTrustRecord& record,const W::Identity& id){
    if(!record.generation||!id.valid()||!id.generalizedMaterials||!validRotationTrust(record.pins,id))return {};
    W::Writer w;w.u(RotationTrustMagic,4);w.u(1,2);w.u(0,2);w.u(record.generation,8);
    w.digest(W::identityHash(id.config,*id.registry));w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
    w.key(id.origin.chunk);w.u(id.origin.revision,8);w.u(uint32_t(id.origin.radius),4);
    w.u(id.active.side(),2);
    for(const auto* pin:{&record.pins.active,&record.pins.prepared}){
        if(!*pin){w.u(0,2);continue;}
        auto witness=encodeWitnessV2((*pin)->head,*id.registry);if(!witness)return {};
        w.u(witness->size(),2);w.bytes.insert(w.bytes.end(),witness->begin(),witness->end());w.digest((*pin)->checkpoint);
    }
    seal(w);if(w.bytes.size()>RotationTrustLimit)return {};
    return std::move(w.bytes);
}
inline std::optional<RotationTrustRecord> decodeRotationTrust(std::span<const uint8_t> bytes,
    const W::Identity& id,uint64_t independentlyKnownGeneration){
    if(!id.valid()||!id.generalizedMaterials||!independentlyKnownGeneration||
       bytes.size()>RotationTrustLimit||!sealed(bytes))return {};
    W::Reader r{bytes.first(bytes.size()-32)};
    if(r.u(4)!=RotationTrustMagic||r.u(2)!=1||r.u(2)||r.u(8)!=independentlyKnownGeneration||
       r.digest()!=W::identityHash(id.config,*id.registry)||r.u(8)!=id.fieldEpoch||r.u(8)!=id.domainEpoch||
       r.key()!=id.origin.chunk||r.u(8)!=id.origin.revision||r.u(4)!=uint32_t(id.origin.radius)||
       r.u(2)!=id.active.side())return {};
    RotationTrustRecord record{independentlyKnownGeneration,{}};
    for(auto* pin:{&record.pins.active,&record.pins.prepared}){
        auto len=r.u(2);
        if(!r.ok||len>ProductMarkerBytes||len>r.bytes.size()-r.pos)return {};
        if(!len)continue;
        auto witness=decodeWitnessV2(r.bytes.subspan(r.pos,size_t(len)),*id.registry);r.pos+=size_t(len);
        auto digest=r.digest();if(!witness||!r.ok)return {};
        *pin=RotationPin{*witness,digest};
    }
    if(!r.ok||r.pos!=r.bytes.size()||!validRotationTrust(record.pins,id))return {};
    auto canonical=encodeRotationTrust(record,id);
    if(!canonical||!equal(*canonical,bytes))return {};
    return record;
}
inline std::optional<Bytes> rotationMarker(const RotationPin& pin,const W::Identity& id){
    if(!validRotationPin(pin,id))return {};
    auto witness=encodeWitnessV2(pin.head,*id.registry);
    W::Writer w;w.u(RotationManifestMagic,4);w.u(1,2);w.digest(pin.checkpoint);
    w.u(witness->size(),2);w.bytes.insert(w.bytes.end(),witness->begin(),witness->end());seal(w);
    return std::move(w.bytes);
}
inline std::optional<Bytes> encodeRotation(const Recovery& state,const J::BoundLease& bound,const W::Identity& id){
    if(state.status!=Status::Ok||state.tail||state.needsManifest||!id.valid()||!id.generalizedMaterials||
       !state.root||!bound||!bound->source||!bound->finalRoot||!W::validPrior(*bound->finalRoot,id))return {};
    const auto tx=state.root->transaction();
    if(tx<=1||tx>MaxTransactions||state.witnesses.size()!=tx||state.requests.size()!=tx-1||
       bound->finalRoot->transaction()!=tx||W::rootHash(*bound->finalRoot)!=W::rootHash(*state.root)||
       state.requests.back().activation!=bound->id||state.requests.back().metadata.request.id!=state.highestRequest||
       state.witnesses.back()!=Receipt{tx,state.lastRecord,W::rootHash(*state.root),state.ledger})return {};
    auto snapshot=Codec::encode(bound,W::Kind::Snapshot,id.active,true);
    if(!snapshot||snapshot->size()>W::messageLimit(id.active))return {};
    W::Writer w;w.u(RotationCheckpointMagic,4);w.u(1,2);w.u(0,2);
    w.digest(W::identityHash(id.config,*id.registry));w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
    w.u(tx,8);w.u(state.highestRequest,8);
    w.u(snapshot->size(),4);w.bytes.insert(w.bytes.end(),snapshot->begin(),snapshot->end());
    for(size_t n=0;n<state.witnesses.size();++n){
        const auto& receipt=state.witnesses[n];
        auto bytes=encodeWitnessV2(receipt,*id.registry);
        if(!bytes||receipt.tx!=n+1)return {};
        w.u(bytes->size(),2);w.bytes.insert(w.bytes.end(),bytes->begin(),bytes->end());
        if(n){
            const auto& item=state.requests[n-1];
            if(item.receipt!=receipt||!validMetadata(item.metadata,item.activation))return {};
            W::activation(w,item.activation);auto meta=metadataBytes(item.metadata);
            w.u(meta.size(),2);w.bytes.insert(w.bytes.end(),meta.begin(),meta.end());
        }
    }
    seal(w);if(w.bytes.size()>RotationLimit)return {};
    return std::move(w.bytes);
}
inline std::optional<Recovery> decodeRotation(std::span<const uint8_t> bytes,const RotationPin& pin,const W::Identity& id){
    if(!id.valid()||!validRotationPin(pin,id)||bytes.size()>RotationLimit||
       !sealed(bytes)||W::hash(bytes)!=pin.checkpoint)return {};
    W::Reader r{bytes.first(bytes.size()-32)};
    if(r.u(4)!=RotationCheckpointMagic||r.u(2)!=1||r.u(2)||
       r.digest()!=W::identityHash(id.config,*id.registry)||r.u(8)!=id.fieldEpoch||r.u(8)!=id.domainEpoch||
       r.u(8)!=pin.head.tx)return {};
    auto high=r.u(8),n=r.u(4);
    if(!r.ok||!high||!n||n>W::messageLimit(id.active)||n>r.bytes.size()-r.pos)return {};
    auto decoded=Codec::decode(r.bytes.subspan(r.pos,size_t(n)),id,{},true);r.pos+=size_t(n);
    if(decoded.status!=W::Status::Ok||!decoded.value)return {};
    auto bound=decoded.value->bound();
    if(!bound||!bound->finalRoot||bound->finalRoot->transaction()!=pin.head.tx||
       W::rootHash(*bound->finalRoot)!=pin.head.root)return {};
    Recovery out{Status::Ok,bound->finalRoot,pin.head.ledger,pin.head.record};
    out.rotation=pin;out.compactedBound=bound;
    uint64_t tick=1;
    for(uint64_t tx=1;tx<=pin.head.tx;++tx){
        auto len=r.u(2);
        if(!r.ok||!len||len>ProductMarkerBytes||len>r.bytes.size()-r.pos)return {};
        auto receipt=decodeWitnessV2(r.bytes.subspan(r.pos,size_t(len)),*id.registry);r.pos+=size_t(len);
        if(!receipt||receipt->tx!=tx)return {};
        if(tx==1){
            if(receipt->ledger!=emptyLedger(id))return {};
        }else{
            auto activation=W::activation(r);auto size=r.u(2);
            if(!r.ok||!size||size>MaxMetadata||size>r.bytes.size()-r.pos)return {};
            auto metadata=readMetadata(r.bytes.subspan(r.pos,size_t(size)),activation);r.pos+=size_t(size);
            if(!metadata||!W::validId(activation,id,tick)||activation.content.nextTx!=tx||
               metadata->request.id<=out.highestRequest||
               metadata->key.sequence<=out.sequenceHighwater(metadata->key.scope))return {};
            // Material totals cannot decrease in a removal-only history.
            auto previous=out.witnesses.back().ledger.generalized();auto current=receipt->ledger.generalized();
            if(!previous||!current)return {};
            for(size_t i=0;i<previous->count;++i){
                const auto& item=previous->entries[i];bool found=false;
                for(size_t j=0;j<current->count;++j)if(current->entries[j].id==item.id&&current->entries[j].removed>=item.removed)found=true;
                if(!found)return {};
            }
            tick=activation.activationTick;out.highestRequest=metadata->request.id;
            out.requests.push_back({*metadata,activation,*receipt});
        }
        out.witnesses.push_back(*receipt);
    }
    if(!r.ok||r.pos!=r.bytes.size()||out.highestRequest!=high||out.witnesses.back()!=pin.head||
       out.requests.back().activation!=bound->id||out.root->tick()!=tick)return {};
    auto ledger=accumulate(out.witnesses[out.witnesses.size()-2].ledger,bound->source->sink,id);
    if(!ledger||*ledger!=pin.head.ledger)return {};
    auto canonical=encodeRotation(out,bound,id);
    if(!canonical||!equal(*canonical,bytes))return {};
    return out;
}
// Persistent empty lock file; OS lock is released on process termination.
// No deleting a lock inode, no second writer even across cooperating processes.
class ExclusiveWriter {
    int fd_=-1;
public:
    ExclusiveWriter()=default;
    ExclusiveWriter(const ExclusiveWriter&)=delete;
    ExclusiveWriter& operator=(const ExclusiveWriter&)=delete;
    ~ExclusiveWriter(){
        if(fd_>=0){
#ifdef _WIN32
            ::_close(fd_);
#else
            ::close(fd_);
#endif
        }
    }
    bool acquire(const fs::path& p){
        if(fd_>=0)return true;
#ifdef _WIN32
        int fd=-1;
        if(::_wsopen_s(&fd,p.c_str(),_O_CREAT|_O_BINARY|_O_RDWR,_SH_DENYRW,_S_IREAD|_S_IWRITE)!=0)return false;
        struct _stat64 st{};
        if(::_fstat64(fd,&st)!=0||st.st_size!=0||(st.st_mode&_S_IFMT)!=_S_IFREG){::_close(fd);return false;}
#else
        int fd=::open(p.c_str(),O_CREAT|O_RDWR|O_NOFOLLOW,0600);
        if(fd<0)return false;
        struct stat st{};
        if(::flock(fd,LOCK_EX|LOCK_NB)!=0||::fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size!=0){::close(fd);return false;}
#endif
        fd_=fd;return true;
    }
};
// Only an exclusive server-owned, separately provisioned test directory.
// GP010 SafePhysical and Access are reused; GP010's player path is not a terrain namespace.
// No client-controlled path or credentials. Policy must reject reparse/nonlocal paths.
class Journal {
    fs::path dir_;P::PhysicalPolicy policy_;W::Identity identity_;J::Root anchor_;
    bool enabled_;
    const std::shared_ptr<const DomainBoundaryPolicy> transition_;
    mutable ExclusiveWriter writer_;
    RotationTrust rotations_;
    const std::thread::id ownerThread_=std::this_thread::get_id();
    fs::path path(uint64_t tx,const char* suffix)const{return dir_/(std::to_string(tx)+suffix);}
    bool safe(const fs::path& p)const{return P::SafePhysical(p,policy_);}
    bool boundaryEnabled()const noexcept{return bool(transition_);}
    uint64_t boundaryTx()const noexcept{return transition_?transition_->priorReceipt().tx+1:0;}
    size_t recordLimit()const noexcept{return boundaryEnabled()?MaxRecord+4096+64:MaxRecord;}
    const W::Identity& identityFor(uint64_t tx)const noexcept{
        return transition_&&tx>=boundaryTx()?transition_->successorIdentity():identity_;
    }
    bool policyValid()const noexcept{
        return !transition_||(identity_.generalizedMaterials&&transition_->matchesArchive(identity_)&&
            transition_->priorReceipt().tx>1&&transition_->priorReceipt().tx<MaxTransactions&&
            transition_->priorRequestHighwater()!=0);
    }
    std::optional<Envelope> decodeRecord(std::span<const uint8_t> bytes,uint64_t tx,
        const J::Root& old,Digest previous,const J::BoundLease& boundaryPrior)const{
        auto e=transition_&&tx==boundaryTx()?transition_->decodeBoundary(bytes,boundaryPrior):
            decode(bytes,identityFor(tx),old,previous);
        if(!e||!e->bound||!e->bound->source||e->bound->source->base!=old)return {};
        if(transition_&&tx>=boundaryTx()&&(!e->metadata||!transition_->validateLive(e->bound,*e->metadata)))return {};
        return e;
    }
    bool gate(P::Access a)const{
        std::error_code ec;
        return std::this_thread::get_id()==ownerThread_&&enabled_&&a==P::Access::ServerInternal&&safe(dir_)&&fs::is_directory(dir_,ec)&&!ec&&
            anchor_&&identity_.valid()&&policyValid()&&!anchor_->transaction()&&!anchor_->tick()&&W::validPrior(*anchor_,identity_)&&safe(dir_/".writer.lock")&&writer_.acquire(dir_/".writer.lock");
    }
    bool absent(const fs::path& p)const{return safe(p)&&P::IsAbsent(p);}
    std::optional<Bytes> read(const fs::path& p,size_t limit)const{
        std::error_code ec;
        if(!safe(p)||!fs::is_regular_file(p,ec)||ec)return {};
        auto n=fs::file_size(p,ec);if(ec||!n||n>limit)return {};
        Bytes b(static_cast<size_t>(n));std::ifstream in(p,std::ios::binary);
        if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(n))||
           in.peek()!=std::char_traits<char>::eof()||in.bad())return {};
        return b;
    }
    bool put(const fs::path& pending,const fs::path& final,const Bytes& b,bool flushError=false)const{
        if(!absent(pending)||!absent(final)||!writeFile(pending,b,flushError))return false;
        auto observed=read(pending,b.size());
        if(!observed||!equal(*observed,b)||!absent(final)||!publish(pending,final))return false;
        observed=read(final,b.size());return observed&&equal(*observed,b);
    }
    bool matches(const fs::path& p,const Bytes& expected)const{
        auto b=read(p,markerLimit(identity_));return b&&equal(*b,expected);
    }
    bool trustValid()const{
        return validRotationTrust(rotations_,identity_)&&
            (!transition_||((!rotations_.active||rotations_.active->head.tx<boundaryTx())&&
                            (!rotations_.prepared||rotations_.prepared->head.tx<boundaryTx())));
    }
    // A prepared checkpoint without a published manifest has no authority.
    // A published marker MUST match an independently supplied pin; never
    // fall back to a convenient older chain on a missing/corrupt newest pin.
    std::optional<Recovery> rotated()const{
        if(!trustValid())return {};
        uint64_t selected=0;
        for(uint64_t tx=1;tx<=MaxTransactions;++tx)if(!absent(path(tx,".rotation")))selected=tx;
        if(!selected){
            if(rotations_.active)return {};
            return Recovery{Status::Ok,anchor_,emptyLedger(identity_)};
        }
        const RotationPin* pin=nullptr;
        if(rotations_.active&&rotations_.active->head.tx==selected)pin=&*rotations_.active;
        if(rotations_.prepared&&rotations_.prepared->head.tx==selected)pin=&*rotations_.prepared;
        if(!pin||(rotations_.active&&selected<rotations_.active->head.tx)||
           (transition_&&selected>=boundaryTx()))return {};
        auto expected=rotationMarker(*pin,identity_);
        auto markerBytes=read(path(selected,".rotation"),RotationMarkerLimit);
        auto checkpoint=read(path(selected,".checkpoint"),RotationLimit);
        if(!expected||!markerBytes||!equal(*expected,*markerBytes)||!checkpoint||
           !absent(path(selected,".rotation.pending"))||!absent(path(selected,".checkpoint.pending")))return {};
        return decodeRotation(*checkpoint,*pin,identity_);
    }
    bool filesKnown()const{
        std::error_code ec;size_t count=0;
        fs::directory_iterator it(dir_,ec),end;
        for(;!ec&&it!=end;it.increment(ec)){
            if(++count>(identity_.generalizedMaterials?10:6)*MaxTransactions+1)return false;
            const auto p=it->path();
            // The held lock's inode is intentionally not reopened under Windows deny sharing.
            if(p==dir_/".writer.lock")continue;
            bool known=false;
            for(uint64_t tx=1;tx<=MaxTransactions;++tx)
                for(auto s:{".record",".record.pending",".commit",".commit.pending",".manifest",".manifest.pending"})
                    if(p==path(tx,s))known=true;
            if(identity_.generalizedMaterials)for(uint64_t tx=2;tx<=MaxTransactions;++tx)
                for(auto s:{".checkpoint",".checkpoint.pending",".rotation",".rotation.pending"})
                    if(p==path(tx,s))known=true;
            if(!known||!safe(p)||!fs::is_regular_file(p,ec)||ec)return false;
            const auto size=fs::file_size(p,ec);
            const auto name=p.filename().string();
            const auto limit=name.find(".checkpoint")!=std::string::npos?RotationLimit:
                (name.find(".rotation")!=std::string::npos?RotationMarkerLimit:
                (name.find(".record")!=std::string::npos?recordLimit():markerLimit(identity_)));
            if(ec||size>limit)return false;
        }
        return !ec;
    }
public:
    Journal(fs::path dir,P::PhysicalPolicy policy,W::Identity identity,J::Root anchor,bool enabled,
            std::shared_ptr<const DomainBoundaryPolicy> transition={},RotationTrust rotations={}):
        dir_(std::move(dir)),policy_(std::move(policy)),identity_(std::move(identity)),anchor_(std::move(anchor)),enabled_(enabled),
        transition_(std::move(transition)),rotations_(std::move(rotations)){}
    Journal(const Journal&)=delete;Journal& operator=(const Journal&)=delete;
    Recovery recover(P::Access a,const Receipt* expected=nullptr)const{
        if(!gate(a))return {Status::Denied};
        if(!filesKnown())return {Status::Corrupt};
        auto initial=rotated();if(!initial)return {Status::Corrupt};
        Recovery out=std::move(*initial);bool ended=false,seenExpected=!expected;
        if(expected&&expected->tx<=out.root->transaction()){
            if(!expected->tx||out.witnesses[size_t(expected->tx-1)]!=*expected)return {Status::Corrupt};
            seenExpected=true;
        }
        if(transition_&&out.rotation&&out.root->transaction()+1==boundaryTx()){
            const auto& last=out.requests.back();
            if(!transition_->validateArchive(out.compactedBound,out.rotation->head,last.metadata,out.highestRequest))return {Status::Corrupt};
            out.boundaryPrior=out.compactedBound;
        }
        if(expected&&(!expected->tx||expected->tx>MaxTransactions||expected->ledger.isV2()!=identity_.generalizedMaterials))return {Status::Corrupt};
        for(uint64_t tx=out.root->transaction()+1;tx<=MaxTransactions;++tx){
            auto rp=path(tx,".record"),cp=path(tx,".commit"),mp=path(tx,".manifest");
            bool rec=!absent(rp),com=!absent(cp),man=!absent(mp);
            bool rpnd=!absent(path(tx,".record.pending")),cpnd=!absent(path(tx,".commit.pending")),
                mpnd=!absent(path(tx,".manifest.pending"));
            if(ended){if(rec||com||man||rpnd||cpnd||mpnd)return {Status::Corrupt};continue;}
            if((rec&&rpnd)||(com&&cpnd)||(man&&mpnd)||(!rec&&(com||man||cpnd||mpnd))||(!com&&(man||mpnd)))
                return {Status::Corrupt};
            if(!rec){out.tail=rpnd;ended=true;continue;}
            auto bytes=read(rp,recordLimit());if(!bytes)return {Status::Corrupt};
            auto e=decodeRecord(*bytes,tx,out.root,out.lastRecord,out.boundaryPrior);
            if(!e||e->bound->finalRoot->transaction()!=tx)return {Status::Corrupt};
            const auto request=e->bound->id.content.request.id;
            if(tx>1&&request<=out.highestRequest)return {Status::Corrupt};
            if(!com){out.tail=true;ended=true;continue;}
            if(e->metadata&&e->metadata->key.sequence<=out.sequenceHighwater(e->metadata->key.scope))return {Status::Corrupt};
            auto accumulated=accumulate(out.ledger,e->bound->source->sink,identityFor(tx));
            if(!accumulated)return {Status::Corrupt};
            Ledger next=*accumulated;
            if(!matches(cp,marker(CommitMagic,tx,*e,next)))return {Status::Corrupt};
            if(man&&!matches(mp,marker(ManifestMagic,tx,*e,next)))return {Status::Corrupt};
            out.root=e->bound->finalRoot;out.ledger=next;out.lastRecord=e->recordHash;
            out.highestRequest=request;
            out.witnesses.push_back({tx,out.lastRecord,W::rootHash(*out.root),out.ledger});
            if(transition_&&tx+1==boundaryTx()){
                const Receipt prior{tx,out.lastRecord,W::rootHash(*out.root),out.ledger};
                if(!transition_->validateArchive(e->bound,prior,e->metadata,out.highestRequest))return {Status::Corrupt};
                out.boundaryPrior=e->bound;
            }
            if(e->metadata)out.requests.push_back({*e->metadata,e->bound->id,
                Receipt{tx,out.lastRecord,W::rootHash(*out.root),out.ledger}});
            if(expected&&tx==expected->tx){
                seenExpected=(*expected==Receipt{tx,out.lastRecord,W::rootHash(*out.root),out.ledger});
                if(!seenExpected)return {Status::Corrupt};
            }
            if(!man){out.needsManifest=true;ended=true;}
        }
        if(!seenExpected||(transition_&&!out.boundaryPrior))return {Status::Corrupt}; // required acknowledged prefix missing or changed
        return out;
    }
    // Cold-start only: the pinned head was independently checked at admission.
    // Re-decode against the one actual live prior, not a detached shadow store.
    std::optional<ReplayRecord> readCommitted(P::Access a,const J::Root& prior,
                                    Ledger priorLedger,const Receipt& pinnedHead,Digest priorRecord={})const{
        auto head=recover(a,&pinnedHead);
        if(head.status!=Status::Ok||head.tail||head.needsManifest||!head.root||
           head.root->transaction()!=pinnedHead.tx||!prior||head.rotation||
           prior->transaction()>=pinnedHead.tx)return {};
        const auto tx=prior->transaction()+1;
        if(transition_&&tx>=boundaryTx())return {}; // requires explicit fresh activation
        auto raw=read(path(tx,".record"),MaxRecord);
        if(!raw)return {};
        auto e=decode(*raw,identity_,prior,priorRecord);
        if(!e||e->bound->finalRoot->transaction()!=tx)return {};
        auto accumulated=accumulate(priorLedger,e->bound->source->sink,identity_);
        if(!accumulated)return {};
        priorLedger=*accumulated;
        if(!matches(path(tx,".commit"),marker(CommitMagic,tx,*e,priorLedger))||
           !matches(path(tx,".manifest"),marker(ManifestMagic,tx,*e,priorLedger)))return {};
        Receipt result{tx,e->recordHash,W::rootHash(*e->bound->finalRoot),priorLedger};
        if(tx==pinnedHead.tx&&result!=pinnedHead)return {};
        return ReplayRecord{e->bound,result,e->metadata};
    }
    // Abort only a terminal uncommitted attempt. No committed bytes removed.
    Status abort(P::Access a){
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!v.tail)return Status::NotReady;
        auto tx=v.root->transaction()+1;
        for(auto s:{".commit.pending",".record",".record.pending"}){
            auto p=path(tx,s);if(absent(p))continue;
            std::error_code ec;if(!safe(p)||!fs::remove(p,ec)||ec)return Status::Io;
        }
        return syncDirectory(dir_)?Status::Ok:Status::Io;
    }
    // Owner-supplied real prior pointer is required; digest equality with recovery is
    // checked separately. This is a trusted-server seam, not a permit/authenticator.
    Status append(P::Access a,const J::Root& livePrior,const J::BoundLease& bound,
                  Receipt& receipt,Fault fault=Fault::None,const Stop& stop={},const std::optional<RequestMetadata>& metadata={}){
        receipt={};
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!livePrior||!bound||!bound->source||bound->source->base!=livePrior||!bound->finalRoot)return Status::Invalid;
        auto tx=bound->finalRoot->transaction();Digest previous=v.lastRecord;
        if(v.rotation&&tx<=v.rotation->head.tx){
            // Exact historic metadata/activation proof is retained. Never
            // execute a retired request even with a new J1 identifier.
            if(!metadata||tx<=1)return Status::Conflict;
            const auto* old=v.find(metadata->key);
            if(!old||old->metadata!=*metadata||old->activation!=bound->id||
               old->receipt.tx!=tx||W::rootHash(*bound->finalRoot)!=old->receipt.root)return Status::Conflict;
            auto canonical=encode(bound,identityFor(tx),metadata,v.witnesses[size_t(tx-2)].record);
            if(!canonical||W::hash(*canonical)!=old->receipt.record)return Status::Conflict;
            receipt=old->receipt;return Status::Duplicate;
        }
        if(identity_.generalizedMaterials&&tx<=v.root->transaction()){
            if(!tx)return Status::Conflict;
            if(tx==1)previous={};
            else if(v.rotation&&tx-1==v.rotation->head.tx)previous=v.rotation->head.record;
            else {auto prior=read(path(tx-1,".record"),recordLimit());if(!prior)return Status::Corrupt;previous=W::hash(*prior);}
        }
        std::optional<Bytes> bytes;
        if(transition_&&tx==boundaryTx()){
            if(!v.boundaryPrior||!metadata||previous!=transition_->priorReceipt().record||
               W::rootHash(*livePrior)!=transition_->priorReceipt().root)return Status::Conflict;
            // Bind the independently verified archive to the caller's exact
            // immutable live prior pointer, without changing its stamp.
            auto pinned=std::make_shared<J::BoundView>(*v.boundaryPrior);
            pinned->finalRoot=livePrior;
            bytes=transition_->encodeBoundary(pinned,bound,*metadata);
        }else{
            if(transition_&&tx>=boundaryTx()&&(!metadata||!transition_->validateLive(bound,*metadata)))return Status::Invalid;
            bytes=encode(bound,identityFor(tx),metadata,previous);
        }
        if(!bytes)return Status::Invalid;
        if(tx<=v.root->transaction()){
            if(!tx)return Status::Conflict;
            auto existing=read(path(tx,".record"),recordLimit());
            // Old duplicates never change accounting, only latest yields a receipt.
            if(!existing||!equal(*existing,*bytes))return Status::Conflict;
            if(tx==v.root->transaction()&&!v.needsManifest){
                // If a prior rename was visible but its directory sync failed,
                // re-establish the barrier before issuing a duplicate receipt.
                if(!syncDirectory(dir_))return Status::Io;
                receipt={tx,v.lastRecord,W::rootHash(*v.root),v.ledger};
            }
            return Status::Duplicate;
        }
        if(v.tail||v.needsManifest)return Status::NotReady;
        if(tx>MaxTransactions)return Status::Full;
        if(tx!=v.root->transaction()+1||W::rootHash(*livePrior)!=W::rootHash(*v.root)||
           (tx>1&&bound->id.content.request.id<=v.highestRequest))return Status::Conflict;
        auto e=decodeRecord(*bytes,tx,v.root,v.lastRecord,v.boundaryPrior);if(!e)return Status::Invalid;
        if(e->metadata&&e->metadata->key.sequence<=v.sequenceHighwater(e->metadata->key.scope))return Status::Conflict;
        auto accumulated=accumulate(v.ledger,e->bound->source->sink,identityFor(tx));
        if(!accumulated)return Status::Full;
        Ledger next=*accumulated;
        auto hit=[&](Fault stage){if(fault!=stage)return false;if(stop)stop(stage);return true;};
        if(hit(Fault::BeforePrepare))return Status::Interrupted;
        auto pending=path(tx,".record.pending");
        if(fault==Fault::PartialRecord){
            if(!absent(pending)||!writeFile(pending,std::span<const uint8_t>(*bytes).first(bytes->size()/2)))return Status::Io;
            hit(Fault::PartialRecord);return Status::Interrupted;
        }
        if(!put(pending,path(tx,".record"),*bytes,fault==Fault::FlushError))return Status::Io;
        if(hit(Fault::AfterPrepare))return Status::Interrupted;
        if(!put(path(tx,".commit.pending"),path(tx,".commit"),marker(CommitMagic,tx,*e,next)))return Status::Io;
        if(hit(Fault::AfterCommit))return Status::Interrupted;
        if(!put(path(tx,".manifest.pending"),path(tx,".manifest"),marker(ManifestMagic,tx,*e,next)))return Status::Io;
        if(hit(Fault::AfterManifest))return Status::Interrupted;
        receipt={tx,e->recordHash,W::rootHash(*e->bound->finalRoot),next};return Status::Ok;
    }
private:
    friend class DurableOwner;
    bool removeKnown(const fs::path& p)const{
        if(absent(p))return true;
        std::error_code ec;return safe(p)&&fs::remove(p,ec)&&!ec&&syncDirectory(dir_);
    }
    std::optional<RotationPin> prepareRotation(P::Access a,const J::BoundLease& bound,const Receipt& witness){
        if(transition_||!identity_.generalizedMaterials)return {};
        auto v=recover(a,&witness);
        if(v.status!=Status::Ok||!v.root||v.root->transaction()!=witness.tx||
           (v.rotation&&v.rotation->head.tx>=witness.tx))return {};
        auto bytes=encodeRotation(v,bound,identity_);if(!bytes)return {};
        RotationPin pin{witness,W::hash(*bytes)};
        auto tx=witness.tx;
        if(!absent(path(tx,".rotation")))return {};
        // Only scratch files of an unpublished rotation may be cleared;
        // never touch a record/commit/manifest on this path.
        if(!removeKnown(path(tx,".checkpoint.pending"))||!removeKnown(path(tx,".rotation.pending")))return {};
        auto existing=read(path(tx,".checkpoint"),RotationLimit);
        if(existing){if(!equal(*existing,*bytes))return {};}
        else if(!put(path(tx,".checkpoint.pending"),path(tx,".checkpoint"),*bytes))return {};
        return pin;
    }
    Status commitRotation(P::Access a,const J::BoundLease& bound,const RotationPin& pin,
                          RotationFault fault,const RotationStop& stop){
        if(transition_||!identity_.generalizedMaterials||!validRotationPin(pin,identity_))return Status::Denied;
        auto v=recover(a,&pin.head);
        if(v.status!=Status::Ok||!v.root||v.root->transaction()!=pin.head.tx||
           (v.rotation&&v.rotation->head.tx>=pin.head.tx))return Status::Conflict;
        auto expected=encodeRotation(v,bound,identity_);
        auto disk=read(path(pin.head.tx,".checkpoint"),RotationLimit);
        if(!expected||!disk||!equal(*expected,*disk)||W::hash(*disk)!=pin.checkpoint||
           !decodeRotation(*disk,pin,identity_))return Status::Corrupt;
        auto markerBytes=rotationMarker(pin,identity_);
        if(!markerBytes)return Status::Invalid;
        auto hit=[&](RotationFault point){if(fault!=point)return false;if(stop)stop(point);return true;};
        if(hit(RotationFault::BeforeMarker))return Status::Interrupted;
        // Caller persisted the exact pin independently before this call.
        if(!put(path(pin.head.tx,".rotation.pending"),path(pin.head.tx,".rotation"),*markerBytes))return Status::Io;
        rotations_={pin,{}};
        if(hit(RotationFault::AfterMarker))return Status::Interrupted;
        return pruneRotation(a,pin.head,fault,stop);
    }
    Status pruneRotation(P::Access a,const Receipt& witness,RotationFault fault,const RotationStop& stop){
        if(transition_)return Status::Denied;
        auto v=recover(a,&witness);
        if(v.status!=Status::Ok)return v.status;
        if(!v.rotation||v.tail||v.needsManifest||!v.root||v.root->transaction()!=witness.tx)return Status::NotReady;
        const auto base=v.rotation->head.tx;
        // The validated replacement is durable and still protected by the
        // independently pinned manifest. Only the exact obsolete prefix
        // and older rotation generations are eligible.
        bool hit=false;
        for(uint64_t tx=1;tx<=base;++tx){
            for(auto suffix:{".record",".commit",".manifest",".record.pending",".commit.pending",".manifest.pending"}){
                auto p=path(tx,suffix);if(absent(p))continue;
                if(!removeKnown(p))return Status::Io;
                if(!hit&&fault==RotationFault::DuringPrune){hit=true;if(stop)stop(fault);return Status::Interrupted;}
            }
            if(tx<base)for(auto suffix:{".checkpoint",".checkpoint.pending",".rotation",".rotation.pending"})
                if(!removeKnown(path(tx,suffix)))return Status::Io;
        }
        auto after=recover(a,&witness);
        return after.status==Status::Ok&&after.rotation==v.rotation&&after.witnesses==v.witnesses&&
            after.highestRequest==v.highestRequest?Status::Ok:Status::Corrupt;
    }
public:
    // Missing terminal manifest is recoverable only after validating the durable
    // commit and its full predecessor chain. Pending manifest is never trusted.
    Status finishCheckpoint(P::Access a){
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!v.needsManifest)return Status::NotReady;
        auto tx=v.root->transaction();
        auto pending=path(tx,".manifest.pending");
        if(!absent(pending)){std::error_code ec;if(!safe(pending)||!fs::remove(pending,ec)||ec||!syncDirectory(dir_))return Status::Io;}
        auto bytes=marker(ManifestMagic,tx,v.lastRecord,W::rootHash(*v.root),v.ledger);
        return put(pending,path(tx,".manifest"),bytes)?Status::Ok:Status::Io;
    }
};
} // namespace pwg::field::a2::f5
