#pragma once
#include "WorldField/Persistence/F5CommitContract.h"
#include <algorithm>
#include <array>
#include <limits>
#include <span>
#include <string_view>
#include <thread>

namespace pwg::gp050 {
namespace J = pwg::j1;
namespace F5 = pwg::field::a2::f5;

// Trusted server lifecycle binds scopes, not RPCs. Session/domain are distinct;
// pawn generation changes within a connection must also retire the old scope.
struct ExactIdentity {
    static constexpr size_t MaxBytes=80;
    std::array<char,MaxBytes> value{};
    uint8_t bytes=0;
    ExactIdentity()=default;
    ExactIdentity(std::string_view input)noexcept {
        if(input.empty()||input.size()>MaxBytes)return;
        for(char c:input)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
                           (c>='0'&&c<='9')||c=='-'||c=='_'))return;
        std::copy(input.begin(),input.end(),value.begin());
        bytes=static_cast<uint8_t>(input.size());
    }
    ExactIdentity(const char* input)noexcept:ExactIdentity(std::string_view(input)){}
    bool valid()const noexcept {
        if(!bytes||bytes>MaxBytes)return false;
        for(size_t n=0;n<bytes;++n){
            char c=value[n];
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
                 (c>='0'&&c<='9')||c=='-'||c=='_'))return false;
        }
        for(size_t n=bytes;n<MaxBytes;++n)if(value[n])return false;
        return true;
    }
    bool operator==(const ExactIdentity&)const=default;
};
struct RequestScope {
    uint64_t principal=0;
    ExactIdentity connectionIncarnation;
    uint64_t pawnGeneration=0;
    ExactIdentity sessionEpoch;
    uint64_t domainEpoch=0;
    bool operator==(const RequestScope&) const = default;
};
struct RequestKey {
    RequestScope scope;
    uint64_t sequence=0;
    bool operator==(const RequestKey&) const = default;
};
// Conversion deliberately preserves exact D1 strings, not a hash or truncated
// GUID. Template depends on MAIN's GP050ToolIntake.h value shape without
// creating another copy of that shared declaration on this lane.
template<class GameplayKey>
RequestScope scopeOf(const GameplayKey& k)noexcept {
    return {k.principal,ExactIdentity(std::string_view(k.connectionIncarnation)),k.pawnGeneration,
            ExactIdentity(std::string_view(k.sessionEpoch)),k.domainEpoch};
}
template<class GameplayKey>
RequestKey keyOf(const GameplayKey& k)noexcept {return {scopeOf(k),k.sequence};}

// Exact little-endian payload for D1 v1. Signed chunk coordinates have their
// specified uint64 modulo representation. No padding, floats, locale, hashes,
// current base revision or server processing tick in duplicate comparison.
template<class Intent>
std::array<uint8_t,52> canonicalPayload(const Intent& i)noexcept {
    std::array<uint8_t,52> result{};size_t at=0;
    auto put=[&](uint64_t v,size_t bytes){
        for(size_t n=0;n<bytes;++n){result[at++]=uint8_t(v&255);v>>=8;}
    };
    put(uint64_t(i.target.cell.chunk.x),8);put(uint64_t(i.target.cell.chunk.z),8);
    put(i.target.cell.x,2);put(i.target.cell.z,2);
    put(i.target.offsetXmm,2);put(i.target.offsetZmm,2);
    put(i.tool.id,4);put(i.tool.revision,4);put(i.tool.rangeMm,4);put(i.tool.radiusMm,4);
    put(i.tool.cooldownTicks,4);put(i.tool.maxCells,4);put(i.tool.cost,4);
    return result;
}
enum class RequestStatus { Pending, Success, NoChange, Reject, Expired, Conflict, Backpressure };
struct RequestOutcome {
    RequestStatus status=RequestStatus::Reject;
    J::RequestKey j1;
    uint64_t acceptedTick=0, cost=0;
    std::optional<J::ActivationId> activation;
    std::optional<F5::Receipt> receipt;
    bool operator==(const RequestOutcome&) const = default;
};
struct RequestAdmission {
    RequestOutcome outcome;
    // Exactly one admission may dispatch a request. Pending is never Success.
    bool execute=false;
};

