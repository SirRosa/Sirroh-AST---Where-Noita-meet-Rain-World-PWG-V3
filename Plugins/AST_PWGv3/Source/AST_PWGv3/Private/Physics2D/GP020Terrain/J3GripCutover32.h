// Existing J3 cutover attachment, not a second RPC, input or correction.
#pragma once
#include "J3TraversalDependency32.h"
#include "WorldField/Traversal/NativeDependencyAdmission32.h"
namespace d32::terrain::j3::gripcutover {
namespace tw=traversalwire;
inline constexpr uint32_t Magic=0x31434750u; // PGC1
inline constexpr size_t Header=10,WitnessHeader=2+wire::ActionStampBytes+16;
struct Witness {
    tw::StaticGripTransfer transfer;
    wire::ActionStamp previous;
    XZ center,otherCenter;
};
struct Envelope {
    wire::Bytes topology;
    std::vector<Witness> grips;
};
inline bool matches(const Envelope& value,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(p!=wire::Profile::Legacy||trv!=wire::TraversalReceipt::Version1||value.grips.empty()||value.grips.size()>2)return false;
    const auto parsed=wire::detail::parseEnvelope(value.topology,p,tp,trv);
    if(!parsed)return false;
    const auto& g=parsed->topology.geometry;const auto& s=parsed->topology.seed;
    if(s.members.size()!=2||s.frame!=g.activationTick)return false;
    std::array<bool,2> seen{};
    for(const auto& item:value.grips){
        const auto& t=item.transfer;
        if(!tw::transferSyntax(t)||!topology::bounded(item.center)||!topology::bounded(item.otherCenter))return false;
        const auto& a=t.next.targets[0]->activation;const auto& c=a.content;
        if(c.request.world!=g.world||c.request.fieldEpoch!=g.fieldEpoch||c.request.domainEpoch!=s.epoch||
           c.nextTx!=g.transaction||c.job!=g.job||c.digest!=g.digest||c.geometryRevision!=s.geometryRevision||
           c.origin.chunk.x!=g.originChunkX||c.origin.chunk.z!=g.originChunkZ||c.origin.revision!=s.originId||
           a.activationTick!=g.activationTick||a.completedDomainTick+1!=s.frame)return false;
        const auto valid=[&](const wire::ActionStamp& q,uint64_t tick,bool prior){
            // The native motor can lose the grip during the activation
            // interval. Preserve its exact terminal receipt, not a fake hold.
            return q.valid(tick)&&!q.suspended&&q.phase==tr::Phase::Attached&&
                (q.active?q.held==tr::bit(tr::Role::Front):!prior&&!q.held&&q.clip==tr::ClipPhase::Finished)&&
                q.sequence==t.next.sequence&&q.start==t.next.start&&q.expires==t.next.expires&&
                q.definition==t.next.definition&&q.definitionRevision==t.next.definitionRevision&&q.asset==t.next.asset&&
                q.assetRevision==t.next.assetRevision&&q.profile==t.next.profile;
        };
        if(!valid(item.previous,a.completedDomainTick,true))return false;
        size_t i=0;
        for(;i<s.members.size();++i)if(s.members[i].player==t.next.scope.pawn&&s.members[i].generation==t.next.scope.pawnEpoch)break;
        if(i==s.members.size()||seen[i]||!parsed->actions[i]||!valid(*parsed->actions[i],s.frame,false))return false;
        seen[i]=true;
    }
    if(value.grips.size()==2&&(!wire::eq(value.grips[0].center,value.grips[1].otherCenter)||!wire::eq(value.grips[1].center,value.grips[0].otherCenter)))return false;
    // A cutover must not smuggle any unaccounted action reference.
    for(size_t i=0;i<seen.size();++i)if(bool(parsed->actions[i])!=seen[i])return false;
    return true;
}
inline std::optional<wire::Bytes> encode(const Envelope& value,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(value.topology.size()>transport::cutover(tp)||!matches(value,p,tp,trv))return {};
    std::array<wire::Bytes,2> transfers;
    size_t n=Header+value.topology.size();
    for(size_t i=0;i<value.grips.size();++i){
        auto t=tw::encodeTransfer(value.grips[i].transfer);if(!t)return {};
        n+=WitnessHeader+t->size();transfers[i]=std::move(*t);
    }
    if(n>transport::cutover(tp))return {};
    wire::Writer w(n);
    w.u(Magic,4);w.u(2,1);w.u(value.grips.size(),1);w.u(value.topology.size(),4);
    w.b.insert(w.b.end(),value.topology.begin(),value.topology.end());
    for(size_t i=0;i<value.grips.size();++i){
        w.u(transfers[i].size(),2);wire::writeAction(w,value.grips[i].previous);w.xz(value.grips[i].center);w.xz(value.grips[i].otherCenter);
        w.b.insert(w.b.end(),transfers[i].begin(),transfers[i].end());
    }
    return std::move(w.b);
}
inline std::optional<Envelope> decode(std::span<const uint8_t> bytes,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(bytes.size()<Header||bytes.size()>transport::cutover(tp))return {};
    wire::Reader h(bytes.first(Header));
    if(h.u(4)!=Magic||h.u(1)!=2)return {};
    const auto count=h.u(1),size=h.u(4);
    if(!h.done()||!count||count>2||size>bytes.size()-Header||size<wire::HeaderBytes)return {};
    Envelope value;
    auto payload=bytes.subspan(Header,size_t(size));
    const auto parsed=wire::detail::parseEnvelope(payload,p,tp,trv);
    if(!parsed||!parsed->topology.seed.frame)return {};
    value.topology.assign(payload.begin(),payload.end());
    auto rest=bytes.subspan(Header+size_t(size));
    for(uint64_t i=0;i<count;++i){
        if(rest.size()<WitnessHeader)return {};
        wire::Reader r(rest.first(WitnessHeader));
        const auto len=r.u(2);
        auto stamp=wire::readAction(r,parsed->topology.seed.frame-1);
        auto center=r.xz(),otherCenter=r.xz();
        if(!r.done()||!stamp||len>tw::TransferMax||len>rest.size()-WitnessHeader)return {};
        auto t=tw::decodeTransfer(rest.subspan(WitnessHeader,size_t(len)));if(!t)return {};
        value.grips.push_back({std::move(*t),*stamp,center,otherCenter});
        rest=rest.subspan(WitnessHeader+size_t(len));
    }
    if(!rest.empty()||!matches(value,p,tp,trv))return {};
    return value;
}
inline constexpr uint32_t NativeMagic=0x32434750u; // PGC2, NP10 only
inline constexpr size_t NativeHeader=13;
struct NativeEnvelope {wire::Bytes completed,topology;};
inline bool isNativeEnvelope(std::span<const uint8_t> bytes){
    if(bytes.size()<4)return false;wire::Reader r(bytes.first(4));return r.u(4)==NativeMagic;
}
inline bool nativeMatches(const NativeEnvelope& e,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(p!=wire::Profile::Legacy||tp!=transport::Profile::Scaled||trv!=wire::TraversalReceipt::Version2Owners||
       e.completed.empty()||e.topology.empty()||NativeHeader+e.completed.size()+e.topology.size()>transport::cutover(tp))return false;
    const auto old=wire::detail::parseEnvelope(e.completed,p,tp,trv),next=wire::detail::parseEnvelope(e.topology,p,tp,trv);
    if(!old||!next)return false;
    const auto& a=old->topology;const auto& b=next->topology;
    if(a.seed.members.size()!=2||b.seed.members.size()!=2||a.seed.epoch!=b.seed.epoch||
       a.seed.frame==UINT64_MAX||b.seed.frame!=a.seed.frame+1||b.geometry.activationTick!=b.seed.frame||
       a.geometry.transaction==UINT64_MAX||b.geometry.transaction!=a.geometry.transaction+1||
       b.geometry.job<=a.geometry.job||a.seed.geometryRevision==UINT64_MAX||b.seed.geometryRevision!=a.seed.geometryRevision+1||
       a.geometry.world!=b.geometry.world||a.geometry.fieldEpoch!=b.geometry.fieldEpoch||
       a.geometry.originChunkX!=b.geometry.originChunkX||a.geometry.originChunkZ!=b.geometry.originChunkZ||
       a.seed.originId!=b.seed.originId||a.seed.nativeOrigin!=b.seed.nativeOrigin||
       a.seed.ownPlayer!=b.seed.ownPlayer||a.seed.objectOwners!=b.seed.objectOwners)return false;
    bool any=false;
    for(size_t i=0;i<2;++i){
        const auto& x=a.seed.members[i];const auto& y=b.seed.members[i];
        if(x.player!=y.player||x.generation!=y.generation||x.capsule!=y.capsule||x.rig||y.rig)return false;
        if(!next->actions[i])continue;
        if(!old->actions[i])return false;
        const auto& u=*old->actions[i];const auto& v=*next->actions[i];
        if(!u.active||u.suspended||u.phase!=tr::Phase::Attached||u.held!=tr::bit(tr::Role::Front)||
           v.suspended||v.phase!=tr::Phase::Attached||
           (v.active?v.held!=tr::bit(tr::Role::Front):v.held||v.clip!=tr::ClipPhase::Finished)||
           std::tie(u.sequence,u.start,u.expires,u.definition,u.definitionRevision,u.asset,u.assetRevision,u.profile)!=
           std::tie(v.sequence,v.start,v.expires,v.definition,v.definitionRevision,v.asset,v.assetRevision,v.profile))return false;
        any=true;
    }
    return any;
}
inline std::optional<wire::Bytes> encodeNative(const NativeEnvelope& e,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(!nativeMatches(e,p,tp,trv))return {};
    wire::Writer w(NativeHeader+e.completed.size()+e.topology.size());
    w.u(NativeMagic,4);w.u(1,1);w.u(e.completed.size(),4);w.u(e.topology.size(),4);
    w.b.insert(w.b.end(),e.completed.begin(),e.completed.end());w.b.insert(w.b.end(),e.topology.begin(),e.topology.end());return std::move(w.b);
}
inline std::optional<NativeEnvelope> decodeNative(std::span<const uint8_t> bytes,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(bytes.size()<NativeHeader||bytes.size()>transport::cutover(tp))return {};
    wire::Reader h(bytes.first(NativeHeader));if(h.u(4)!=NativeMagic||h.u(1)!=1)return {};
    const auto a=h.u(4),b=h.u(4);
    if(!h.done()||!a||!b||a+b!=bytes.size()-NativeHeader)return {};
    auto completed=bytes.subspan(NativeHeader,size_t(a)),topology=bytes.subspan(NativeHeader+size_t(a));
    NativeEnvelope e{{completed.begin(),completed.end()},{topology.begin(),topology.end()}};
    return nativeMatches(e,p,tp,trv)?std::optional<NativeEnvelope>(std::move(e)):std::nullopt;
}
// A stable owner slot; candidate is private to the replica transaction.
// Existing NP/admission callers read current, never a speculative entry.
// Authority retains only the exact completed activation-frame receipt. Retry
// uses identical bytes under a new existing transfer serial, never a later
// physics capture. No second clock or per-tick queue.
class PinnedCutover final {
    std::optional<j::ActivationId> id_;
    uint64_t recipient_=0;
    wire::Bytes bytes_;
public:
    bool pin(const j::BoundLease& b,const wire::Packet& packet,const std::vector<Witness>& grips,
             const Roster& roster,uint64_t recipient,transport::Profile tp){
        if(!b||!recipient||id_||grips.empty()||!matchesRoster(packet.seed,roster,recipient))return false;
        const auto& id=b->id;
        if(packet.seed.frame!=id.activationTick||packet.geometry.transaction!=id.content.nextTx||
           packet.geometry.digest!=id.content.digest||packet.geometry.job!=id.content.job||
           packet.seed.geometryRevision!=id.content.geometryRevision||
           packet.geometry.activationTick!=id.activationTick||packet.seed.ownPlayer!=recipient)return false;
        for(const auto& g:grips)if(!tw::transferSyntax(g.transfer)||g.transfer.next.targets[0]->activation!=id)return false;
        auto raw=wire::encode(packet,wire::Profile::Legacy,tp,wire::TraversalReceipt::Version1);if(!raw)return false;
        auto encoded=encode({std::move(*raw),grips},wire::Profile::Legacy,tp,wire::TraversalReceipt::Version1);
        if(!encoded)return false;
        bytes_=std::move(*encoded);id_=id;recipient_=recipient;return true;
    }
    bool pinNative(const j::BoundLease& b,const wire::Packet& completed,const wire::Packet& packet,
             const ObjectAdmission& contract,const Roster& roster,uint64_t recipient,transport::Profile tp){
        constexpr auto mode=wire::TraversalReceipt::Version2Owners;
        if(!b||!recipient||id_||!contract.descriptor(completed,roster,recipient)||!contract.descriptor(packet,roster,recipient)||
           completed.seed.frame!=b->id.completedDomainTick||packet.seed.frame!=b->id.activationTick||
           packet.geometry.transaction!=b->id.content.nextTx||packet.geometry.digest!=b->id.content.digest||
           packet.geometry.job!=b->id.content.job||packet.seed.geometryRevision!=b->id.content.geometryRevision||
           packet.geometry.activationTick!=b->id.activationTick||packet.seed.ownPlayer!=recipient)return false;
        auto old=wire::encode(completed,wire::Profile::Legacy,tp,mode),next=wire::encode(packet,wire::Profile::Legacy,tp,mode);
        if(!old||!next)return false;
        auto encoded=encodeNative({std::move(*old),std::move(*next)},wire::Profile::Legacy,tp,mode);if(!encoded)return false;
        bytes_=std::move(*encoded);id_=b->id;recipient_=recipient;return true;
    }
    bool pending()const noexcept{return bool(id_);}
    uint64_t frame()const noexcept{return id_?id_->activationTick:0;}
    std::span<const uint8_t> view(const j::BoundLease& b,uint64_t recipient)const noexcept{
        return id_&&b&&b->id==*id_&&recipient==recipient_?std::span<const uint8_t>(bytes_):std::span<const uint8_t>{};
    }
    bool installed(uint64_t tx)noexcept{
        if(!id_)return true;
        if(id_->content.nextTx!=tx)return false;
        clear();return true;
    }
    void clear()noexcept{id_.reset();recipient_=0;bytes_.clear();}
};
struct IndexOwner {
    std::shared_ptr<tw::Dependencies> current;
    explicit IndexOwner(wire::TraversalReceipt mode=wire::TraversalReceipt::Version1):
        current(std::make_shared<tw::Dependencies>(mode)){}
};
using ProfileLookup=std::function<std::optional<tr::LedgeProfile>(const TerrainActionDependency&,const Participant&)>;
inline bool isEnvelope(std::span<const uint8_t> bytes){
    if(bytes.size()<4)return false;
    wire::Reader r(bytes.first(4));return r.u(4)==Magic;
}
inline std::shared_ptr<tw::Dependencies> stage(const Envelope& value,const tw::Dependencies& current,
        const GeometryClosure& oldClosure,const GeometryClosure& nextClosure,const wire::Packet& prior,
        const Roster& roster,uint64_t recipient,const ProfileLookup& profile){
    if(!profile||!oldClosure.matches(prior)||!matchesRoster(prior.seed,roster,recipient)||
       prior.geometry!=oldClosure.stamp()||nextClosure.bound()->id.content.baseTx!=oldClosure.stamp().transaction)return {};
    const auto parsed=wire::detail::parseEnvelope(value.topology,wire::Profile::Legacy,nextClosure.transportProfile(),wire::TraversalReceipt::Version1);
    if(!matches(value,wire::Profile::Legacy,nextClosure.transportProfile(),wire::TraversalReceipt::Version1)||
       !parsed||!matchesRoster(parsed->topology.seed,roster,recipient)||!nextClosure.matches(parsed->topology))return {};
    const uint64_t tick=nextClosure.bound()->id.completedDomainTick;
    if(prior.seed.frame>tick)return {};
    auto candidate=std::make_shared<tw::Dependencies>(current);
    for(const auto& item:value.grips){
        const auto& dep=item.transfer.previous;
        const auto m=std::find_if(prior.seed.members.begin(),prior.seed.members.end(),[&](const auto& member){
            return member.player==dep.scope.pawn&&member.generation==dep.scope.pawnEpoch;
        });
        if(m==prior.seed.members.end())return {};
        const auto me=std::find_if(roster.begin(),roster.end(),[&](const auto& participant){return participant.capsule==m->capsule;});
        if(me==roster.end())return {};
        const auto& other=roster[size_t(me-roster.begin())^1u];
        const auto policy=profile(dep,*me);if(!policy)return {};
        const auto held=wire::hydrateAction(oldClosure.stamp(),*m,tick,item.previous,
            [&](const auto& g,const auto& member,uint64_t frame,const auto& a){return current.resolve(g,member,frame,a);});
        if(!held)return {};
        // The server supplies the exact completed-tick pose witness, only
        // for validation, not a local pose correction. When our actual last
        // authority frame matches, require exact action and both poses.
        if(prior.seed.frame==tick){
            const auto body=[&](Key k){return std::find_if(prior.seed.bodies.begin(),prior.seed.bodies.end(),[&](const auto& b){return b.key==k;});};
            const auto b=body(me->capsule),o=body(other.capsule);
            if(!m->action||!sameAction(*m->action,*held)||b==prior.seed.bodies.end()||o==prior.seed.bodies.end()||
               !wire::eq(b->pose.p,item.center)||!wire::eq(o->pose.p,item.otherCenter))return {};
        }
        const tr::Vec2 center{item.center.x,item.center.z};
        const tr::FeatureCoverage coverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
        const auto materials=[](const f::Material& mat){return mat.solid?uint64_t(mat.traversal):0;};
        const auto& old=oldClosure.bound();const auto& next=nextClosure.bound();
        const tr::View ov{dep.scope,tick,dep.profile,old->id.content.job,true};
        const tr::View nv{dep.scope,tick+1,dep.profile,next->id.content.job,true};
        auto of=tr::BoundFieldTraversal::build(ov,old,old,tick,coverage,materials);
        auto nf=tr::BoundFieldTraversal::build(nv,next,next,tick+1,coverage,materials);
        if(!of||!nf)return {};
        const auto anchor=of->resolve(*dep.targets[0]);
        if(anchor.status!=tr::Availability::Valid)return {};
        const auto off=held->definition.gripOffsets[unsigned(tr::Phase::Attached)];
        const tr::Vec2 hang{anchor.anchor.x+off.x,anchor.anchor.z+off.z};
        const auto& cap=policy->capsule;
        const double stem=cap.halfHeightCm-cap.radiusCm+other.half-other.radius;
        if(!policy->valid()||tr::detail::segmentDistance(center,hang,{item.otherCenter.x,item.otherCenter.z-stem},
              {item.otherCenter.x,item.otherCenter.z+stem})<cap.radiusCm+other.radius)return {};
        auto staged=candidate->stageStaticGrip(item.transfer,roster,oldClosure,nextClosure,*of,*nf,*m,*held,*policy,center);
        if(!staged)return {};
        candidate=std::move(staged);
    }
    return candidate;
}
inline std::shared_ptr<tw::Dependencies> stageNative(const NativeEnvelope& e,const tw::Dependencies& current,
        const GeometryClosure& oldClosure,const GeometryClosure& nextClosure,const wire::Packet& prior,
        const ObjectAdmission& contract,const Roster& roster,uint64_t recipient){
    constexpr auto p=wire::Profile::Legacy;constexpr auto mode=wire::TraversalReceipt::Version2Owners;
    const auto tp=nextClosure.transportProfile();
    if(current.receiptMode()!=mode||!nativeMatches(e,p,tp,mode)||!oldClosure.matches(prior)||
       !contract.descriptor(prior,roster,recipient))return {};
    const auto resolve=[&](const auto& g,const auto& m,uint64_t t,const auto& a){return current.resolve(g,m,t,a);};
    const auto old=wire::decode(e.completed,p,tp,mode,resolve);
    const auto next=wire::detail::parseEnvelope(e.topology,p,tp,mode);
    if(!old||!next||!oldClosure.matches(*old)||!nextClosure.matches(next->topology)||
       !contract.descriptor(*old,roster,recipient)||!contract.descriptor(next->topology,roster,recipient)||
       old->seed.frame!=nextClosure.bound()->id.completedDomainTick||prior.seed.frame>old->seed.frame)return {};
    if(prior.seed.frame==old->seed.frame){
        const auto known=wire::encode(prior,p,tp,mode);if(!known||*known!=e.completed)return {};
    }
    const auto domain=topology::FrozenDomain::fromAuthority(old->seed);
    if(!domain)return {};
    const auto binding=[&](Key k){return domain->binding(k);};
    auto candidate=std::make_shared<tw::Dependencies>(current);
    for(size_t i=0;i<2;++i){
        if(!next->actions[i])continue;
        const auto& member=old->seed.members[i];
        if(!member.action)return {};
        const auto stamp=wire::actionStamp(*member.action);
        const auto offer=current.canonicalTerrain(oldClosure.stamp(),member,old->seed.frame,stamp);
        if(!offer||!offer->nativeFront)return {};
        const auto& held=*member.action;
        const tw::Definition trusted{held.definition,held.ticket.plan.required,held.ticket.plan.grips};
        const auto proof=tw::NativeGripCutoverProof::prove(*offer,trusted,oldClosure,nextClosure,contract,*old,roster,recipient,member.capsule,binding);
        if(!proof)return {};
        auto staged=candidate->stageNativeGrip(*proof,oldClosure,nextClosure,member);if(!staged)return {};
        candidate=std::move(staged);
        const auto action=wire::hydrateAction(next->topology.geometry,next->topology.seed.members[i],next->topology.seed.frame,*next->actions[i],
            [&](const auto& g,const auto& m,uint64_t t,const auto& a){return candidate->resolve(g,m,t,a);});
        if(!action||!continuesTraversal(held,*action))return {};
    }
    return candidate;
}
} // namespace d32::terrain::j3::gripcutover
