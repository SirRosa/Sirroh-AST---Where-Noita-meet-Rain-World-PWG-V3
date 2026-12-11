// K40-A: once-per-admission terrain dependency value on the existing
// authenticated owner channel. Not a request, gameplay receipt or new clock.
// Syntax validation does not replace bindTerrainAction on verified geometry
// and the independently trusted AST definition/catalogue.
#pragma once
#include "J3ClientDomain32.h"
#include "Traversal/NativeAstReachAck.h"

namespace pwg::field::traversal32 {struct FieldFrame;}
namespace d32::vaultowner {struct DefinitionRun;}
namespace d32::terrain::j3::traversalwire {
inline constexpr uint32_t Magic=0x31445450u; // PTD1
inline constexpr uint8_t Version=1,VersionWithStart=2,VersionWithHop=3,VersionNativeFront=4;
inline constexpr size_t StartBytes=24,HopBytes=8,NativeFrontBytes=1+11*8;
inline constexpr size_t HeaderBytes=5+12*8+148+1;
inline constexpr size_t RoleBytes=8+16+9*32+8+1+8+4*8+1+8;
inline constexpr size_t MaxBytes=HeaderBytes+StartBytes+HopBytes+tr::RoleCount*RoleBytes;
static_assert(MaxBytes<2048);

inline bool validActivation(const j::ActivationId& a,const tr::Scope& scope){
    const auto& c=a.content;
    return c.request.world==scope.world&&c.request.domainEpoch==scope.domainEpoch&&
        c.request.fieldEpoch&&c.nextTx&&c.baseTx!=UINT64_MAX&&c.nextTx==c.baseTx+1&&
        c.job&&c.geometryRevision&&c.origin.revision&&c.origin.radius>=0&&c.origin.radius<=8&&
        std::any_of(c.digest.begin(),c.digest.end(),[](auto n){return n!=0;})&&
        a.activationTick&&a.completedDomainTick==a.activationTick-1&&a.nativeOutputFrame>=0&&
        uint64_t(a.nativeOutputFrame)>=a.completedDomainTick&&a.nativeOutputFrame<=INT32_MAX;
}
inline bool validTarget(const tr::TerrainTargetDescriptor& t,const j::ActivationId& a){
    const auto& k=t.feature;const auto& c=a.content;
    if(t.activation!=a||k.fieldEpoch!=c.request.fieldEpoch||k.originRevision!=c.origin.revision||
       k.start!=t.run.a||k.direction!=t.run.direction||k.direction>3||t.run.a==t.run.b||
       t.parameter>tr::ParameterOne)return false;
    for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
        const auto key=f::neighbor(k.owner,x,z);const auto& s=k.halo[size_t((z+1)*3+x+1)];
        if(!key||s.key!=*key||s.epoch!=k.fieldEpoch||!s.revision)return false;
    }
    // Local contour coordinates only. These arithmetic checks cannot prove
    // existence, material, reach or clearance; the actual closure must.
    auto point=[](f::Point p){return p.x>=-1024&&p.x<=1024&&p.z>=-1024&&p.z<=1024;};
    if(!point(t.run.a)||!point(t.run.b)||!point(t.run.ghostBefore)||!point(t.run.ghostAfter))return false;
    const auto dx=int64_t(t.run.b.x)-t.run.a.x,dz=int64_t(t.run.b.z)-t.run.a.z;
    return k.direction==0?(dx>0&&!dz):k.direction==1?(!dx&&dz>0):
        k.direction==2?(dx<0&&!dz):(!dx&&dz<0);
}
namespace detail {
inline constexpr uint32_t CutoverValueMagic=0x31435450u; // PTC1, never ordinary admission
inline constexpr uint32_t ReachPreviewMagic=0x31525050u; // PPR1, presentation only
inline std::optional<wire::Bytes> encodeValue(const TerrainActionDependency& d,bool cutover,bool preview=false,bool allowNative=false){
    const bool native=bool(d.nativeFront);
    if(native&&(!allowNative||preview||!d.initial||d.predecessor||
       !d.nativeFront->valid()||d.nativeFront->body.epoch!=d.scope.domainEpoch||
       std::any_of(d.targets.begin(),d.targets.end(),[](const auto& t){return bool(t);})||
       tr::nativeExplicitSuccessorAsset(d.asset)||tr::nativeLowerDropAsset(d.asset)||
       tr::nativeVerticalStartAsset(d.asset)||tr::nativeVerticalSuccessAsset(d.asset)||
       d.asset==5||d.asset==6||d.asset==11||vaultRunAsset(d.asset)))return {};
    // Preview dates describe validity, not a scheduled physical start.
    if(preview&&(cutover||!tr::nativeVerticalHopAsset(d.asset)||!d.targets[0]||
       !d.targets[unsigned(tr::Role::Support)]||d.targets[unsigned(tr::Role::Back)]||
       d.targets[unsigned(tr::Role::Landing)]||d.expires<=d.start||d.expires-d.start>300))return {};
    if(!d.scope.valid()||!d.sequence||!d.start||d.expires<=d.start||
       !d.definition||!d.definitionRevision||!d.asset||!d.assetRevision||!d.profile||(d.initial&&!d.initial->valid()))return {};
    const bool hop=tr::nativeExplicitSuccessorAsset(d.asset);
    if((tr::nativeLowerDropAsset(d.asset)||tr::nativeVerticalStartAsset(d.asset))&&(!d.initial||cutover))return {};
    if((d.asset==11||d.asset==6)&&(cutover||!(d.asset==6?vault11DependencyShape<6>(d):vault11DependencyShape(d))))return {};
    if(vaultRunAsset(d.asset)&&(cutover||!vaultRunDependencyShape(d)))return {};
    if(d.asset==5&&(cutover||!vault5DependencyShape(d)))return {};
    if(hop?(!d.initial||!d.predecessor||d.predecessor>=d.sequence||cutover):bool(d.predecessor))return {};
    const j::ActivationId* activation=native?&d.nativeFront->activation:nullptr;uint8_t mask=native?tr::bit(tr::Role::Front):0;
    for(unsigned i=0;i<tr::RoleCount;++i)if(d.targets[i]){
        if(!activation)activation=&d.targets[i]->activation;
        if(!validTarget(*d.targets[i],*activation))return {};
        mask|=uint8_t(1u<<i);
    }
    if((tr::nativeLowerDropAsset(d.asset)||tr::nativeVerticalStartAsset(d.asset))&&mask!=tr::bit(tr::Role::Front))return {};
    if(tr::nativeVerticalSuccessAsset(d.asset)&&mask!=(tr::bit(tr::Role::Front)|tr::bit(tr::Role::Support)))return {};
    if(tr::nativeVerticalStartAsset(d.asset)&&(d.definition/2!=d.asset||
       d.targets[0]->run.direction!=(d.definition%2?1:3)))return {};
    if(!activation||!validActivation(*activation,d.scope)||(!cutover&&d.start<activation->activationTick)||
       (native&&cutover&&d.start>activation->completedDomainTick))return {};
    wire::Writer w(MaxBytes);
    auto i32=[&](int32_t n){w.u(std::bit_cast<uint32_t>(n),4);};
    auto i64=[&](int64_t n){w.u(std::bit_cast<uint64_t>(n),8);};
    auto key=[&](f::Key k){i64(k.x);i64(k.z);};
    auto point=[&](f::Point p){i32(p.x);i32(p.z);};
    w.u(preview?ReachPreviewMagic:cutover?CutoverValueMagic:Magic,4);w.u(native?VersionNativeFront:hop?VersionWithHop:d.initial?VersionWithStart:Version,1);
    for(auto n:{d.scope.world,d.scope.domainEpoch,d.scope.pawn,d.scope.pawnEpoch,
        d.sequence,d.start,d.expires,d.definition,d.definitionRevision,d.asset,d.assetRevision,d.profile})w.u(n,8);
    const auto& a=*activation;const auto& c=a.content;
    for(auto n:{c.request.world,c.request.fieldEpoch,c.request.domainEpoch,c.request.id,
        c.baseTx,c.nextTx,c.job,c.geometryRevision})w.u(n,8);
    key(c.origin.chunk);w.u(c.origin.revision,8);i32(c.origin.radius);
    for(auto n:c.digest)w.u(n,1);
    w.u(a.completedDomainTick,8);w.u(a.activationTick,8);i64(a.nativeOutputFrame);
    w.u(mask,1);
    if(d.initial){
        w.u(d.initial->section,8);w.u(std::bit_cast<uint64_t>(d.initial->position),8);
        w.u(std::bit_cast<uint64_t>(d.initial->rate),8);
    }
    if(hop)w.u(d.predecessor,8);
    for(const auto& item:d.targets)if(item){
        const auto& t=*item;const auto& k=t.feature;
        w.u(k.fieldEpoch,8);key(k.owner);
        for(const auto& s:k.halo){key(s.key);w.u(s.epoch,8);w.u(s.revision,8);}
        point(k.start);w.u(k.direction,1);w.u(k.originRevision,8);
        point(t.run.ghostBefore);point(t.run.a);point(t.run.b);point(t.run.ghostAfter);
        w.u(t.run.direction,1);w.u(t.parameter,8);
    }
    if(native){
        const auto& t=*d.nativeFront;const auto& ref=t.ref;
        w.u(uint8_t(ref.source),1);
        for(auto n:{ref.owner,ref.generation,ref.feature,ref.bundle})w.u(n,8);
        w.u(std::bit_cast<uint64_t>(ref.parameter),8);
        for(auto n:{t.body.epoch,t.body.id,t.shapeRevision,t.capabilities})w.u(n,8);
        w.u(std::bit_cast<uint64_t>(t.localAnchor.x),8);w.u(std::bit_cast<uint64_t>(t.localAnchor.z),8);
    }
    if(w.b.size()!=HeaderBytes+(d.initial?StartBytes:0)+(hop?HopBytes:0)+(native?NativeFrontBytes:size_t(std::popcount(unsigned(mask)))*RoleBytes))return {};
    return std::move(w.b);
}
inline std::optional<TerrainActionDependency> decodeValue(std::span<const uint8_t> bytes,bool cutover,bool preview=false,bool allowNative=false){
    if(bytes.size()<HeaderBytes+std::min(RoleBytes,StartBytes+NativeFrontBytes)||bytes.size()>MaxBytes)return {};
    wire::Reader r(bytes);
    if(r.u(4)!=(preview?ReachPreviewMagic:cutover?CutoverValueMagic:Magic))return {};
    const auto version=r.u(1);const bool native=version==VersionNativeFront;
    if(native?(!allowNative||preview):(version!=Version&&version!=VersionWithStart&&version!=VersionWithHop))return {};
    const bool hop=version==VersionWithHop;
    if(hop&&cutover)return {};
    auto i32=[&](){return std::bit_cast<int32_t>(uint32_t(r.u(4)));};
    auto i64=[&](){return std::bit_cast<int64_t>(r.u(8));};
    auto key=[&](){return f::Key{i64(),i64()};};
    auto point=[&](){return f::Point{i32(),i32()};};
    TerrainActionDependency d;
    d.scope={r.u(8),r.u(8),r.u(8),r.u(8)};
    d.sequence=r.u(8);d.start=r.u(8);d.expires=r.u(8);d.definition=r.u(8);d.definitionRevision=r.u(8);
    d.asset=r.u(8);d.assetRevision=r.u(8);d.profile=r.u(8);
    j::ActivationId a;auto& c=a.content;
    c.request={r.u(8),r.u(8),r.u(8),r.u(8)};c.baseTx=r.u(8);c.nextTx=r.u(8);
    c.job=r.u(8);c.geometryRevision=r.u(8);c.origin.chunk=key();c.origin.revision=r.u(8);c.origin.radius=i32();
    for(auto& n:c.digest)n=uint8_t(r.u(1));
    a.completedDomainTick=r.u(8);a.activationTick=r.u(8);a.nativeOutputFrame=i64();
    const auto mask=uint8_t(r.u(1));
    if(!r.ok()||!mask||(mask&0xf0)||(native&&mask!=tr::bit(tr::Role::Front))||bytes.size()!=HeaderBytes+(version!=Version?StartBytes:0)+(hop?HopBytes:0)+(native?NativeFrontBytes:size_t(std::popcount(unsigned(mask)))*RoleBytes))return {};
    if(version!=Version){
        d.initial=TerrainStartClip{r.u(8),std::bit_cast<double>(r.u(8)),std::bit_cast<double>(r.u(8))};
        if(!d.initial->valid())return {};
    }
    if(hop)d.predecessor=r.u(8);
    if(hop!=tr::nativeExplicitSuccessorAsset(d.asset))return {};
    for(unsigned i=0;!native&&i<tr::RoleCount;++i)if(mask&(1u<<i)){
        tr::TerrainTargetDescriptor t;t.activation=a;auto& k=t.feature;
        k.fieldEpoch=r.u(8);k.owner=key();
        for(auto& s:k.halo){s.key=key();s.epoch=r.u(8);s.revision=r.u(8);}
        k.start=point();k.direction=uint8_t(r.u(1));k.originRevision=r.u(8);
        t.run.ghostBefore=point();t.run.a=point();t.run.b=point();t.run.ghostAfter=point();
        t.run.direction=uint8_t(r.u(1));t.parameter=r.u(8);
        d.targets[i]=std::move(t);
    }
    if(native){
        NativeActionTarget32 t;t.activation=a;
        t.ref.source=static_cast<tr::Source>(r.u(1));
        t.ref.owner=r.u(8);t.ref.generation=r.u(8);t.ref.feature=r.u(8);t.ref.bundle=r.u(8);
        t.ref.parameter=std::bit_cast<double>(r.u(8));
        t.body={r.u(8),r.u(8)};t.shapeRevision=r.u(8);t.capabilities=r.u(8);
        t.localAnchor={std::bit_cast<double>(r.u(8)),std::bit_cast<double>(r.u(8))};
        d.nativeFront=std::move(t);
    }
    if(!r.done())return {};
    auto canonical=encodeValue(d,cutover,preview,allowNative);
    if(!canonical||canonical->size()!=bytes.size()||!std::equal(canonical->begin(),canonical->end(),bytes.begin()))return {};
    return d;
}

} // namespace detail
inline std::optional<wire::Bytes> encode(const TerrainActionDependency& d,wire::TraversalReceipt mode=wire::TraversalReceipt::Version1){
    return wire::hasActions(mode)?detail::encodeValue(d,false,false,mode==wire::TraversalReceipt::Version2Owners):std::nullopt;
}
inline std::optional<TerrainActionDependency> decode(std::span<const uint8_t> bytes,wire::TraversalReceipt mode=wire::TraversalReceipt::Version1){
    return wire::hasActions(mode)?detail::decodeValue(bytes,false,false,mode==wire::TraversalReceipt::Version2Owners):std::nullopt;
}