// Maps gameplay identity onto the existing J1/F5 writer. Not a field, WAL,
// cost owner, or second transaction ledger. One instance per server domain.
// Fixed ceilings are configurable downward by the integration instantiation.
// Principal highwaters are never evicted within an epoch; fail closed at cap.
template<size_t MaxPrincipals=64, size_t MaxOutcomes=J::RetainedOutcomes, size_t MaxPayload=512>
class RequestIdentity final {
    static_assert(MaxPrincipals>0 && MaxOutcomes>0 && MaxOutcomes<=J::RetainedOutcomes && MaxPayload>0);
    struct Principal {
        RequestScope scope;
        uint64_t highwater=0;
        bool active=true;
    };
    struct Entry {
        RequestKey key;
        std::array<uint8_t,MaxPayload> payload{};
        size_t bytes=0;
        RequestOutcome outcome;
        // Set before starting a durable operation; no speculative terminal
        // reject while durable is possible. Only definitive pre-durable abort
        // or matching J1/F5 publication can resolve it.
        bool commitInFlight=false;
    };
    const uint64_t world_,fieldEpoch_,domainEpoch_;
    const ExactIdentity sessionEpoch_;
    uint64_t highwater_;
    const std::thread::id thread_=std::this_thread::get_id();
    std::array<std::optional<Principal>,MaxPrincipals> principals_{};
    std::array<std::optional<Entry>,MaxOutcomes> outcomes_{};

    bool owner()const noexcept { return std::this_thread::get_id()==thread_; }
    bool validScope(const RequestScope& s)const noexcept {
        return world_&&fieldEpoch_&&sessionEpoch_.valid()&&domainEpoch_&&
            s.principal&&s.connectionIncarnation.valid()&&s.pawnGeneration&&
            s.sessionEpoch==sessionEpoch_&&s.domainEpoch==domainEpoch_;
    }
    Principal* principal(uint64_t id)noexcept {
        for(auto& p:principals_)if(p&&p->scope.principal==id)return &*p;
        return nullptr;
    }
    Entry* entry(const RequestKey& key)noexcept {
        for(auto& e:outcomes_)if(e&&e->key==key)return &*e;
        return nullptr;
    }
    Entry* pending(const RequestKey& key,J::RequestKey id)noexcept {
        if(!owner())return nullptr;
        auto* e=entry(key);
        return e&&e->outcome.j1==id&&e->outcome.status==RequestStatus::Pending?e:nullptr;
    }
    bool hasPending(const RequestScope& s)const noexcept {
        for(const auto& e:outcomes_)
            if(e&&e->key.scope==s&&e->outcome.status==RequestStatus::Pending)return true;
        return false;
    }
    static RequestAdmission deny(RequestStatus s)noexcept {
        RequestAdmission a;a.outcome.status=s;return a;
    }
    static bool newer(const RequestScope& a,const RequestScope& b)noexcept {
        // Existing J3 PeerBinding generationHigh_ is monotonic. Connection
        // IDs are opaque and MUST NOT be ordered lexicographically.
        return a.pawnGeneration>b.pawnGeneration;
    }
public:
    // Seed from verified F5 Recovery.highestRequest (or zero for a fresh domain).
    // MAIN must share this allocation path with any other J1 mutation producer.
    RequestIdentity(uint64_t world,uint64_t fieldEpoch,ExactIdentity sessionEpoch,uint64_t domainEpoch,
                    uint64_t recoveredHighestRequest=0)noexcept:
        world_(world),fieldEpoch_(fieldEpoch),domainEpoch_(domainEpoch),sessionEpoch_(sessionEpoch),
        highwater_(recoveredHighestRequest){}
    RequestIdentity(const RequestIdentity&)=delete;
    RequestIdentity& operator=(const RequestIdentity&)=delete;

    // Server-only membership operation. Restored sequence highwater is accepted
    // only for a newly bound scope; repeated binding must never reset a watermark.
    bool bind(const RequestScope& s,uint64_t recoveredSequence=0)noexcept {
        if(!owner()||!validScope(s))return false;
        if(auto* p=principal(s.principal)){
            if(p->scope==s)return p->active&&recoveredSequence<=p->highwater;
            if(!newer(s,p->scope)||hasPending(p->scope))return false;
            *p=Principal{s,recoveredSequence,true};return true;
        }
        for(auto& p:principals_)if(!p){p=Principal{s,recoveredSequence,true};return true;}
        return false;
    }
    bool retire(const RequestScope& s)noexcept {
        if(!owner()||!validScope(s))return false;
        auto* p=principal(s.principal);
        if(!p||!p->active||p->scope!=s||hasPending(s))return false;
        p->active=false;return true; // preserve tombstone/highwater
    }
    std::optional<uint64_t> sequenceHighwater(const RequestScope& s)noexcept {
        if(!owner())return {};
        auto* p=principal(s.principal);
        if(!p||p->scope!=s)return {};
        return p->highwater;
    }
    std::optional<uint64_t> requestHighwater()const noexcept {
        return owner()?std::optional<uint64_t>(highwater_):std::nullopt;
    }

