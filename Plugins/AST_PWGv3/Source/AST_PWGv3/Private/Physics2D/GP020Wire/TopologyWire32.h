// Independent portable codec proposal; NOT a negotiated UE wire format.
// No native handles, pointers, snapshots or implicit authority trust.
#pragma once
#include "../GP020Topology/JointedSeed32.h"
#include <bit>
#include <span>
#include <array>
#include <cstdint>
#include <limits>
#include <functional>
namespace d32::wire {
namespace transport=pwg::j3transport;
using topology::Seed;
using Bytes=std::vector<uint8_t>;
struct GeometryStamp {
    uint64_t world=0,fieldEpoch=0,transaction=0,job=0,activationTick=0;
    int64_t originChunkX=0,originChunkZ=0;
    std::array<uint8_t,32> digest{}; // opaque digest from independently validated field/geometry lease
    bool operator==(const GeometryStamp&)const=default;
};
// Proposed topology codec profile only, independent of session rejoin v4.
enum class Profile:uint32_t {Legacy=1, Attached=2};
inline bool compatibleProfile(Profile selected,Profile peer)noexcept{
    return (selected==Profile::Legacy||selected==Profile::Attached)&&selected==peer;
}
struct AssemblyBinding {
    uint64_t generation=0;Key anchorFeature{};
    bool operator==(const AssemblyBinding&)const=default;
};
struct Packet {GeometryStamp geometry;Seed seed;std::optional<AssemblyBinding> assembly;std::optional<topology::ContinuousDomainState> steps;};
inline constexpr uint32_t Magic=0x33574750u,Version=1;
inline constexpr size_t HeaderBytes=180,SegmentBytes=53,BodyBytes=59,JointBytes=64,GroupBytes=89,MemberBytes=73;
inline constexpr size_t MaxPacket=HeaderBytes+128*SegmentBytes+64*BodyBytes+32*JointBytes+8*GroupBytes+8*MemberBytes;
inline constexpr size_t BindingBytes=24,MaxProfilePacket=MaxPacket+BindingBytes;
inline constexpr size_t FixedAttachedMax=HeaderBytes+128*SegmentBytes+5*BodyBytes+2*JointBytes+GroupBytes+2*MemberBytes+BindingBytes;
// Separate explicitly negotiated receipt revision. The base profile/topology
// stays unchanged. Legacy callers never accept or silently strip this suffix.
enum class TraversalReceipt:uint8_t {Disabled,Version1,Version2Owners,Version3Steps};
inline constexpr size_t ActionStampBytes=108;
inline constexpr size_t MaxActionSuffix=8*(1+ActionStampBytes);
inline constexpr size_t ObjectOwnerBytes=41,MaxOwnerSuffix=1+64*ObjectOwnerBytes;
// Compact per-member state, epoch and member key implied by the packet.
// The new receipt is deliberately not selected by existing production peers.
inline constexpr size_t StepStampBytes=70,MaxStepSuffix=8*(1+StepStampBytes);
inline bool hasSteps(TraversalReceipt v){return v==TraversalReceipt::Version3Steps;}
inline bool hasOwners(TraversalReceipt v){return v==TraversalReceipt::Version2Owners||hasSteps(v);}
inline bool hasActions(TraversalReceipt v){return v==TraversalReceipt::Version1||hasOwners(v);}
inline bool validTraversalReceipt(TraversalReceipt v){return v==TraversalReceipt::Disabled||hasActions(v);}
inline size_t profileCap(Profile profile,transport::Profile tp=transport::Profile::Legacy,TraversalReceipt traversal=TraversalReceipt::Disabled){
    const auto base=profile==Profile::Legacy?MaxPacket:profile==Profile::Attached?FixedAttachedMax:0;
    return base&&transport::valid(tp)&&validTraversalReceipt(traversal)&&
        (!hasOwners(traversal)||profile==Profile::Legacy)?
        base+(tp==transport::Profile::Scaled?384*SegmentBytes:0)+(hasActions(traversal)?MaxActionSuffix:0)+(hasOwners(traversal)?MaxOwnerSuffix:0)+(hasSteps(traversal)?MaxStepSuffix:0):0;
}
inline uint32_t wireTag(Profile p,transport::Profile tp,TraversalReceipt traversal=TraversalReceipt::Disabled){
    return uint32_t(p)+(tp==transport::Profile::Scaled?16u:0u)+(traversal==TraversalReceipt::Version1?256u:traversal==TraversalReceipt::Version2Owners?512u:hasSteps(traversal)?768u:0u);
}
static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
inline bool stampValid(const Packet& p,Profile profile=Profile::Legacy){
    if(!compatibleProfile(profile,profile))return false;
    if(profile==Profile::Legacy){
        if(p.assembly)return false;
        for(const auto& g:p.seed.groups)
            if(g.kind!=topology::Assembly::NativePendulum&&g.kind!=topology::Assembly::PassiveRig)return false;
    }else{
        if(!p.assembly||!p.assembly->generation||p.seed.groups.size()!=1||p.seed.members.size()!=2)return false;
        const auto kind=p.seed.groups.front().kind;
        if(kind==topology::Assembly::HybridPendulum){
            if(p.assembly->anchorFeature.epoch!=p.seed.epoch||!p.assembly->anchorFeature.id||
               p.seed.bodies.size()!=5||p.seed.joints.size()!=2||
               std::none_of(p.seed.segments.begin(),p.seed.segments.end(),[&](const auto& x){return x.key==p.assembly->anchorFeature;}))return false;
        }else if(kind==topology::Assembly::DetachedHybridPendulum){
            if(p.assembly->anchorFeature!=Key{}||p.seed.bodies.size()!=4||p.seed.joints.size()!=1||
               p.geometry.transaction!=2||p.seed.geometryRevision!=2)return false;
        }else return false;
    }
    const auto& g=p.geometry;
    // Activation is the first physics tick that may use this field. Tick 0
    // initial staged geometry is allowed; later receipts cannot predate activation.
    return g.world&&g.fieldEpoch&&g.transaction&&g.job&&g.activationTick<=p.seed.frame&&
        std::any_of(g.digest.begin(),g.digest.end(),[](auto b){return b!=0;});
}
class Writer {
public:
    Bytes b;
    explicit Writer(size_t n){b.reserve(n);}
    void u(uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));}
    void f(float x){u(std::bit_cast<uint32_t>(x==0?0.f:x),4);}
    void f64(double x){u(std::bit_cast<uint64_t>(x==0?0.:x),8);}
    void flag(bool x){u(x?1:0,1);}
    void key(Key k){u(k.epoch,8);u(k.id,8);}
    void xz(XZ x){f(x.x);f(x.z);}
    void pose(const Pose& p){xz(p.p);xz(p.v);f(p.angle);f(p.omega);}
    void input(const Input& x){key(x.pawn);f(x.targetX);f(x.jump);flag(x.active);}
};
class Reader {
    std::span<const uint8_t> b;size_t p=0;bool good=true;
public:
    explicit Reader(std::span<const uint8_t> bytes):b(bytes){}
    uint64_t u(size_t n){
        if(!good||n>b.size()-p){good=false;return 0;}
        uint64_t x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[p++])<<(8*i);return x;
    }
    float f(){
        auto x=uint32_t(u(4));auto v=std::bit_cast<float>(x);
        if(!std::isfinite(v)||x==0x80000000u)good=false;
        return v;
    }
    double f64(){
        auto x=u(8);auto v=std::bit_cast<double>(x);
        if(!std::isfinite(v)||x==0x8000000000000000ull)good=false;
        return v;
    }
    bool flag(){auto x=u(1);if(x>1)good=false;return x==1;}
    Key key(){return {u(8),u(8)};}
    XZ xz(){return {f(),f()};}
    Pose pose(){return {xz(),xz(),f(),f()};}
    Input input(){return {key(),f(),f(),flag()};}
    bool ok()const{return good;}
    bool done()const{return good&&p==b.size();}
};
// K40-A: a correction receipt references an already admitted immutable
// action dependency. No full definition, halo, UObject, local owner token,
// solver handle or client-supplied anchor crosses this per-tick suffix.
struct ActionStamp {
    uint64_t sequence=0,start=0,expires=0,definition=0,definitionRevision=0,asset=0,assetRevision=0,profile=0,section=0,cycle=0;
    double position=0,rate=0,blend=0;
    tr::Phase phase=tr::Phase::Approach;
    uint8_t held=0;
    tr::ClipPhase clip=tr::ClipPhase::Playing;
    bool active=false,suspended=false;
    bool operator==(const ActionStamp&)const=default;
    bool valid(uint64_t tick)const{
        return sequence&&start&&start<=tick&&expires>start&&definition&&definitionRevision&&asset&&assetRevision&&profile&&section&&
            unsigned(phase)<tr::PhaseCount&&!(held&0xf0)&&unsigned(clip)<=unsigned(tr::ClipPhase::Suspended)&&
            std::isfinite(position)&&position>=0&&std::isfinite(rate)&&rate!=0&&std::isfinite(blend)&&blend>=0&&
            (active?(tick<expires&&(suspended?(!held&&clip==tr::ClipPhase::Suspended):tr::visible(clip))):(!held&&!suspended&&clip==tr::ClipPhase::Finished));
    }
};
inline ActionStamp actionStamp(const tr::ActionState& a){
    const auto& t=a.ticket;const auto& p=t.plan;const auto& d=a.definition;const auto& c=a.clip;
    return {p.sequence,p.startTick,p.expiresTick,d.id,d.revision,d.asset,d.assetRevision,p.profile,c.section,c.cycle,
        c.position,c.rate,c.blendSeconds,t.phase,t.held,c.phase,t.active,a.suspended};
}
struct ActionDependency {tr::Plan plan;tr::ActionDefinition definition;};
// Callback belongs to the existing authenticated domain/history owner. It
// resolves full canonical target descriptors against the exact admitted
// geometry/activation (not latest). Missing/expired -> reject/resync.
// A syntax-valid stamp is never sufficient to reconstruct an action.
using ActionResolver=std::function<std::optional<ActionDependency>(const GeometryStamp&,const topology::Member&,uint64_t,const ActionStamp&)>;
inline void writeAction(Writer& w,const ActionStamp& a){
    for(auto x:{a.sequence,a.start,a.expires,a.definition,a.definitionRevision,a.asset,a.assetRevision,a.profile,a.section,a.cycle})w.u(x,8);
    w.f64(a.position);w.f64(a.rate);w.f64(a.blend);
    w.u(uint8_t(a.phase),1);w.u(a.held,1);w.u(uint8_t(a.clip),1);w.u((a.active?1:0)|(a.suspended?2:0),1);
}
inline std::optional<ActionStamp> readAction(Reader& r,uint64_t tick){
    ActionStamp a;
    a.sequence=r.u(8);a.start=r.u(8);a.expires=r.u(8);a.definition=r.u(8);a.definitionRevision=r.u(8);
    a.asset=r.u(8);a.assetRevision=r.u(8);a.profile=r.u(8);a.section=r.u(8);a.cycle=r.u(8);
    a.position=r.f64();a.rate=r.f64();a.blend=r.f64();a.phase=tr::Phase(r.u(1));a.held=uint8_t(r.u(1));a.clip=tr::ClipPhase(r.u(1));
    const auto bits=r.u(1);a.active=bool(bits&1);a.suspended=bool(bits&2);
    return r.ok()&&bits<=3&&a.valid(tick)?std::optional<ActionStamp>(a):std::nullopt;
}
inline std::optional<tr::ActionState> hydrateAction(const GeometryStamp& g,const topology::Member& m,uint64_t tick,
                                                    const ActionStamp& a,const ActionResolver& resolve){
    if(!resolve||!a.valid(tick)||m.rig)return {};
    auto dep=resolve(g,m,tick,a);if(!dep)return {};
    const auto& p=dep->plan;const auto& d=dep->definition;
    if(!p.valid()||!d.valid()||p.scope.world!=g.world||p.scope.domainEpoch!=m.capsule.epoch||
       p.scope.pawn!=m.player||p.scope.pawnEpoch!=m.generation||p.sequence!=a.sequence||p.startTick!=a.start||p.expiresTick!=a.expires||
       d.id!=a.definition||d.revision!=a.definitionRevision||d.asset!=a.asset||d.assetRevision!=a.assetRevision||
       p.profile!=a.profile||d.profile!=a.profile)return {};
    tr::ActionState out;
    out.ticket={p,a.phase,tick,a.held,a.active};out.definition=d;out.suspended=a.suspended;
    out.clip={p.scope,a.sequence,a.asset,a.assetRevision,a.section,a.cycle,tick,a.position,d.length,a.rate,a.blend,a.clip};
    return validActionState(out,m.capsule,tick)&&actionStamp(out)==a?std::optional<tr::ActionState>(out):std::nullopt;
}
// The value check is deliberately separate from native admission. Decode
// never creates a world. FrozenDomain must reconstruct and revalidate the
// exact static anchors and physically bounded state before use.
inline bool validStepState(const Seed& s,const topology::Member& m,const ContinuousStepState& p){
    if(!p.phase)return p==ContinuousStepState{};
    if(m.rig||m.action||m.last.traversal||!m.last.active||m.last.jump>0||
       p.phase>2||p.kind>4||p.stance>1||(p.phase==2&&p.stance!=1)||p.ticks>1200||
       !p.geometry||p.lower.epoch!=s.epoch||p.upper.epoch!=s.epoch||
       !p.lower.id||!p.upper.id||p.lower==p.upper||
       (p.dir!=1.f&&p.dir!=-1.f)||m.last.targetX*p.dir<=0)return false;
    auto staticKey=[&](Key k){
        return std::any_of(s.segments.begin(),s.segments.end(),[&](const auto& x){return x.key==k;})||
               std::any_of(s.bodies.begin(),s.bodies.end(),[&](const auto& x){return x.key==k&&x.shape==topology::Shape::StaticBox&&!x.noContacts;});
    };
    if(!staticKey(p.lower)||!staticKey(p.upper))return false;
    for(float x:{p.start,p.edge,p.base,p.rise,p.dir,p.lowerX,p.upperX,p.speedLimit,p.half,p.lowerHeight})
        if(!std::isfinite(x))return false;
    const auto body=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==m.capsule;});
    const float span=(p.edge-p.start)*p.dir;
    if(body==s.bodies.end()||std::abs(body->half.z*.01f-p.half)>.001f||span<.15f||span>1.21f||
       std::abs(p.rise)>.402f||p.speedLimit<=0.f||p.speedLimit>10.f)return false;
    if(p.kind==1)return p.curvePower>=3&&p.curvePower<=10&&p.speedLimit<=.601f;
    if(p.curvePower)return false;
    const float travel=p.kind==4?span*.5f:span;
    return p.speedLimit<=travel*std::sqrt(9.81f/(6.f*std::max(.025f,std::abs(p.rise))))*.95f+.001f;
}
inline bool validStepSidecar(const Packet& p){
    if(!p.steps)return false;
    const auto& d=*p.steps;const auto& s=p.seed;
    if(d.epoch!=s.epoch||d.frame!=s.frame||d.geometryRevision!=s.geometryRevision||
       d.plans.size()!=s.members.size()||d.plans.size()>8)return false;
    uint64_t previous=0;
    for(const auto& [key,plan]:d.plans){
        auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& x){return !x.rig&&x.capsule==key;});
        if(key.id<=previous||m==s.members.end()||!validStepState(s,*m,plan))return false;
        previous=key.id;
    }
    return true;
}
inline void writeStep(Writer& w,const ContinuousStepState& p){
    w.u(p.lower.id,8);w.u(p.upper.id,8);w.u(p.geometry,8);
    for(float x:{p.start,p.edge,p.base,p.rise,p.dir,p.lowerX,p.upperX,p.speedLimit,p.half,p.lowerHeight})w.f(x);
    w.u(p.ticks,2);w.u(p.kind,1);w.u(p.curvePower,1);w.u(p.stance,1);w.u(p.phase,1);
}
inline ContinuousStepState readStep(Reader& r,uint64_t epoch){
    ContinuousStepState p{};
    p.lower={epoch,r.u(8)};p.upper={epoch,r.u(8)};p.geometry=r.u(8);
    p.start=r.f();p.edge=r.f();p.base=r.f();p.rise=r.f();p.dir=r.f();p.lowerX=r.f();p.upperX=r.f();
    p.speedLimit=r.f();p.half=r.f();p.lowerHeight=r.f();p.ticks=uint16_t(r.u(2));
    p.kind=uint8_t(r.u(1));p.curvePower=uint8_t(r.u(1));p.stance=uint8_t(r.u(1));p.phase=uint8_t(r.u(1));
    return p;
}
inline size_t bytesFor(size_t a,size_t b,size_t c,size_t d,size_t e){
    return HeaderBytes+a*SegmentBytes+b*BodyBytes+c*JointBytes+d*GroupBytes+e*MemberBytes;
}
inline std::optional<Bytes> encode(const Packet& p,Profile profile=Profile::Legacy,transport::Profile tp=transport::Profile::Legacy,
                                  TraversalReceipt traversal=TraversalReceipt::Disabled){
    // Legacy envelopes cannot silently erase newly tracked owner identity.
    if((!p.seed.objectOwners.empty()&&!hasOwners(traversal))||!profileCap(profile,tp,traversal)||!transport::valid(tp)||p.seed.transportProfile!=tp||!stampValid(p,profile)||!topology::valid(p.seed))return {};
    const auto& s=p.seed;
    if(!validTraversalReceipt(traversal)||bool(p.steps)!=hasSteps(traversal)||
       (p.steps&&!validStepSidecar(p)))return {};
    const auto& g=p.geometry;
    size_t suffix=0;
    for(const auto& m:s.members){
        if(traversal==TraversalReceipt::Disabled){if(m.action||m.last.traversal)return {};}
        else {
            ++suffix;
            if(m.action){
                if(m.action->ticket.plan.scope.world!=g.world||!actionStamp(*m.action).valid(s.frame))return {};
                suffix+=ActionStampBytes;
            }else if(m.last.traversal)return {};
        }
    }
    if(hasOwners(traversal)){
        if(!s.groups.empty()||!s.joints.empty()||s.bodies.size()!=s.members.size()+s.objectOwners.size())return {};
        suffix+=1+s.objectOwners.size()*ObjectOwnerBytes;
    }
    if(p.steps)for(const auto& item:p.steps->plans)suffix+=1+(item.second.phase?StepStampBytes:0);
    Writer w(bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size())+suffix);
    w.u(Magic,4);w.u(wireTag(profile,tp,traversal),4);
    for(auto x:{g.world,g.fieldEpoch,g.transaction,g.job,g.activationTick,std::bit_cast<uint64_t>(g.originChunkX),std::bit_cast<uint64_t>(g.originChunkZ)})w.u(x,8);
    for(auto b:g.digest)w.u(b,1);
    for(auto x:{s.epoch,s.frame,s.revision,s.geometryRevision,s.originId,s.high,s.ownPlayer,uint64_t(s.nativeOrigin)})w.u(x,8);
    for(auto n:{s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size()})w.u(n,4);
    for(auto& x:s.segments){w.key(x.key);w.xz(x.a);w.xz(x.b);w.flag(x.oneSided);w.xz(x.ghostBefore);w.xz(x.ghostAfter);w.f(x.friction);}
    for(auto& x:s.bodies){w.key(x.key);w.u(uint8_t(x.shape),1);w.xz(x.half);w.f(x.mass);w.f(x.friction);w.flag(x.lock);w.flag(x.noContacts);w.pose(x.pose);}
    for(auto& x:s.joints){w.key(x.key);w.key(x.a);w.key(x.b);w.xz(x.localA);w.xz(x.localB);}
    for(auto& x:s.groups){w.u(x.id,8);w.u(uint8_t(x.kind),1);for(auto k:x.bodies)w.key(k);for(auto k:x.joints)w.key(k);}
    for(auto& x:s.members){w.u(x.player,8);w.u(x.generation,8);w.key(x.capsule);w.u(x.rig,8);w.input(x.last);w.u(x.lastCommand,8);}
    if(p.assembly){w.u(p.assembly->generation,8);w.key(p.assembly->anchorFeature);}
    const size_t extra=profile==Profile::Attached?BindingBytes:0;
    if(hasActions(traversal))for(const auto& m:s.members){w.flag(bool(m.action));if(m.action)writeAction(w,actionStamp(*m.action));}
    if(hasOwners(traversal)){
        w.u(s.objectOwners.size(),1);
        for(const auto& o:s.objectOwners){w.key(o.key);w.u(uint8_t(o.shape),1);w.xz(o.half);w.u(o.shapeRevision,8);w.u(o.ledgeCapabilities,8);}
    }
    if(p.steps)for(const auto& m:s.members){
        const auto it=std::find_if(p.steps->plans.begin(),p.steps->plans.end(),[&](const auto& x){return x.first==m.capsule;});
        if(it==p.steps->plans.end())return {};
        const auto& plan=it->second;w.flag(plan.phase!=0);if(plan.phase)writeStep(w,plan);
    }
    if(w.b.size()!=bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size())+extra+suffix||w.b.size()>profileCap(profile,tp,traversal))return {};
    return std::move(w.b);
}
namespace detail {
// Syntactic envelope only. Do not expose this stripped topology as admitted
// gameplay: action stamps have not yet resolved their immutable dependencies.
struct Envelope {Packet topology;std::array<std::optional<ActionStamp>,8> actions{};};
inline std::optional<Envelope> parseEnvelope(std::span<const uint8_t> b,Profile profile,transport::Profile tp,
                                              TraversalReceipt traversal){
    if(!compatibleProfile(profile,profile)||!validTraversalReceipt(traversal))return {};
    const size_t extra=profile==Profile::Attached?BindingBytes:0;
    if(b.size()<HeaderBytes+extra||b.size()>profileCap(profile,tp,traversal))return {};
    Reader r(b);if(r.u(4)!=Magic||r.u(4)!=wireTag(profile,tp,traversal))return {};
    Envelope envelope;auto& p=envelope.topology;auto& g=p.geometry;auto& s=p.seed;s.transportProfile=tp;
    g.world=r.u(8);g.fieldEpoch=r.u(8);g.transaction=r.u(8);g.job=r.u(8);g.activationTick=r.u(8);
    g.originChunkX=std::bit_cast<int64_t>(r.u(8));g.originChunkZ=std::bit_cast<int64_t>(r.u(8));
    for(auto& d:g.digest)d=uint8_t(r.u(1));
    s.epoch=r.u(8);s.frame=r.u(8);s.revision=r.u(8);s.geometryRevision=r.u(8);s.originId=r.u(8);s.high=r.u(8);s.ownPlayer=r.u(8);
    auto native=r.u(8);if(native>uint64_t(INT32_MAX))return {};s.nativeOrigin=int64_t(native);
    auto a=r.u(4),c=r.u(4),d=r.u(4),e=r.u(4),f=r.u(4);
    // Validate length/counts BEFORE vector allocations. No unbounded decode.
    if(!r.ok()||!a||a>(tp==transport::Profile::Scaled?512u:128u)||!c||c>64||d>32||e>8||!f||f>8)return {};
    const size_t baseSize=bytesFor(size_t(a),size_t(c),size_t(d),size_t(e),size_t(f))+extra;
    const bool owners=hasOwners(traversal),steps=hasSteps(traversal);
    if(owners&&(d||e||c<f))return {};
    const size_t ownerBytes=owners?1+size_t(c-f)*ObjectOwnerBytes:0;
    if(traversal==TraversalReceipt::Disabled?b.size()!=baseSize:
       (b.size()<baseSize+size_t(f)+ownerBytes+(steps?size_t(f):0)||
        b.size()>baseSize+size_t(f)*(1+ActionStampBytes)+ownerBytes+(steps?size_t(f)*(1+StepStampBytes):0)))return {};
    s.segments.reserve(size_t(a));s.bodies.reserve(size_t(c));s.joints.reserve(size_t(d));s.groups.reserve(size_t(e));s.members.reserve(size_t(f));
    for(uint64_t i=0;i<a;++i){topology::Segment x;x.key=r.key();x.a=r.xz();x.b=r.xz();x.oneSided=r.flag();x.ghostBefore=r.xz();x.ghostAfter=r.xz();x.friction=r.f();s.segments.push_back(x);}
    for(uint64_t i=0;i<c;++i){topology::Body x;x.key=r.key();x.shape=topology::Shape(r.u(1));x.half=r.xz();x.mass=r.f();x.friction=r.f();x.lock=r.flag();x.noContacts=r.flag();x.pose=r.pose();s.bodies.push_back(x);}
    for(uint64_t i=0;i<d;++i){topology::Joint x;x.key=r.key();x.a=r.key();x.b=r.key();x.localA=r.xz();x.localB=r.xz();s.joints.push_back(x);}
    for(uint64_t i=0;i<e;++i){topology::Group x;x.id=r.u(8);x.kind=topology::Assembly(r.u(1));for(auto& k:x.bodies)k=r.key();for(auto& k:x.joints)k=r.key();s.groups.push_back(x);}
    for(uint64_t i=0;i<f;++i){topology::Member x;x.player=r.u(8);x.generation=r.u(8);x.capsule=r.key();x.rig=r.u(8);x.last=r.input();x.lastCommand=r.u(8);s.members.push_back(x);}
    if(profile==Profile::Attached)p.assembly=AssemblyBinding{r.u(8),r.key()};
    if(hasActions(traversal))for(size_t i=0;i<s.members.size();++i){
        const bool present=r.flag();if(!r.ok())return {};
        if(present){
            if(s.members[i].rig)return {};
            envelope.actions[i]=readAction(r,s.frame);if(!envelope.actions[i])return {};
        }
    }
    if(owners){
        const auto count=r.u(1);if(!r.ok()||count!=c-f||count>64)return {};
        s.objectOwners.reserve(size_t(count));
        for(size_t i=0;i<count;++i){topology::NativeObjectOwnerRecord o;o.key=r.key();o.shape=topology::Shape(r.u(1));o.half=r.xz();o.shapeRevision=r.u(8);o.ledgeCapabilities=r.u(8);s.objectOwners.push_back(o);}
    }
    if(steps){
        p.steps=topology::ContinuousDomainState{s.epoch,s.frame,s.geometryRevision,{}};
        for(size_t i=0;i<s.members.size();++i){
            const auto& m=s.members[i];
            const bool present=r.flag();if(!r.ok()||m.rig)return {};
            ContinuousStepState plan{};
            if(present){plan=readStep(r,s.epoch);if(!plan.phase||envelope.actions[i])return {};}
            if(!r.ok())return {};
            p.steps->plans.emplace_back(m.capsule,plan);
        }
        std::sort(p.steps->plans.begin(),p.steps->plans.end(),[](const auto& x,const auto& y){return x.first.id<y.first.id;});
        if(!validStepSidecar(p))return {};
    }
    if(!r.done()||!stampValid(p,profile)||!topology::valid(s))return {};
    return envelope;
}
}
inline std::optional<Packet> decode(std::span<const uint8_t> b,Profile profile=Profile::Legacy,transport::Profile tp=transport::Profile::Legacy,
                                  TraversalReceipt traversal=TraversalReceipt::Disabled,const ActionResolver& resolve={}){
    auto envelope=detail::parseEnvelope(b,profile,tp,traversal);
    if(!envelope)return {};
    auto& p=envelope->topology;
    for(size_t i=0;i<p.seed.members.size();++i)if(envelope->actions[i]){
        auto& m=p.seed.members[i];
        m.action=hydrateAction(p.geometry,m,p.seed.frame,*envelope->actions[i],resolve);
        if(!m.action)return {};
    }
    if(!topology::valid(p.seed)||(p.steps&&!validStepSidecar(p)))return {};
    return std::move(p);
}
inline bool eq(XZ a,XZ b){return a.x==b.x&&a.z==b.z;}
// expected is a separately admitted topology descriptor/geometry lease, not
// decoded from the packet under review. No pose or input equality required.
inline bool matches(const Packet& p,const Packet& expected,Profile profile=Profile::Legacy,transport::Profile tp=transport::Profile::Legacy){
    const auto& a=p.seed;const auto& b=expected.seed;
    if(p.seed.transportProfile!=tp||expected.seed.transportProfile!=tp||p.geometry!=expected.geometry||p.assembly!=expected.assembly||!stampValid(p,profile)||!stampValid(expected,profile)||!topology::valid(b)||
       a.epoch!=b.epoch||a.revision!=b.revision||a.geometryRevision!=b.geometryRevision||
       a.originId!=b.originId||a.high!=b.high||a.ownPlayer!=b.ownPlayer||a.nativeOrigin!=b.nativeOrigin||
       a.segments.size()!=b.segments.size()||a.bodies.size()!=b.bodies.size()||a.joints.size()!=b.joints.size()||
       a.groups.size()!=b.groups.size()||a.members.size()!=b.members.size()||a.objectOwners!=b.objectOwners)return false;
    for(size_t i=0;i<a.segments.size();++i){auto& x=a.segments[i];auto& y=b.segments[i];
        if(x.key!=y.key||x.oneSided!=y.oneSided||!eq(x.a,y.a)||!eq(x.b,y.b)||!eq(x.ghostBefore,y.ghostBefore)||!eq(x.ghostAfter,y.ghostAfter)||x.friction!=y.friction)return false;}
    for(size_t i=0;i<a.bodies.size();++i){auto& x=a.bodies[i];auto& y=b.bodies[i];
        if(x.key!=y.key||x.shape!=y.shape||!eq(x.half,y.half)||x.mass!=y.mass||x.friction!=y.friction||x.lock!=y.lock||x.noContacts!=y.noContacts||
           (x.shape==topology::Shape::StaticBox&&!eq(x.pose.p,y.pose.p)))return false;}
    for(size_t i=0;i<a.joints.size();++i){auto& x=a.joints[i];auto& y=b.joints[i];
        if(x.key!=y.key||x.a!=y.a||x.b!=y.b||!eq(x.localA,y.localA)||!eq(x.localB,y.localB))return false;}
    for(size_t i=0;i<a.groups.size();++i){auto& x=a.groups[i];auto& y=b.groups[i];
        if(x.id!=y.id||x.kind!=y.kind||x.bodies!=y.bodies||x.joints!=y.joints)return false;}
    for(size_t i=0;i<a.members.size();++i){auto& x=a.members[i];auto& y=b.members[i];
        if(x.player!=y.player||x.generation!=y.generation||x.capsule!=y.capsule||x.rig!=y.rig)return false;}
    return true;
}
// In one epoch an existing ID may keep its descriptor, or be retired.
// A genuinely new object must be above the previous committed high-water.
// No descriptor mutation under a retained ID (fixed-origin candidate).
inline bool identityTransition(const Seed& next,const Seed& old){
    auto find=[](const auto& items,Key k){return std::find_if(items.begin(),items.end(),[&](const auto& x){return x.key==k;});};
    for(auto& x:next.segments){
        auto y=find(old.segments,x.key);
        if(y==old.segments.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.oneSided!=y->oneSided||!eq(x.a,y->a)||!eq(x.b,y->b)||!eq(x.ghostBefore,y->ghostBefore)||!eq(x.ghostAfter,y->ghostAfter)||x.friction!=y->friction)return false;
    }
    for(auto& x:next.bodies){
        auto y=find(old.bodies,x.key);
        if(y==old.bodies.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.shape!=y->shape||!eq(x.half,y->half)||x.mass!=y->mass||x.friction!=y->friction||x.lock!=y->lock||x.noContacts!=y->noContacts||
           (x.shape==topology::Shape::StaticBox&&!eq(x.pose.p,y->pose.p)))return false;
    }
    // Never grant, revoke, or change capabilities under a retained body key.
    for(const auto& x:next.objectOwners){
        auto y=find(old.objectOwners,x.key);
        if(y==old.objectOwners.end()){if(x.key.id<=old.high)return false;}
        else if(!(x==*y))return false;
    }
    for(const auto& x:old.objectOwners)
        if(find(next.bodies,x.key)!=next.bodies.end()&&find(next.objectOwners,x.key)==next.objectOwners.end())return false;
    for(auto& x:next.joints){
        auto y=find(old.joints,x.key);
        if(y==old.joints.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.a!=y->a||x.b!=y->b||!eq(x.localA,y->localA)||!eq(x.localB,y->localB))return false;
    }
    return true;
}
enum class Admission {Rejected,Duplicate,Consecutive,RequiresReseed};
class Gate {
    std::optional<Packet> last;Bytes exact;
    Profile profile_;
    transport::Profile transport_;
    TraversalReceipt traversal_;
    ActionResolver resolve_;
public:
    explicit Gate(Profile profile=Profile::Legacy,transport::Profile tp=transport::Profile::Legacy,
                  TraversalReceipt traversal=TraversalReceipt::Disabled,ActionResolver resolve={}):
        profile_(profile),transport_(tp),traversal_(traversal),resolve_(std::move(resolve)){}
    Gate withResolver(ActionResolver resolver)const{auto out=*this;out.resolve_=std::move(resolver);return out;}
    // Non-mutating classification. Reseed must be explicitly installed only
    // AFTER the caller has built and validated its replacement local world.
    Admission inspect(std::span<const uint8_t> data,const Packet& trusted)const{
        auto p=decode(data,profile_,transport_,traversal_,resolve_);if(!p||!matches(*p,trusted,profile_,transport_))return Admission::Rejected;
        if(!last)return Admission::RequiresReseed;
        const auto& s=p->seed;const auto& old=last->seed;
        if(p->geometry.world!=last->geometry.world||p->geometry.fieldEpoch!=last->geometry.fieldEpoch||
           s.epoch!=old.epoch||s.ownPlayer!=old.ownPlayer||s.nativeOrigin!=old.nativeOrigin||
           s.frame<old.frame||s.revision<old.revision||s.geometryRevision<old.geometryRevision||
           s.originId<old.originId||s.high<old.high||p->geometry.transaction<last->geometry.transaction||
           p->geometry.job<last->geometry.job)return Admission::Rejected;
        if(s.frame==old.frame)return std::equal(data.begin(),data.end(),exact.begin(),exact.end())?Admission::Duplicate:Admission::Rejected;
        if(s.revision==old.revision&&!matches(*p,*last,profile_,transport_))return Admission::Rejected;
        if(s.geometryRevision==old.geometryRevision&&(p->geometry!=last->geometry||s.originId!=old.originId))return Admission::Rejected;
        if(s.geometryRevision>old.geometryRevision&&
           (s.revision==old.revision||p->geometry.activationTick<=old.frame))return Admission::Rejected;
        if(profile_==Profile::Attached){
            const auto& g=s.groups.front();const auto& prev=old.groups.front();
            if(p->assembly!=last->assembly||!topology::sameGroup(g,prev)){
                // Exactly one irreversible attached -> detached transition, at the
                // canonical terrain transaction. No arbitrary topology/profile switch.
                const auto detached=topology::detachedHybrid(prev);
                if(!detached||!topology::sameGroup(g,*detached)||
                   p->assembly->generation!=last->assembly->generation||
                   p->assembly->anchorFeature!=Key{}||last->geometry.transaction!=1||
                   p->geometry.transaction!=2||s.geometryRevision!=old.geometryRevision+1||
                   s.revision<=old.revision||std::any_of(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==prev.bodies[0];})||
                   std::any_of(s.joints.begin(),s.joints.end(),[&](const auto& j){return j.key==prev.joints[0];})||
                   std::any_of(s.segments.begin(),s.segments.end(),[&](const auto& x){return x.key==last->assembly->anchorFeature;}))return Admission::Rejected;
            }
        }
        if(!identityTransition(s,old))return Admission::Rejected;
        return s.frame==old.frame+1&&s.revision==old.revision?Admission::Consecutive:Admission::RequiresReseed;
    }
    bool commit(std::span<const uint8_t> data,const Packet& trusted,Admission installed){
        auto a=inspect(data,trusted);
        if(a==Admission::Duplicate)return installed==a;
        if(a==Admission::Rejected||installed!=a)return false;
        auto p=decode(data,profile_,transport_,traversal_,resolve_);if(!p)return false;
        Bytes bytes(data.begin(),data.end());last=std::move(*p);exact.swap(bytes);return true;
    }
    void reset(){last.reset();exact.clear();}
    const Packet* receipt()const{return last?&*last:nullptr;}
};
}
