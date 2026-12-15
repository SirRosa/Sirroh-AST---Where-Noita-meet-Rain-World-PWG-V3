// Game-thread, owner-side identity bookkeeping only. Authentication is an
// upstream server service; no packet, UE PlayerId, PawnEpoch, or object address
// is a principal or proof. No physics/membership authority lives here.
#pragma once
#include "J3PeerIdentity32.h"
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>
namespace d32::terrain::j3 {
enum class NativeConnectionSource:uint8_t {VerifiedProvider,DeveloperLocalHost,DeveloperGrant};
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
struct DeveloperNativePolicy {};
namespace developer {template<class Handle>class GrantRegistry;template<class Handle>struct Ticket;struct Time;struct Lifecycle;enum class Life:uint8_t;enum class Kind:uint8_t;}
#define PWG_GP050_NATIVE_DEV_GATE 1
#endif
template<class Handle> struct NativeObjects {
    Handle connection,controller,playerState,pawn;
    bool valid()const noexcept{
        return connection.valid()&&controller.valid()&&playerState.valid()&&pawn.valid()&&
            connection!=controller&&connection!=playerState&&connection!=pawn&&
            controller!=playerState&&controller!=pawn&&playerState!=pawn;
    }
    bool operator==(const NativeObjects&)const=default;
};
// Produced only by a trusted server authentication adapter after verification
// for this EXACT native connection. Sequence is monotonic per registry epoch,
// issued by that adapter; accepting this struct does NOT authenticate anyone.
template<class Handle> struct VerifiedConnection {
    uint64_t epoch=0;
    PeerPrincipal principal;
    uint64_t proofSequence=0;
    Handle connection;
};
// Single instance per native world/domain epoch. Retired exact object identities
// remain tombstoned for this epoch. Bounded history: on exhaustion refuse new
// admissions; never evict a tombstone or wrap an incarnation. Limit is a scoped
// policy supplied by the owner, not a production player-count decision.
template<class Handle> class NativePeerRegistry final {
    struct Row {
        PeerConnection id;
        Handle connection;
        bool open=true;
        NativeConnectionSource source=NativeConnectionSource::VerifiedProvider;
        std::optional<NativeObjects<Handle>> objects;
        std::optional<PeerPossession> possession;
#if defined(PWG_GP050_NATIVE_DEV_GATE)
        bool published=false,retired=false;
#endif
    };
    const uint64_t epoch_;
    const size_t limit_;
    uint64_t high_=0,proofHigh_=0;
#if defined(PWG_GP050_NATIVE_DEV_GATE)
    bool developer_=false;
#endif
    std::vector<Row> rows_;
    Row* row(const PeerConnection& id){
        for(auto& r:rows_)if(r.open&&r.id==id)return &r;
        return nullptr;
    }
    const Row* row(const PeerConnection& id)const{
        for(const auto& r:rows_)if(r.open&&r.id==id)return &r;
        return nullptr;
    }
    bool seen(const Handle& h)const{
        for(const auto& r:rows_) {
            if(r.connection==h)return true;
            if(r.objects&&(r.objects->controller==h||r.objects->playerState==h||r.objects->pawn==h))return true;
        }
        return false;
    }
    std::optional<PeerConnection> reserveRow(PeerPrincipal principal,const Handle& channel,NativeConnectionSource source){
        if(!principal.valid()||!channel.valid()||rows_.size()>=limit_||
           high_==(std::numeric_limits<uint64_t>::max)()||seen(channel))return {};
        size_t active=0;
        for(const auto& r:rows_)if(r.open){
            if(r.id.principal==principal)return {};
            ++active;
        }
        if(active>=2)return {};
        const PeerConnection id{epoch_,principal,high_+1};
        rows_.push_back(Row{id,channel,true,source,{},{}});
        high_=id.incarnation;return id;
    }
public:
    NativePeerRegistry(uint64_t epoch,size_t maxIncarnations):epoch_(epoch),limit_(maxIncarnations){
        if(!epoch_||!limit_||limit_>4096)throw std::invalid_argument("J3 native identity capacity");
        rows_.reserve(limit_);
    }
#if defined(PWG_GP050_NATIVE_DEV_GATE)
    NativePeerRegistry(uint64_t epoch,size_t maxIncarnations,DeveloperNativePolicy):
        NativePeerRegistry(epoch,maxIncarnations){developer_=true;}
    // Trusted local host bootstrap; caller independently observes the actual
    // ULocalPlayer/authority and uses the same registry for the remote.
    std::optional<PeerConnection> reserveDeveloperHost(developer::GrantRegistry<Handle>& grants,const Handle& local){
        if(!developer_||!rows_.empty()||grants.scope().domainEpoch!=epoch_)return {};
        const auto host=grants.hostPrincipal();
        return host?reserveRow(*host,local,NativeConnectionSource::DeveloperLocalHost):std::nullopt;
    }
    // Never manufacture a VerifiedConnection. Exact already-bound Developer
    // grant is checked at the single identity allocation. No second row on
    // duplicate callback. Membership reservation remains with its owner.
    std::optional<PeerConnection> reserveDeveloper(developer::GrantRegistry<Handle>& grants,
            const developer::Ticket<Handle>& ticket,const Handle& actual,const developer::Time& now){
        if(!developer_||rows_.empty()||!rows_.front().open||
           rows_.front().source!=NativeConnectionSource::DeveloperLocalHost||
           grants.scope().domainEpoch!=epoch_||!grants.pending(ticket,actual,now))return {};
        if(!developerTicketLifecycle(ticket))return {};
        return reserveRow(ticket.principal,actual,NativeConnectionSource::DeveloperGrant);
    }
    // Publication is witnessed ONLY after the existing common activation.
    // close() alone is not retirement. No grant/lifecycle inference from UE IDs.
    template<class LifeRecord> LifeRecord developerLifecycle(PeerPrincipal principal,bool ownerFree)const noexcept{
        using Life=decltype(LifeRecord{}.state);
        LifeRecord out{principal,Life::Unknown,0,false};
        if(!developer_||!principal.valid()||rows_.empty()||!rows_.front().open||
           principal==rows_.front().id.principal)return out;
        const Row* last=nullptr;
        bool occupied=false;
        for(const auto& r:rows_){
            if(r.id.principal!=principal||r.source!=NativeConnectionSource::DeveloperGrant)continue;
            if(r.open)occupied=true;
            if(r.published)last=&r;
        }
        if(last&&last->possession)out.lastPawnGeneration=last->possession->pawn;
        if(occupied||(last&&!last->retired)){out.state=Life::Occupied;return out;}
        out.state=last?Life::Retired:Life::NeverAdmitted;out.slotAvailable=ownerFree;
        return out;
    }
    // Internal operator choice from the actual native history. Never use a
    // client-supplied principal, and never reuse a previously allocated subject.
    std::optional<PeerPrincipal> operatorPrincipal(bool reconnect)const noexcept{
        if(!developer_||rows_.empty()||!rows_.front().open||rows_.size()>=limit_||
           high_>(std::numeric_limits<uint64_t>::max)()-4||
           rows_.front().source!=NativeConnectionSource::DeveloperLocalHost)return {};
        const auto issuer=rows_.front().id.principal.issuer;
        uint64_t subject=rows_.front().id.principal.subject;
        const Row* latest=nullptr;
        for(const auto& r:rows_){
            if(r.source!=NativeConnectionSource::DeveloperGrant)continue;
            if(r.open||(r.published&&!r.retired)||r.id.principal.issuer!=issuer)return {};
            if(r.id.principal.subject>subject)subject=r.id.principal.subject;
            if(r.published&&r.retired)latest=&r;
        }
        if(reconnect)return latest?std::optional<PeerPrincipal>(latest->id.principal):std::nullopt;
        if(subject==(std::numeric_limits<uint64_t>::max)())return {};
        return PeerPrincipal{issuer,subject+1};
    }
    uint64_t operatorRevision()const noexcept{return developer_?high_:0;}
    template<class GrantTicket> bool developerTicketLifecycle(const GrantTicket& t)const noexcept{
        // Kind values are from the independently parsed trusted grant.
        // Dependent type avoids requiring the full developer header here.
        using Kind=decltype(t.kind);
        bool hasPublished=false;
        uint64_t previous=0;
        for(const auto& r:rows_)if(r.id.principal==t.principal){
            if(r.open||(r.published&&!r.retired))return false;
            if(r.published){if(!r.possession)return false;hasPublished=true;previous=r.possession->pawn;}
        }
        return t.kind==Kind::JoinNew?(!hasPublished&&!t.previousPawnGeneration):
            (t.kind==Kind::ReconnectExisting&&hasPublished&&previous==t.previousPawnGeneration);
    }
    bool canPublishDeveloper(const PeerConnection& id,const NativeObjects<Handle>& actual)const noexcept{
        const auto* r=row(id);
        return developer_&&r&&r->source==NativeConnectionSource::DeveloperGrant&&!r->published&&
            r->possession&&r->objects&&actual.valid()&&*r->objects==actual;
    }
    bool publishDeveloper(const PeerConnection& id,const NativeObjects<Handle>& actual)noexcept{
        if(!canPublishDeveloper(id,actual))return false;
        row(id)->published=true;return true;
    }
    // Called after the existing Membership::finish or equivalent verified
    // owner retirement boundary. Old callback cannot touch another row.
    bool confirmDeveloperRetired(const PeerConnection& id,const Handle& exactChannel)noexcept{
        if(!developer_)return false;
        for(auto& r:rows_)if(r.id==id&&r.connection==exactChannel){
            if(r.open||r.source!=NativeConnectionSource::DeveloperGrant||!r.published||r.retired)return false;
            r.retired=true;return true;
        }
        return false;
    }
#endif
    NativePeerRegistry(const NativePeerRegistry&)=delete;
    NativePeerRegistry& operator=(const NativePeerRegistry&)=delete;
    NativePeerRegistry(NativePeerRegistry&&)=delete;
    NativePeerRegistry& operator=(NativePeerRegistry&&)=delete;
    std::optional<PeerConnection> reserve(const VerifiedConnection<Handle>& proof){
#if defined(PWG_GP050_NATIVE_DEV_GATE)
        if(developer_)return {};
#endif
        if(proof.epoch!=epoch_||!proof.principal.valid()||!proof.connection.valid()||
           !proof.proofSequence||proof.proofSequence<=proofHigh_)return {};
        // Consume a fresh well-formed verified attempt even on policy denial.
        // Otherwise an old denied proof could become valid after logout.
        // The upstream provider still owns authenticity, expiry and revocation.
        proofHigh_=proof.proofSequence;
        return reserveRow(proof.principal,proof.connection,NativeConnectionSource::VerifiedProvider);
    }
    std::optional<NativeConnectionSource> source(const PeerConnection& id,const Handle& exactChannel)const noexcept{
        const auto* r=row(id);
        if(!r||r->connection!=exactChannel)return {};
        return r->source;
    }
    // A possession is attached only once, AFTER actual trusted observation.
    // Rejected mixed/old actor tuples do not consume identity or alter rows.
    std::optional<PeerPossession> attach(const PeerConnection& id,const NativeObjects<Handle>& actual){
        auto* r=row(id);
        if(!r||r->objects||!actual.valid()||actual.connection!=r->connection||
           seen(actual.controller)||seen(actual.playerState)||seen(actual.pawn)||
           high_>(std::numeric_limits<uint64_t>::max)()-3)return {};
        const PeerPossession p{id,high_+1,high_+2,high_+3};
        r->objects=actual;r->possession=p;high_=p.pawn;return p;
    }
    // Inspect only the exact current reservation, with the original native
    // channel identity. The bool is attachment state, NOT a liveness proof.
    std::optional<bool> attachment(const PeerConnection& id,const Handle& exactChannel)const noexcept{
        const auto* r=row(id);
        if(!r||r->connection!=exactChannel)return {};
        return bool(r->objects);
    }
    // Every action/ACK must obtain a fresh observation, not a cached token.
    std::optional<PeerPossession> observe(const PeerConnection& id,const NativeObjects<Handle>& actual)const{
        const auto* r=row(id);
        return r&&r->objects&&actual.valid()&&*r->objects==actual?r->possession:std::nullopt;
    }
    // Native Logout can arrive with a destroyed channel and pawn. The
    // exact previously bound controller is sufficient to locate its row;
    // only the trusted owner callback may call this, never an RPC argument.
    std::optional<PeerConnection> connectionForController(const Handle& controller)const{
        for(const auto& r:rows_)if(r.open&&r.objects&&r.objects->controller==controller)return r.id;
        return {};
    }
    bool closePossession(const PeerConnection& id,const Handle& exactController){
        auto* r=row(id);
        if(!r||!r->objects||r->objects->controller!=exactController)return false;
        r->open=false;return true;
    }
    // Logout may happen after destruction. Compare exact weak incarnation
    // identity (including serial), not dereferenced pointers; no live check.
    bool close(const PeerConnection& id,const Handle& exactConnection){
        auto* r=row(id);
        if(!r||r->connection!=exactConnection)return false;
        r->open=false;return true;
    }
};
}

#if defined(PWG_GP050_NATIVE_DEV_GATE)
#undef PWG_GP050_NATIVE_DEV_GATE
#endif