// A Far Hop reach preview reuses the bounded target/chooser representation,
 // but has its own magic. It cannot be decoded by normal action admission
 // or by cutover, and does not reserve a physical start tick.
inline std::optional<wire::Bytes> encodeReachPreview(const TerrainActionDependency& d){
    return detail::encodeValue(d,false,true);
}
inline std::optional<TerrainActionDependency> decodeReachPreview(std::span<const uint8_t> bytes){
    return detail::decodeValue(bytes,false,true);
}

// Presentation-only revocation. Scope and exact preview sequence are
// sufficient because the recipient can only clear its own matching preview.
// This value never participates in action/ACK/cutover decoding.
struct ReachCancel {tr::Scope scope;uint64_t sequence=0;};
inline constexpr uint32_t ReachCancelMagic=0x31435250u; // PRC1
inline constexpr size_t ReachCancelBytes=4+5*8;
inline std::optional<wire::Bytes> encodeReachCancel(const ReachCancel& c){
    if(!c.scope.valid()||!c.sequence)return {};
    wire::Writer w(ReachCancelBytes);w.u(ReachCancelMagic,4);
    for(auto n:{c.scope.world,c.scope.domainEpoch,c.scope.pawn,c.scope.pawnEpoch,c.sequence})w.u(n,8);
    if(w.b.size()!=ReachCancelBytes)return {};
    return std::move(w.b);
}
inline std::optional<ReachCancel> decodeReachCancel(std::span<const uint8_t> bytes){
    if(bytes.size()!=ReachCancelBytes)return {};
    wire::Reader r(bytes);if(r.u(4)!=ReachCancelMagic)return {};
    ReachCancel c{{r.u(8),r.u(8),r.u(8),r.u(8)},r.u(8)};
    if(!r.done()||!c.scope.valid()||!c.sequence)return {};
    return c;
}

