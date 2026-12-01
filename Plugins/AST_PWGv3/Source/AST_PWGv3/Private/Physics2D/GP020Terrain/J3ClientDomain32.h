// J3 offline client domain foundation. Trusted caller is the authenticated
// authority receipt channel + local field/render owner, not a remote client.
// No second topology codec, no native handles on wire, no legacy fixture.
// Fixed two-capsule, removal-only, fixed-origin slice; UE transport not wired.
#pragma once
#include "JointContentDigest32.h"
#include "../GP020Wire/TopologyWire32.h"
#include <memory>
#include <optional>
namespace d32::terrain::j3 {
namespace j=pwg::j1;namespace f=pwg::field;
enum class FieldInstall {Snapshot,Delta};
struct Participant {
    uint64_t player=0,generation=0;Key capsule{};float radius=0,half=0,mass=0;
};
using Roster=std::array<Participant,2>;
// Construct from independently reconstructed local canonical field, NOT from
// topology packet. Owner supplies a local immutable bound lease; verify
// canonical bytes, complete derived owners/halo and regenerate one-sided runs.
class GeometryClosure final {
    j::BoundLease bound_;
    wire::GeometryStamp stamp_{};
    std::vector<topology::Segment> runs_;
    GeometryClosure()=default;
    static XZ toCm(f::a1::Metres p){return cm({float(p.x),float(p.z)});}
    static bool sameShape(const topology::Segment& a,const topology::Segment& b){
        return a.oneSided&&b.oneSided&&a.friction==b.friction&&wire::eq(a.a,b.a)&&wire::eq(a.b,b.b)&&
            wire::eq(a.ghostBefore,b.ghostBefore)&&wire::eq(a.ghostAfter,b.ghostAfter);
    }
public:
    static std::shared_ptr<const GeometryClosure> deriveVerified(const j::BoundLease& b){
        try{
            if(!b||!b->source||!b->finalRoot||!b->source->unboundPreview)return {};
            const auto& c=*b->source;const auto& id=b->id.content;
            const auto& root=b->finalRoot;const auto& preview=c.unboundPreview;
            if(!(id==c.id)||!id.request.world||!id.request.fieldEpoch||!id.request.domainEpoch||!id.job||
               !id.origin.revision||id.origin.radius<0||id.origin.radius>8||!id.geometryRevision||
               id.baseTx==UINT64_MAX||id.nextTx!=id.baseTx+1||!b->id.activationTick||
               b->id.completedDomainTick!=b->id.activationTick-1||b->id.nativeOutputFrame<0||
               root->transaction()!=id.nextTx||preview->transaction()!=id.nextTx||root->tick()!=b->id.activationTick||
               root->config().world!=id.request.world||root->config().side!=128||
               root->chunks()!=preview->chunks()||&root->registry()!=&preview->registry()||
               root->chunks().size()>12||c.owners.size()!=2||c.totalRuns==0||c.totalRuns>128)return {};
            const auto& x=root->config();const auto& y=preview->config();
            if(x.world!=y.world||x.generatorVersion!=y.generatorVersion||x.generatorHash!=y.generatorHash||
               x.seed!=y.seed||x.schema!=y.schema||x.cellCmNumerator!=y.cellCmNumerator||
               x.cellCmDenominator!=y.cellCmDenominator||x.side!=y.side||!x.cellCmDenominator)return {};
            size_t owner=0,cells=0;
            auto out=std::shared_ptr<GeometryClosure>(new GeometryClosure);
            for(const auto& [key,chunk]:root->chunks()){
                if(!chunk||chunk->stamp().epoch!=id.request.fieldEpoch||chunk->stamp().key!=key||
                   chunk->side()!=128)return {};
                cells+=size_t(chunk->side())*chunk->side();
                auto contour=root->derived(key);
                if(contour!=preview->derived(key))return {};
                if(!contour)continue;
                if(owner>=c.owners.size())return {};
                const auto& manifest=c.owners[owner++];
                if(manifest.key!=key||manifest.owner!=chunk->stamp()||manifest.owner!=contour->owner||
                   manifest.halo!=contour->dependencies)return {};
                auto geometry=f::a1::geometry(root,key,id.origin,id.job,128-out->runs_.size());
                if(!geometry.value||geometry.value->runs.size()!=contour->runs.size())return {};
                for(const auto& r:geometry.value->runs){
                    topology::Segment s;s.oneSided=true;s.friction=.7f;
                    s.a=toCm(r.a);s.b=toCm(r.b);s.ghostBefore=toCm(r.ghostBefore);s.ghostAfter=toCm(r.ghostAfter);
                    if(!topology::bounded(s.a)||!topology::bounded(s.b)||!topology::bounded(s.ghostBefore)||
                       !topology::bounded(s.ghostAfter)||r.direction>3)return {};
                    out->runs_.push_back(s);
                }
            }
            if(owner!=c.owners.size()||cells!=c.totalCells||out->runs_.size()!=c.totalRuns||
               !digest::validateContent(c))return {};
            out->bound_=b;
            out->stamp_={id.request.world,id.request.fieldEpoch,id.nextTx,id.job,b->id.activationTick,
                id.origin.chunk.x,id.origin.chunk.z,id.digest};
            return out;
        }catch(...){return {};}
    }
    const j::BoundLease& bound()const noexcept{return bound_;}
    const wire::GeometryStamp& stamp()const noexcept{return stamp_;}
    uint64_t revision()const noexcept{return bound_->id.content.geometryRevision;}
    bool matches(const wire::Packet& p)const{
        const auto& id=bound_->id;
        if(p.geometry!=stamp_||p.seed.epoch!=id.content.request.domainEpoch||
           p.seed.geometryRevision!=id.content.geometryRevision||p.seed.originId!=id.content.origin.revision||
           uint64_t(p.seed.nativeOrigin)+id.activationTick-1!=uint64_t(id.nativeOutputFrame)||
           p.seed.segments.size()!=runs_.size())return false;
        // Exact geometry bijection independent of received app IDs. Stable ID
        // transitions are separately checked by existing wire::Gate.
        std::array<bool,128> seen{};
        for(const auto& s:p.seed.segments){
            size_t found=runs_.size();
            for(size_t i=0;i<runs_.size();++i)if(!seen[i]&&sameShape(s,runs_[i])){
                if(found!=runs_.size())return false;
                found=i;
            }
            if(found==runs_.size())return false;
            seen[found]=true;
        }
        return true;
    }
};
// Exact identity from the admitted server roster / actual local AST descriptor.
// Never fill this trusted contract from the unverified physics packet itself.
inline bool matchesParticipants(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){
    if(!recipient||s.ownPlayer!=recipient||r.empty()||r.size()>2||s.members.size()!=r.size()||s.bodies.size()!=r.size()||
       !s.joints.empty()||!s.groups.empty()||(r.size()==2&&(r[0].player==r[1].player||r[0].capsule==r[1].capsule)))return false;
    // Actual Box2D float metre/cm and density/mass round trips need the
    // existing AST descriptor tolerance (0.01 cm/kg). Identity, revision,
    // topology shape and canonical terrain run coordinates remain exact.
    auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};
    bool own=false;
    for(const auto& x:r){
        if(!x.player||!x.generation||x.capsule.epoch!=s.epoch||!x.capsule.id)return false;
        const auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& v){return v.player==x.player;});
        const auto b=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& v){return v.key==x.capsule;});
        if(m==s.members.end()||b==s.bodies.end()||m->generation!=x.generation||m->capsule!=x.capsule||m->rig||
           b->shape!=topology::Shape::Capsule||!near(b->half.x,x.radius)||!near(b->half.z,x.half)||!near(b->mass,x.mass))return false;
        own|=x.player==recipient;
    }
    return own;
}
// Client admission is still strictly two actual members. The one-member
// descriptor is used only by the authenticated surviving authority.
inline bool matchesRoster(const topology::Seed& s,const Roster& r,uint64_t recipient){return matchesParticipants(s,r,recipient);}
enum class Receive {Rejected,WaitingGeometry,NeedSnapshot,Duplicate,Reused,Restored,Reseeded};
// The owner provides the *actual* local field current root and exact rendered
// bound lease after its publication/witness. ResourcesReady alone is NOT
// sufficient. Tests supply PortableMock explicitly; UE adapter is pending.
struct InstalledField {
    std::shared_ptr<const GeometryClosure> closure;
    j::Root committedRoot;
    j::BoundLease observedRender;
    FieldInstall kind=FieldInstall::Delta;
    bool coherent()const noexcept{
        return closure&&committedRoot==closure->bound()->finalRoot&&observedRender==closure->bound();
    }
};
class ClientDomain final {
    wire::Gate gate_;
    std::unique_ptr<topology::FrozenDomain> world_;
    std::shared_ptr<const GeometryClosure> geometry_;
    struct Pending{wire::GeometryStamp stamp;uint64_t revision=0,frame=0,epoch=0,origin=0;int64_t nativeOrigin=-1;};
    std::optional<Pending> pending_;
    bool blocked_=true, membershipClosed_=false;
    uint64_t recipient_=0;
    static constexpr uint64_t RemoteHold=2;
    // Pilot bound, not a production latency target; below the 61-frame history.
    static constexpr uint64_t MaxLead=30;
    static bool fixedMembers(const topology::Seed& a,const topology::Seed& b){
        if(a.members.size()!=b.members.size())return false;
        for(size_t i=0;i<a.members.size();++i){
            const auto& x=a.members[i];const auto& y=b.members[i];
            if(x.player!=y.player||x.generation!=y.generation||x.capsule!=y.capsule||x.rig!=y.rig)return false;
        }
        return true;
    }
    bool checkLocal(const Roster& roster,const InstalledField& installed){
        const auto* old=gate_.receipt();
        if(membershipClosed_)return false;
        if(old&&!matchesRoster(old->seed,roster,recipient_)){
            membershipClosed_=true;blocked_=true;return false;
        }
        if(geometry_&&(!installed.coherent()||installed.closure->bound()!=geometry_->bound())){
            blocked_=true;return false;
        }
        return ready();
    }
    static bool sameSession(const wire::Packet& a,const wire::Packet& b){
        return a.geometry.world==b.geometry.world&&a.geometry.fieldEpoch==b.geometry.fieldEpoch&&
            a.seed.epoch==b.seed.epoch&&a.seed.ownPlayer==b.seed.ownPlayer&&
            a.seed.nativeOrigin==b.seed.nativeOrigin&&a.seed.originId==b.seed.originId&&
            a.geometry.originChunkX==b.geometry.originChunkX&&a.geometry.originChunkZ==b.geometry.originChunkZ;
    }
    bool remember(const wire::Packet& p){
        if(pending_){
            if(p.geometry.world!=pending_->stamp.world||p.geometry.fieldEpoch!=pending_->stamp.fieldEpoch||
               p.geometry.originChunkX!=pending_->stamp.originChunkX||p.geometry.originChunkZ!=pending_->stamp.originChunkZ||
               p.seed.epoch!=pending_->epoch||p.seed.originId!=pending_->origin||p.seed.nativeOrigin!=pending_->nativeOrigin||
               p.seed.geometryRevision<pending_->revision||p.seed.frame<pending_->frame)return false;
            if(p.seed.geometryRevision==pending_->revision&&p.geometry!=pending_->stamp)return false;
            if(p.seed.geometryRevision>pending_->revision&&p.geometry.transaction<=pending_->stamp.transaction)return false;
        }
        pending_=Pending{p.geometry,p.seed.geometryRevision,p.seed.frame,p.seed.epoch,p.seed.originId,p.seed.nativeOrigin};blocked_=true;return true;
    }
public:
    explicit ClientDomain(uint64_t recipient):recipient_(recipient){}
    // Prepare a new physics/history closure while the real field and renderer
    // are still staged. NO gameplay is exposed until the actual CAS and
    // matching local presentation. Allocation and native binding validation
    // finish before the field owner commits.
    std::unique_ptr<ClientDomain> prepareCutover(std::span<const uint8_t> data,const Roster& roster,
            const std::shared_ptr<const GeometryClosure>& target,FieldInstall kind){
        blocked_=true;
        try{
            if(membershipClosed_||!target)return {};
            const auto* old=gate_.receipt();
            if(old&&!matchesRoster(old->seed,roster,recipient_)){membershipClosed_=true;return {};}
            auto p=wire::decode(data);
            if(!p||!matchesRoster(p->seed,roster,recipient_)||!target->matches(*p))return {};
            if(old&&(!sameSession(*p,*old)||!fixedMembers(p->seed,old->seed)||
               p->seed.geometryRevision<=old->seed.geometryRevision||
               p->geometry.transaction<=old->geometry.transaction||p->geometry.job<=old->geometry.job||
               p->geometry.activationTick<=old->seed.frame))return {};
            const bool gap=!old||p->geometry.transaction-old->geometry.transaction!=1||
                p->seed.geometryRevision-old->seed.geometryRevision!=1;
            if(gap&&kind!=FieldInstall::Snapshot)return {};
            if(old&&kind==FieldInstall::Delta&&target->bound()->id.content.baseTx!=old->geometry.transaction)return {};
            if(!remember(*p))return {};
            auto admission=gate_.inspect(data,*p);
            if(admission==wire::Admission::Rejected||admission==wire::Admission::Duplicate)return {};
            auto replacement=topology::FrozenDomain::fromAuthority(p->seed);
            if(!replacement)return {};
            for(const auto& x:p->seed.segments)if(!replacement->binding(x.key))return {};
            for(const auto& x:p->seed.bodies)if(!replacement->binding(x.key))return {};
            auto out=std::make_unique<ClientDomain>(recipient_);
            out->gate_=gate_;
            if(!out->gate_.commit(data,*p,admission))return {};
            out->geometry_=target;out->world_=std::move(replacement);
            out->pending_=pending_;out->blocked_=true;
            return out;
        }catch(...){return {};}
    }
    // Only the coordinator calls after the actual local CAS and exact render
    // observation. No allocation, no physics advance, no artificial witness.
    bool openCutover(const Roster& roster,const InstalledField& installed){
        if(membershipClosed_||!geometry_||!world_||!gate_.receipt()||
           !installed.coherent()||installed.closure->bound()!=geometry_->bound()||
           !matchesRoster(gate_.receipt()->seed,roster,recipient_))return false;
        pending_.reset();blocked_=false;return true;
    }
    void closeForCutover()noexcept{blocked_=true;}
    bool ready()const noexcept{return !membershipClosed_&&!blocked_&&world_&&geometry_&&gate_.receipt();}
    // Diagnostics only; gameplay must use the live owner view below.
    const topology::Seed* receipt()const noexcept{return ready()?&world_->receipt():nullptr;}
    const topology::Seed* gameplay(const Roster& roster,const InstalledField& installed){return checkLocal(roster,installed)?&world_->receipt():nullptr;}
    static constexpr uint64_t maxLead()noexcept{return MaxLead;}
    const wire::Packet* authority()const noexcept{return gate_.receipt();}
    size_t frames()const noexcept{return ready()?world_->frames():0;}
    void reset(){world_.reset();geometry_.reset();gate_.reset();pending_.reset();blocked_=true;membershipClosed_=false;}
    // Called with bytes from authenticated server only. No queue of incoming
    // packets: retain one newest pending identity; request a fresh receipt
    // after field installation, never replay a receipt against newer geometry.
    Receive receive(std::span<const uint8_t> data,const Roster& roster,const InstalledField& installed){
        try{
            const auto* old=gate_.receipt();
            if(membershipClosed_)return Receive::Rejected;
            if(old&&!matchesRoster(old->seed,roster,recipient_)){
                membershipClosed_=true;blocked_=true;return Receive::Rejected;
            }
            // Even malformed/stale incoming data cannot leave prediction open
            // when the independently supplied current local field has changed.
            if(geometry_&&(!installed.coherent()||installed.closure->bound()!=geometry_->bound()))blocked_=true;
            auto p=wire::decode(data);
            if(!p||!matchesRoster(p->seed,roster,recipient_)||(old&&!fixedMembers(p->seed,old->seed)))return Receive::Rejected;
            if(old&&(!sameSession(*p,*old)||p->seed.frame<old->seed.frame||
               p->seed.revision<old->seed.revision||p->seed.geometryRevision<old->seed.geometryRevision||
               p->geometry.transaction<old->geometry.transaction||p->geometry.job<old->geometry.job||
               p->seed.high<old->seed.high||!wire::identityTransition(p->seed,old->seed)))return Receive::Rejected;
            if(old&&p->seed.geometryRevision==old->seed.geometryRevision&&p->geometry!=old->geometry)return Receive::Rejected;
            const bool change=!old||p->seed.geometryRevision!=old->seed.geometryRevision;
            if(old&&change&&(p->seed.frame<=old->seed.frame||p->geometry.activationTick<=old->seed.frame||
               p->geometry.transaction<=old->geometry.transaction||p->geometry.job<=old->geometry.job||
               p->seed.revision<=old->seed.revision))return Receive::Rejected;
            const bool gap=!old||(change&&(p->geometry.transaction-old->geometry.transaction!=1||
                p->seed.geometryRevision-old->seed.geometryRevision!=1));
            if(pending_&&!remember(*p))return Receive::Rejected;
            if(change&&!remember(*p))return Receive::Rejected;
            if(!installed.coherent()||!installed.closure->matches(*p)){
                if(!remember(*p))return Receive::Rejected;
                return gap?Receive::NeedSnapshot:Receive::WaitingGeometry;
            }
            if(gap&&installed.kind!=FieldInstall::Snapshot)return Receive::NeedSnapshot;
            if(old&&change&&installed.kind==FieldInstall::Delta&&
               installed.closure->bound()->id.content.baseTx!=old->geometry.transaction)return Receive::NeedSnapshot;
            // After independent geometry/roster verification, the server's
            // validated app IDs and dynamic receipt are the trusted descriptor
            // for the existing gate. No peer can submit this to authority.
            const auto admission=gate_.inspect(data,*p);
            if(admission==wire::Admission::Rejected)return Receive::Rejected;
            if(admission==wire::Admission::Duplicate){
                if(!world_||!geometry_||geometry_->bound()!=installed.closure->bound())return Receive::WaitingGeometry;
                if(blocked_)return Receive::WaitingGeometry; // require a fresh authority receipt after any barrier
                return Receive::Duplicate;
            }
            wire::Gate staged=gate_;
            if(!staged.commit(data,*p,admission))return Receive::Rejected;
            const bool same=world_&&geometry_&&geometry_->bound()==installed.closure->bound()&&!change;
            Receive result=Receive::Reseeded;
            std::unique_ptr<topology::FrozenDomain> replacement;
            if(same){
                const auto* at=world_->receiptAt(p->seed.frame);
                auto exact=at?wire::encode({p->geometry,*at}):std::nullopt;
                if(exact&&exact->size()==data.size()&&std::equal(data.begin(),data.end(),exact->begin())){
                    if(world_->receipt().frame==p->seed.frame)result=Receive::Reused;
                    else if(world_->restore(p->seed.frame))result=Receive::Restored;
                    else {blocked_=true;return Receive::Rejected;}
                }
            }
            if(result==Receive::Reseeded){
                replacement=topology::FrozenDomain::fromAuthority(p->seed);
                if(!replacement){blocked_=true;return Receive::Rejected;}
            }
            if(replacement)world_=std::move(replacement); // discard old geometry history at cutover
            geometry_=installed.closure;gate_=std::move(staged);pending_.reset();blocked_=false;
            return result;
        }catch(...){blocked_=true;return Receive::Rejected;}
    }
    // A matched NP authority receipt need not rewind a still-exact local
    // history. Advance the authenticated watermark only after independent
    // closure and retained native snapshot equality. Never reconstruct,
    // extrapolate, or reopen a suspended/retired domain here.
    bool confirmExact(std::span<const uint8_t> data,const Roster& roster,const InstalledField& installed){
        try{
            if(!checkLocal(roster,installed))return false;
            auto p=wire::decode(data);const auto* old=gate_.receipt();
            if(!p||!old||!sameSession(*p,*old)||!fixedMembers(p->seed,old->seed)||
               !matchesRoster(p->seed,roster,recipient_)||!geometry_->matches(*p)||
               p->seed.frame<old->seed.frame||p->seed.frame>world_->receipt().frame)return false;
            const auto* at=world_->receiptAt(p->seed.frame);
            auto exact=at?wire::encode({p->geometry,*at}):std::nullopt;
            if(!exact||exact->size()!=data.size()||!std::equal(data.begin(),data.end(),exact->begin()))return false;
            const auto admission=gate_.inspect(data,*p);
            if(admission==wire::Admission::Rejected)return false;
            return gate_.commit(data,*p,admission);
        }catch(...){return false;}
    }
    // Local AST input + at most two ticks of last AUTHORITATIVE remote input,
    // never extrapolate remote jump. No durable events emitted by prediction.
    bool advance(const Input& local,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed))return false;
        const auto& s=world_->receipt();const auto& auth=gate_.receipt()->seed;
        if(s.frame<auth.frame||s.frame-auth.frame>=MaxLead)return false;
        const auto own=std::find_if(s.members.begin(),s.members.end(),[&](const auto& m){return m.player==recipient_;});
        if(own==s.members.end()||!topology::validInput(local,own->capsule))return false;
        std::vector<Input> inputs;inputs.reserve(2);
        for(const auto& m:auth.members){
            if(m.player==recipient_){inputs.push_back(local);continue;}
            Input i{m.capsule,0,0,false};
            if(m.lastCommand&&s.frame+1>=m.lastCommand&&s.frame+1-m.lastCommand<=RemoteHold){
                i.targetX=m.last.targetX;i.active=m.last.active;
            }
            inputs.push_back(i);
        }
        if(!world_->step(s.frame+1,std::move(inputs))){blocked_=true;return false;}
        return true;
    }
    // NP local history is not authority: restore only an exact already
    // retained seed in the current revision, never rebuild from local bytes.
    bool alignExact(std::span<const uint8_t> bytes,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed))return false;
        auto p=wire::decode(bytes);
        if(!p||!matchesRoster(p->seed,roster,recipient_)||!geometry_->matches(*p)||
           p->seed.frame<gate_.receipt()->seed.frame)return false;
        const auto* at=world_->receiptAt(p->seed.frame);
        auto exact=at?wire::encode({p->geometry,*at}):std::nullopt;
        if(!exact||exact->size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),exact->begin()))return false;
        return world_->receipt().frame==p->seed.frame||restoreLocal(p->seed.frame,p->geometry,roster,installed);
    }
    bool restoreLocal(uint64_t frame,const wire::GeometryStamp& expected,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed)||geometry_->stamp()!=expected||frame<gate_.receipt()->seed.frame||
           !world_->receiptAt(frame))return false;
        if(!world_->restore(frame)){blocked_=true;return false;}
        return true;
    }
    ContactView ground(Key k,const Roster& roster,const InstalledField& installed){return checkLocal(roster,installed)?world_->ground(k):ContactView{};}
};
} // namespace d32::terrain::j3