    // 'trusted' is independently resolved by D1 from the live server channel,
    // never reconstructed from the request. Payload is a canonical, immutable
    // byte representation of validated tool/target parameters, NOT raster output.
    RequestAdmission admit(const RequestKey& key,const RequestScope& trusted,
                           std::span<const uint8_t> payload,uint64_t acceptedTick)noexcept {
        if(!owner()||!validScope(trusted)||!key.sequence||key.scope!=trusted)
            return deny(RequestStatus::Reject);
        auto* p=principal(trusted.principal);
        if(!p||!p->active||p->scope!=trusted)return deny(RequestStatus::Expired);
        if(payload.empty()||payload.size()>MaxPayload)return deny(RequestStatus::Reject);
        if(auto* e=entry(key)){
            if(e->bytes!=payload.size()||!std::equal(payload.begin(),payload.end(),e->payload.begin()))
                return deny(RequestStatus::Conflict);
            return {e->outcome,false};
        }
        if(key.sequence<=p->highwater)return deny(RequestStatus::Expired);
        if(highwater_==std::numeric_limits<uint64_t>::max())return deny(RequestStatus::Backpressure);
        // Prefer an empty slot; otherwise evict only the oldest terminal result.
        // Never evict a pending/durable-in-flight request.
        std::optional<Entry>* slot=nullptr;
        for(auto& e:outcomes_){
            if(!e){slot=&e;break;}
            if(e->outcome.status!=RequestStatus::Pending&&
                (!slot||e->outcome.j1.id<(*slot)->outcome.j1.id))slot=&e;
        }
        if(!slot)return deny(RequestStatus::Backpressure);
        Entry e;
        e.key=key;e.bytes=payload.size();
        std::copy(payload.begin(),payload.end(),e.payload.begin());
        e.outcome.status=RequestStatus::Pending;
        e.outcome.j1={world_,fieldEpoch_,domainEpoch_,highwater_+1};
        e.outcome.acceptedTick=acceptedTick;
        *slot=std::move(e);++highwater_;p->highwater=key.sequence;
        return {(*slot)->outcome,true};
    }
    template<class Intent,class GameplayKey>
    RequestAdmission admitValidated(const Intent& i,const GameplayKey& trusted)noexcept {
        if(i.world!=world_||i.fieldEpoch!=fieldEpoch_)return deny(RequestStatus::Reject);
        const auto payload=canonicalPayload(i);
        return admit(keyOf(i.key),scopeOf(trusted),payload,i.acceptedTick);
    }
    bool noChange(const RequestKey& key,J::RequestKey id)noexcept {
        auto* e=pending(key,id);
        if(!e||e->commitInFlight)return false;
        e->outcome.status=RequestStatus::NoChange;return true;
    }
    bool reject(const RequestKey& key,J::RequestKey id)noexcept {
        auto* e=pending(key,id);
        if(!e||e->commitInFlight)return false;
        e->outcome.status=RequestStatus::Reject;return true;
    }
    bool beginDurable(const RequestKey& key,J::RequestKey id)noexcept {
        auto* e=pending(key,id);
        if(!e||e->commitInFlight)return false;
        e->commitInFlight=true;return true;
    }
    // Call ONLY after the existing F5 owner has proven the attempt did not
    // reach durable commit (not on timeout or lost ACK).
    bool confirmPreDurableAbort(const RequestKey& key,J::RequestKey id)noexcept {
        auto* e=pending(key,id);
        if(!e||!e->commitInFlight)return false;
        e->outcome.status=RequestStatus::Reject;e->commitInFlight=false;return true;
    }
    // Gate must be the authoritative F5 AsyncCommitGate; it exposes a receipt
    // only for its published, admitted exact bound lease. J1 retained outcome
    // is the existing canonical commit evidence, not an independently created Tx.
    template<class Gate>
    bool publish(const RequestKey& key,J::RequestKey id,const J::Outcome& retained,
                 const J::BoundLease& active,const Gate& gate,uint64_t cost)noexcept {
        auto* e=pending(key,id);
        if(!e||!e->commitInFlight||retained.code!=J::Code::DuplicateCommitted||
            !retained.committed||!active||!active->finalRoot||
            *retained.committed!=active->id||active->id.content.request!=id||
            active->id.content.nextTx!=active->finalRoot->transaction())return false;
        const auto receipt=gate.publishedReceipt(active);
        if(!receipt||receipt->tx!=active->id.content.nextTx||!receipt->tx)return false;
        e->outcome.status=RequestStatus::Success;
        e->outcome.activation=retained.committed;e->outcome.receipt=receipt;e->outcome.cost=cost;
        e->commitInFlight=false;
        return true;
    }
};
}