// Cutover-only canonical payload. Syntax is NOT a proof or admission:
// the owner must match the exact prior admitted dependency, reconstruct
// CP71 against both verified leases and the actual held state, then stage
// the result until the existing cutover commits. No standalone RPC.
struct StaticGripTransfer {TerrainActionDependency previous,next;};
inline constexpr uint32_t TransferMagic=0x31524754u; // TGR1
inline constexpr size_t TransferHeader=9;
inline constexpr size_t TransferValueMax=HeaderBytes+StartBytes+RoleBytes;
inline constexpr size_t TransferMax=TransferHeader+2*TransferValueMax;
static_assert(TransferMax<2048);
inline bool transferSyntax(const StaticGripTransfer& t){
    const auto& a=t.previous;const auto& b=t.next;
    if(!a.targets[0]||!b.targets[0]||a.scope!=b.scope||a.sequence!=b.sequence||
       a.start!=b.start||a.expires!=b.expires||a.profile!=b.profile||
       a.definition!=b.definition||a.definitionRevision!=b.definitionRevision||
       a.asset!=b.asset||a.assetRevision!=b.assetRevision||bool(a.initial)!=bool(b.initial))return false;
    if(a.initial&&(a.initial->section!=b.initial->section||a.initial->position!=b.initial->position||
                  a.initial->rate!=b.initial->rate))return false;
    for(unsigned i=1;i<tr::RoleCount;++i)if(a.targets[i]||b.targets[i])return false;
    const auto& x=a.targets[0]->activation;const auto& y=b.targets[0]->activation;
    const auto& u=x.content;const auto& v=y.content;
    if(!validActivation(x,a.scope)||!validActivation(y,b.scope)||
       a.start>y.completedDomainTick||x.activationTick>y.completedDomainTick||
       y.activationTick>=a.expires||v.baseTx!=u.nextTx||u.origin!=v.origin||
       u.request.fieldEpoch!=v.request.fieldEpoch||u.geometryRevision==UINT64_MAX||
       v.geometryRevision!=u.geometryRevision+1||y.nativeOutputFrame<=x.nativeOutputFrame)return false;
    for(const auto* d:{&*a.targets[0],&*b.targets[0]})
        if(d->run.direction!=2||(d->parameter!=0&&d->parameter!=tr::ParameterOne))return false;
    return true;
}
inline std::optional<wire::Bytes> encodeTransfer(const StaticGripTransfer& t){
    if(!transferSyntax(t))return {};
    auto a=detail::encodeValue(t.previous,true);auto b=detail::encodeValue(t.next,true);
    if(!a||!b||a->size()>TransferValueMax||b->size()>TransferValueMax)return {};
    wire::Writer w(TransferMax);w.u(TransferMagic,4);w.u(1,1);w.u(a->size(),2);w.u(b->size(),2);
    w.b.insert(w.b.end(),a->begin(),a->end());w.b.insert(w.b.end(),b->begin(),b->end());
    return std::move(w.b);
}
inline std::optional<StaticGripTransfer> decodeTransfer(std::span<const uint8_t> bytes){
    if(bytes.size()<TransferHeader||bytes.size()>TransferMax)return {};
    wire::Reader r(bytes);
    if(r.u(4)!=TransferMagic||r.u(1)!=1)return {};
    const auto a=r.u(2);const auto b=r.u(2);
    if(!r.ok()||a>TransferValueMax||b>TransferValueMax||TransferHeader+a+b!=bytes.size())return {};
    auto x=detail::decodeValue(bytes.subspan(TransferHeader,size_t(a)),true);
    auto y=detail::decodeValue(bytes.subspan(TransferHeader+size_t(a),size_t(b)),true);
    if(!x||!y)return {};
    StaticGripTransfer t{*x,*y};auto canonical=encodeTransfer(t);
    if(!canonical||!std::equal(canonical->begin(),canonical->end(),bytes.begin(),bytes.end()))return {};
    return t;
}

// Bounded dependency index of the existing replica owner. It contains only
// immutable, already admitted value dependencies, not simulation/history
// of physics or presentation. Never resolve a newer geometry for an older
// stamp. Retire only on an explicit owner-proved history floor.
enum class Admission {Accepted,Duplicate,Rejected,Full};
struct Definition {
    tr::ActionDefinition action;
    std::array<uint8_t,tr::PhaseCount> required{},grips{};
};
// Shared immutable catalogue gate used by local graph and dependency binding.
// No manufactured capability from body shape or resolution.
inline bool nativeFrontDefinition(const Definition& trusted){
    constexpr auto front=tr::bit(tr::Role::Front);
    const auto& a=trusted.action;
    return (a.asset==94||a.asset==95||a.asset==1||a.asset==2)&&a.id/2==a.asset&&a.valid()&&
        a.velocitySpace==tr::RootVelocitySpace::World&&
        trusted.required==std::array<uint8_t,tr::PhaseCount>{front,front,0,0}&&
        trusted.grips==std::array<uint8_t,tr::PhaseCount>{0,front,0,0}&&
        a.modes==std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}&&
        a.supportRoles[0]==tr::Role::Front&&a.supportRoles[1]==tr::Role::Front;
}
// Single-front, fresh airborne Catch only. The plan is reconstructed from
// the independently trusted catalogue and verified native binding, not
// supplied by the packet. No new action type or successor is enabled.
inline std::optional<wire::ActionDependency> bindNativeFront(const TerrainActionDependency& d,
        const Definition& trusted,const GeometryClosure& closure,bool continued=false){
    const auto& a=trusted.action;
    if(!nativeFrontDefinition(trusted)||!d.nativeFront||!d.nativeFront->valid()||d.nativeFront->activation!=closure.bound()->id||
       !(continued?detail::encodeValue(d,true,false,true):encode(d,wire::TraversalReceipt::Version2Owners))||
       d.definition!=a.id||d.definitionRevision!=a.revision||d.asset!=a.asset||
       d.assetRevision!=a.assetRevision||d.profile!=a.profile||!d.initial||d.initial->position>=a.length||
       d.expires-d.start>300)return {};
    const auto source=d.nativeFront->ref.source;
    if((a.asset==1||a.asset==2)?(source!=tr::Source::POI||d.nativeFront->capabilities!=4):
       (source!=tr::Source::Body||!(d.nativeFront->capabilities&uint64_t(1))))return {};
    wire::ActionDependency out;out.definition=a;
    auto& p=out.plan;p.scope=d.scope;p.sequence=d.sequence;p.startTick=d.start;p.expiresTick=d.expires;
    p.profile=d.profile;p.required=trusted.required;p.grips=trusted.grips;p.targets[0]=d.nativeFront->ref;
    return p.valid()?std::optional<wire::ActionDependency>(out):std::nullopt;
}
// Local, immutable witness. Creation is defined in NativeDependencyAdmission32.h
// against the independently admitted historical frame and clearance. It is not
// serialized and cannot be synthesized from a wire-only action.
class NativeFrontWitness final {
    wire::GeometryStamp geometry_;Key capsule_;uint64_t frame_;
    wire::Bytes canonical_;wire::ActionDependency bound_;
    NativeFrontWitness(wire::GeometryStamp geometry,Key capsule,uint64_t frame,
                       wire::Bytes bytes,wire::ActionDependency bound):
        geometry_(geometry),capsule_(capsule),frame_(frame),canonical_(std::move(bytes)),bound_(std::move(bound)){}
    friend class Dependencies;
public:
    // The existing authority queue may only send the exact witnessed value,
    // in the same completed frame and geometry. No generic caller-supplied permit.
    bool authorizes(std::span<const uint8_t> bytes,const j::BoundLease& lease,uint64_t tick)const{
        const auto d=decode(bytes,wire::TraversalReceipt::Version2Owners);
        return lease&&d&&d->nativeFront&&d->nativeFront->activation==lease->id&&
            geometry_.world==lease->id.content.request.world&&geometry_.fieldEpoch==lease->id.content.request.fieldEpoch&&
            geometry_.transaction==lease->id.content.nextTx&&geometry_.job==lease->id.content.job&&
            geometry_.activationTick==lease->id.activationTick&&geometry_.digest==lease->id.content.digest&&
            frame_==tick&&canonical_.size()==bytes.size()&&std::equal(bytes.begin(),bytes.end(),canonical_.begin());
    }
    static std::optional<NativeFrontWitness> prove(const TerrainActionDependency&,const Definition&,
        const GeometryClosure&,const ObjectAdmission&,const wire::Packet&,const Roster&,uint64_t,
        const pwg::field::traversal32::FieldFrame&,tr::FeatureCoverage,
        const std::function<bool(Key)>&);
};
// The three independently captured moving Vault types in NP10 require a local physical
// witness; native-front and other static actions retain existing policy.
class StaticVaultWitness final {
    wire::GeometryStamp geometry_;Key capsule_;uint64_t frame_;
    wire::Bytes canonical_;wire::ActionDependency bound_;
    StaticVaultWitness(wire::GeometryStamp geometry,Key capsule,uint64_t frame,
            wire::Bytes bytes,wire::ActionDependency bound):
        geometry_(geometry),capsule_(capsule),frame_(frame),canonical_(std::move(bytes)),bound_(std::move(bound)){}
    friend class Dependencies;
public:
    bool authorizes(std::span<const uint8_t> bytes,const j::BoundLease& lease,uint64_t tick)const{
        const auto d=decode(bytes,wire::TraversalReceipt::Version2Owners);
        return lease&&d&&!d->nativeFront&&vaultRunAsset(d->asset)&&d->targets[0]&&d->targets[0]->activation==lease->id&&
            geometry_.world==lease->id.content.request.world&&geometry_.fieldEpoch==lease->id.content.request.fieldEpoch&&
            geometry_.transaction==lease->id.content.nextTx&&geometry_.job==lease->id.content.job&&
            geometry_.activationTick==lease->id.activationTick&&geometry_.digest==lease->id.content.digest&&
            frame_==tick&&canonical_.size()==bytes.size()&&std::equal(bytes.begin(),bytes.end(),canonical_.begin());
    }
    static std::optional<StaticVaultWitness> prove(const TerrainActionDependency&,const d32::vaultowner::DefinitionRun&,
        const GeometryClosure&,const ObjectAdmission&,const wire::Packet&,const Roster&,uint64_t,
        const pwg::field::traversal32::FieldFrame&,tr::FeatureCoverage,const ContactView&,
        const std::function<bool(Key)>&,bool confirmedAckHistory=false);
};
// Exact native-grip cutover proof is locally minted from completed native
// owner evidence and the two independently reconstructed field leases.
// It is not a request, a wire capability or a new clock.
class NativeGripCutoverProof final {
    TerrainActionDependency previous_,next_;
    tr::ActionState held_;
    Key pawn_;
    tr::Anchor anchor_;
    XZ half_;
    NativeGripCutoverProof(TerrainActionDependency previous,TerrainActionDependency next,
        tr::ActionState held,Key pawn,tr::Anchor anchor,XZ half):
        previous_(std::move(previous)),next_(std::move(next)),held_(std::move(held)),pawn_(pawn),anchor_(anchor),half_(half){}
public:
    const TerrainActionDependency& previous()const{return previous_;}
    const TerrainActionDependency& next()const{return next_;}
    const tr::ActionState& held()const{return held_;}
    Key pawn()const{return pawn_;}
    const tr::Anchor& anchor()const{return anchor_;}
    bool retains(const tr::ActionState& action,const j::BoundLease& lease,uint64_t tick)const{
        if(!lease||lease->id!=next_.nativeFront->activation||tick<lease->id.activationTick||
           !validActionState(action,pawn_,tick)||!action.ticket.active||action.suspended||
           action.ticket.phase!=tr::Phase::Attached||action.ticket.held!=tr::bit(tr::Role::Front))return false;
        auto exact=action;exact.ticket.plan=held_.ticket.plan;exact.definition=held_.definition;
        return sameAction(exact,action);
    }
    bool matchesDrive(const NativeTraversalDrive& drive)const{
        const auto& t=*next_.nativeFront;
        return drive.support==t.body&&sameRef(drive.command.support,t.ref)&&
            drive.command.receipt==t.activation.content.job&&drive.localAnchor.x==float(t.localAnchor.x)&&
            drive.localAnchor.z==float(t.localAnchor.z);
    }
    static std::optional<NativeGripCutoverProof> prove(const TerrainActionDependency&,const Definition&,
        const GeometryClosure&,const GeometryClosure&,const ObjectAdmission&,const wire::Packet&,
        const Roster&,uint64_t,Key,const std::function<bool(Key)>&);
    // Only the already accepted old completed base or its exact next
    // Attached frame can cross the CAS. No new action, input or transform.
    std::optional<NativeTraversalDrive> rebind(const tr::ActionState& state,const NativeTraversalDrive& drive)const{
        const auto& old=*previous_.nativeFront;const auto& now=*next_.nativeFront;
        const auto tick=held_.ticket.lastTick;
        const bool base=state.ticket.lastTick==tick;
        if(!state.ticket.active||state.suspended||state.ticket.phase!=tr::Phase::Attached||
           state.ticket.held!=tr::bit(tr::Role::Front)||
           !validAcceptedTraversal({state,drive},pawn_,state.ticket.lastTick)||
           (base?!sameAction(state,held_):
               (state.ticket.lastTick!=tick+1||!continuesTraversal(held_,state)||
                state.ticket.plan.sequence!=held_.ticket.plan.sequence||!sameAnchor(drive.command.anchor,anchor_)))||
           drive.support!=old.body||!sameRef(drive.command.support,old.ref)||
           drive.command.receipt!=old.activation.content.job||
           drive.localAnchor.x!=float(old.localAnchor.x)||drive.localAnchor.z!=float(old.localAnchor.z))return {};
        auto out=drive;out.command.receipt=now.activation.content.job;
        if(drive.poi)out.poi=NativePOIMotorBinding(out.command,out.support,out.localAnchor,half_);
        return validAcceptedTraversal({state,out},pawn_,state.ticket.lastTick)?std::optional<NativeTraversalDrive>(out):std::nullopt;
    }
};
class Dependencies final {
    const wire::TraversalReceipt mode_;
    struct Entry {
        wire::GeometryStamp geometry;
        Key capsule;
        wire::ActionDependency bound;
        wire::Bytes canonical;
        std::optional<TerrainStartClip> initial;
        bool continuation=false;
    };
    struct Watermark {
        tr::Scope scope;
        uint64_t sequence=0;
    };
    std::vector<Entry> entries_;
    std::array<Watermark,2> high_{};
    uint64_t floor_=0;
public:
    explicit Dependencies(wire::TraversalReceipt mode=wire::TraversalReceipt::Version1):mode_(mode){
        if(!wire::validTraversalReceipt(mode))throw std::invalid_argument("traversal dependency mode");
    }
    wire::TraversalReceipt receiptMode()const noexcept{return mode_;}
    static constexpr size_t MaxEntries=64;
    size_t size()const noexcept{return entries_.size();}
    // Read-only validation against the exact admitted predecessor and
    // locally trusted catalogue. No entry, watermark or scheduled tick is
    // changed. A subsequent action needs independent normal admission.
    bool validateReachPreview(const TerrainActionDependency& d,const Roster& roster,
                              const GeometryClosure& closure,const Definition& trusted)const{
        if(mode_!=wire::TraversalReceipt::Version1||!encodeReachPreview(d)||d.start<floor_)return false;
        const auto m=std::find_if(roster.begin(),roster.end(),[&](const auto& member){
            return member.player==d.scope.pawn&&member.generation==d.scope.pawnEpoch&&
                member.capsule.epoch==d.scope.domainEpoch&&member.capsule.id;
        });
        if(m==roster.end())return false;
        auto bound=bindTerrainAction(d,trusted.action,trusted.required,trusted.grips,closure);
        if(!bound)return false;
        const auto& w=high_[size_t(m-roster.begin())];
        if(w.scope!=d.scope)return false;
        // An admitted successor is not necessarily a started successor
        // (e.g. ACK denial). Keep the watermark monotonic, and require any
        // superseding admitted offer to have reached its scheduled tick.
        // Display still requires the exact currently held visual sequence.
        const bool latestDue=w.sequence==d.predecessor||std::any_of(entries_.begin(),entries_.end(),[&](const auto& e){
            return e.geometry==closure.stamp()&&e.capsule==m->capsule&&e.bound.plan.scope==d.scope&&
                e.bound.plan.sequence==w.sequence&&e.bound.plan.startTick<=d.start;
        });
        if(!tr::NativeAstReachPreviewSequence(w.sequence,d.predecessor,d.sequence,latestDue))return false;
        const auto prior=std::find_if(entries_.begin(),entries_.end(),[&](const auto& e){
            return e.geometry==closure.stamp()&&e.capsule==m->capsule&&e.bound.plan.scope==d.scope&&
                e.bound.plan.sequence==d.predecessor&&e.bound.plan.startTick<d.start&&e.bound.plan.expiresTick>=d.expires;
        });
        return prior!=entries_.end()&&compatibleBracedHopPlans(prior->bound.plan,prior->bound.definition,bound->plan,bound->definition);
    }
    // Called only by the authenticated server-RPC receiver, with the
    // actual roster, current installed closure and locally trusted catalogue.
    Admission admit(std::span<const uint8_t> bytes,const Roster& roster,
                    const GeometryClosure& closure,const Definition& trusted,const NativeFrontWitness* native=nullptr,const StaticVaultWitness* vault=nullptr){
        auto d=decode(bytes,mode_);if(!d||d->start<floor_)return Admission::Rejected;
        const auto m=std::find_if(roster.begin(),roster.end(),[&](const auto& member){
            return member.player==d->scope.pawn&&member.generation==d->scope.pawnEpoch&&
                member.capsule.epoch==d->scope.domainEpoch&&member.capsule.id;
        });
        if(m==roster.end()||m->player!=roster[size_t(m-roster.begin())].player)return Admission::Rejected;
        std::optional<wire::ActionDependency> bound;
        const bool needsVault=mode_==wire::TraversalReceipt::Version2Owners&&!d->nativeFront&&vaultRunAsset(d->asset);
        if(bool(vault)!=needsVault)return Admission::Rejected;
        if(vault&&(vault->frame_<floor_||vault->geometry_!=closure.stamp()||vault->capsule_!=m->capsule||
           vault->canonical_.size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),vault->canonical_.begin())))return Admission::Rejected;
        if(d->nativeFront){
            if(mode_!=wire::TraversalReceipt::Version2Owners||!native||native->frame_<floor_||
               native->geometry_!=closure.stamp()||native->capsule_!=m->capsule||
               native->canonical_.size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),native->canonical_.begin()))
                return Admission::Rejected;
            bound=bindNativeFront(*d,trusted,closure);
            if(!bound)return Admission::Rejected;
            tr::ActionState a,b;a.ticket.plan=bound->plan;b.ticket.plan=native->bound_.plan;
            a.definition=bound->definition;b.definition=native->bound_.definition;
            if(!sameAction(a,b))return Admission::Rejected;
        }else{
            if(native)return Admission::Rejected;
            bound=bindTerrainAction(*d,trusted.action,trusted.required,trusted.grips,closure);
        }
        if(!bound)return Admission::Rejected;
        if(vault){
            tr::ActionState a,b;a.ticket.plan=bound->plan;b.ticket.plan=vault->bound_.plan;
            a.definition=bound->definition;b.definition=vault->bound_.definition;
            if(!sameAction(a,b))return Admission::Rejected;
        }
        for(const auto& e:entries_)if(e.bound.plan.scope==d->scope&&e.bound.plan.sequence==d->sequence){
            if(e.geometry!=closure.stamp()||e.capsule!=m->capsule||
               e.canonical.size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),e.canonical.begin()))
                return Admission::Rejected;
            // Catalogue revision must identify the same immutable definition.
            tr::ActionState a,b;a.ticket.plan=e.bound.plan;b.ticket.plan=bound->plan;
            a.definition=e.bound.definition;b.definition=bound->definition;
            return sameAction(a,b)?Admission::Duplicate:Admission::Rejected;
        }
        if(d->predecessor){
            // Bind to a real already authenticated predecessor on this exact closure.
            const auto prior=std::find_if(entries_.begin(),entries_.end(),[&](const auto& e){
                return e.geometry==closure.stamp()&&e.capsule==m->capsule&&e.bound.plan.scope==d->scope&&
                    e.bound.plan.sequence==d->predecessor&&e.bound.plan.startTick<d->start&&e.bound.plan.expiresTick>d->start;
            });
            if(prior==entries_.end()||
               !(tr::nativeVerticalSuccessAsset(d->asset)?
                   compatibleVerticalSuccessPlans(prior->bound.plan,prior->bound.definition,bound->plan,bound->definition):
                   compatibleBracedHopPlans(prior->bound.plan,prior->bound.definition,bound->plan,bound->definition)))
                return Admission::Rejected;
        }
        auto& w=high_[size_t(m-roster.begin())];
        if((w.sequence&&!(w.scope==d->scope))||d->sequence<=w.sequence)return Admission::Rejected;
        if(entries_.size()>=MaxEntries)return Admission::Full;
        // Same member and start frame must identify exactly one selection.
        if(d->initial&&std::any_of(entries_.begin(),entries_.end(),[&](const auto& e){
            return e.geometry==closure.stamp()&&e.capsule==m->capsule&&e.initial&&
                e.bound.plan.startTick==d->start&&e.bound.plan.scope==d->scope;
        }))return Admission::Rejected;
        entries_.push_back({closure.stamp(),m->capsule,std::move(*bound),wire::Bytes(bytes.begin(),bytes.end()),d->initial});
        w={d->scope,d->sequence};return Admission::Accepted;
    }
private:
    const Entry* matching(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick,const wire::ActionStamp& a)const{
        if(tick<floor_||tick<g.activationTick)return {};
        const auto e=std::find_if(entries_.begin(),entries_.end(),[&](const auto& x){
            const auto& p=x.bound.plan;
            return x.geometry==g&&x.capsule==m.capsule&&p.scope.pawn==m.player&&
                p.scope.pawnEpoch==m.generation&&p.sequence==a.sequence&&p.startTick<=tick;
        });
        if(e==entries_.end())return {};
        const auto& p=e->bound.plan;const auto& d=e->bound.definition;
        if(p.startTick!=a.start||p.expiresTick!=a.expires||p.profile!=a.profile||
           d.id!=a.definition||d.revision!=a.definitionRevision||d.asset!=a.asset||d.assetRevision!=a.assetRevision)return {};
        if(e->initial&&tick==p.startTick&&
           (a.section!=e->initial->section||a.position!=e->initial->position||
            a.rate!=e->initial->rate||a.cycle||a.blend!=0||a.phase!=tr::Phase::Approach||
            a.clip!=tr::ClipPhase::Playing||!a.active||a.suspended))return {};
        return &*e;
    }
public:
    // Read only the unique already authenticated scheduled start for this
    // exact inactive member and geometry. No future pose search, no key guess.
    std::optional<TerrainActionDependency> canonicalStart(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick)const{
        if(tick<floor_||(m.action&&m.action->ticket.active))return {};
        const Entry* found=nullptr;
        for(const auto& e:entries_){
            const auto& p=e.bound.plan;
            if(e.geometry!=g||e.capsule!=m.capsule||p.scope.pawn!=m.player||
               p.scope.pawnEpoch!=m.generation||p.startTick!=tick||!e.initial||
               e.bound.definition.asset==25||e.bound.definition.asset==26||tr::nativeExplicitSuccessorAsset(e.bound.definition.asset)||
               (m.action&&p.sequence<=m.action->ticket.plan.sequence))continue;
            if(found)return {};
            found=&e;
        }
        return found?decode(found->canonical,mode_):std::nullopt;
    }
    // Unique authenticated successor of the currently held static ledge.
    // The existing active action dependency must still be present on this
    // exact historical geometry; a future entry alone cannot authorize it.
    std::optional<TerrainActionDependency> canonicalHangUpStart(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick)const{
        if(tick<floor_||!m.action||!m.action->ticket.active||!tick||
           !matching(g,m,tick-1,wire::actionStamp(*m.action)))return {};
        const Entry* found=nullptr;
        for(const auto& e:entries_){
            const auto& p=e.bound.plan;
            if(e.geometry!=g||e.capsule!=m.capsule||p.scope.pawn!=m.player||
               p.scope.pawnEpoch!=m.generation||!e.initial||
               !permitsHangUpSuccessor(*m.action,p,e.bound.definition,tick))continue;
            if(found)return {};
            found=&e;
        }
        return found?decode(found->canonical,mode_):std::nullopt;
    }
    // Separate Hop admission: no inactive start, no latest geometry, no
    // implicit predecessor and no ambiguous two offers for this tick.
    std::optional<TerrainActionDependency> canonicalHopStart(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick)const{
        if(tick<floor_||!m.action||!m.action->ticket.active||!tick||
           !matching(g,m,tick-1,wire::actionStamp(*m.action)))return {};
        const Entry* found=nullptr;
        for(const auto& e:entries_){
            const auto& p=e.bound.plan;
            if(e.geometry!=g||e.capsule!=m.capsule||p.scope.pawn!=m.player||
               p.scope.pawnEpoch!=m.generation||!e.initial||
               !(permitsBracedHopSuccessor(*m.action,p,e.bound.definition,tick)||
                  permitsVerticalSuccessor(*m.action,p,e.bound.definition,tick)))continue;
            if(found)return {};
            found=&e;
        }
        return found?decode(found->canonical,mode_):std::nullopt;
    }
    std::optional<TerrainActionDependency> canonicalSuccessorStart(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick)const{
        auto h=canonicalHangUpStart(g,m,tick), p=canonicalHopStart(g,m,tick);
        if(h&&p)return {};
        return h?h:p;
    }
    // A pending dependency is not a motor permit. It only identifies an
    // admitted inactive member's unique scheduled offer within its exact
    // bounded lead interval. No use of latest geometry on replay.
    template<class Accept>
    std::optional<TerrainActionDependency> canonicalPending(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick,uint64_t lead,Accept&& accepts)const{
        if(tick<floor_||!lead||lead>120||(m.action&&m.action->ticket.active))return {};
        const Entry* found=nullptr;
        for(const auto& e:entries_){
            const auto& p=e.bound.plan;
            if(e.geometry!=g||e.capsule!=m.capsule||p.scope.pawn!=m.player||
               tr::nativeExplicitSuccessorAsset(e.bound.definition.asset)||p.scope.pawnEpoch!=m.generation||p.startTick<=tick||p.startTick-tick>lead||
               !e.initial||!accepts(e.bound.definition.asset)||
               (m.action&&p.sequence<=m.action->ticket.plan.sequence))continue;
            if(found)return {};
            found=&e;
        }
        return found?decode(found->canonical,mode_):std::nullopt;
    }
    std::optional<wire::ActionDependency> resolve(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick,const wire::ActionStamp& a)const{
        const auto* e=matching(g,m,tick,a);
        return e?std::optional<wire::ActionDependency>(e->bound):std::nullopt;
    }
    std::optional<TerrainActionDependency> canonicalTerrain(const wire::GeometryStamp& g,
             const topology::Member& m,uint64_t tick,const wire::ActionStamp& a)const{
        const auto* e=matching(g,m,tick,a);
        return e?(e->continuation?detail::decodeValue(e->canonical,true,false,mode_==wire::TraversalReceipt::Version2Owners):decode(e->canonical,mode_)):std::nullopt;
    }
    // Build an isolated dependency candidate, never mutate the active index.
    // Caller must supply the actual authenticated old completed-tick state
    // and independently verified field views. Publish only after local CAS.
    std::unique_ptr<Dependencies> stageStaticGrip(const StaticGripTransfer& t,
             const Roster& roster,const GeometryClosure& oldClosure,const GeometryClosure& nextClosure,
             const tr::BoundFieldTraversal& oldField,const tr::BoundFieldTraversal& nextField,
             const topology::Member& m,const tr::ActionState& held,
             const tr::LedgeProfile& profile,tr::Vec2 center)const{
        if(mode_!=wire::TraversalReceipt::Version1||!transferSyntax(t)||oldField.lease()!=oldClosure.bound()||
           nextField.lease()!=nextClosure.bound()||
           t.previous.targets[0]->activation!=oldClosure.bound()->id||
           t.next.targets[0]->activation!=nextClosure.bound()->id)return {};
        const auto member=std::find_if(roster.begin(),roster.end(),[&](const auto& r){
            return r.player==m.player&&r.generation==m.generation&&r.capsule==m.capsule;
        });
        if(member==roster.end()||m.player!=t.previous.scope.pawn||m.generation!=t.previous.scope.pawnEpoch||
           m.capsule.epoch!=t.previous.scope.domainEpoch||
           profile.capsule.radiusCm!=member->radius||profile.capsule.halfHeightCm!=member->half)return {};
        const auto tick=nextClosure.bound()->id.completedDomainTick;
        if(tick<floor_||held.ticket.lastTick!=tick)return {};
        const auto* old=matching(oldClosure.stamp(),m,tick,wire::actionStamp(held));
        if(!old)return {};
        const auto previous=detail::encodeValue(t.previous,true);
        const auto stored=old->continuation?detail::decodeValue(old->canonical,true):decode(old->canonical,mode_);
        if(!previous||!stored||detail::encodeValue(*stored,true)!=previous)return {};
        auto expected=held;
        expected.ticket.plan=old->bound.plan;expected.definition=old->bound.definition;
        if(!sameAction(expected,held))return {};
        const auto proof=oldField.proveStaticGrip(nextField,held,profile,center);
        if(!proof||proof->tick!=tick+1||proof->scope!=t.previous.scope||proof->sequence!=t.previous.sequence)return {};
        const auto equal=[](const auto& a,const auto& b){
            return a.activation==b.activation&&a.feature==b.feature&&tr::equalRun(a.run,b.run)&&a.parameter==b.parameter;
        };
        if(!equal(proof->before,*t.previous.targets[0])||!equal(proof->after,*t.next.targets[0]))return {};
        auto oldRef=oldClosure.targetRef(proof->before),nextRef=nextClosure.targetRef(proof->after);
        if(!oldRef||!nextRef||!sameRef(*oldRef,old->bound.plan.targets[0])||!sameRef(*nextRef,proof->next))return {};
        if(entries_.size()>=MaxEntries||std::any_of(entries_.begin(),entries_.end(),[&](const auto& e){
            return e.geometry==nextClosure.stamp()&&e.capsule==m.capsule&&e.bound.plan.sequence==t.next.sequence;
        }))return {};
        auto canonical=detail::encodeValue(t.next,true);if(!canonical)return {};
        auto bound=old->bound;bound.plan.targets[0]=*nextRef;
        if(!bound.plan.valid())return {};
        auto staged=std::make_unique<Dependencies>(*this);
        staged->entries_.push_back({nextClosure.stamp(),m.capsule,std::move(bound),std::move(*canonical),t.next.initial,true});
        return staged;
    }
    std::unique_ptr<Dependencies> stageNativeGrip(const NativeGripCutoverProof& proof,
            const GeometryClosure& oldClosure,const GeometryClosure& nextClosure,const topology::Member& member)const{
        if(mode_!=wire::TraversalReceipt::Version2Owners||proof.pawn()!=member.capsule||
           !member.action||!sameAction(*member.action,proof.held())||
           proof.previous().nativeFront->activation!=oldClosure.bound()->id||
           proof.next().nativeFront->activation!=nextClosure.bound()->id||
           proof.held().ticket.lastTick!=nextClosure.bound()->id.completedDomainTick)return {};
        const auto* old=matching(oldClosure.stamp(),member,proof.held().ticket.lastTick,wire::actionStamp(proof.held()));
        if(!old||entries_.size()>=MaxEntries||std::any_of(entries_.begin(),entries_.end(),[&](const auto& e){
            return e.geometry==nextClosure.stamp()&&e.capsule==member.capsule&&e.bound.plan.sequence==proof.next().sequence;
        }))return {};
        const auto previous=old->continuation?detail::encodeValue(proof.previous(),true,false,true):encode(proof.previous(),mode_);
        if(!previous||*previous!=old->canonical)return {};
        const Definition trusted{old->bound.definition,old->bound.plan.required,old->bound.plan.grips};
        const auto rebound=bindNativeFront(proof.next(),trusted,nextClosure,true);
        const auto bytes=detail::encodeValue(proof.next(),true,false,true);
        if(!rebound||!bytes)return {};
        auto exact=proof.held();exact.ticket.plan=rebound->plan;exact.definition=rebound->definition;
        if(!sameAction(exact,proof.held()))return {};
        auto staged=std::make_unique<Dependencies>(*this);
        staged->entries_.push_back({nextClosure.stamp(),member.capsule,*rebound,*bytes,proof.next().initial,true});
        return staged;
    }
    // Owner passes the oldest still-replayable frame, never wall time or
    // newest speculative tick. Expiration can produce a terminal at expiry.
    // Preserve monotonic sequence watermarks even after payload retirement.
    bool retireBefore(uint64_t confirmedHistoryFloor){
        if(!confirmedHistoryFloor||confirmedHistoryFloor<floor_)return false;
        floor_=confirmedHistoryFloor;
        std::erase_if(entries_,[&](const auto& e){return e.bound.plan.expiresTick<floor_;});
        return true;
    }
};
} // namespace d32::terrain::j3::traversalwire
