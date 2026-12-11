#pragma once
#include "WorldField/Persistence/F5CommitContract.h"
#include "WorldField/GP050/RequestKey.h"
#include <algorithm>
#include <array>
#include <limits>
#include <span>
#include <string_view>
#include <thread>

namespace pwg::gp050 {
namespace J = pwg::j1;
namespace F5 = pwg::field::a2::f5;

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

    // Read-only classification for the trusted current owner BEFORE dynamic
    // cooldown/LOS/tick/base checks. nullopt means only a genuinely fresh key.
    // No allocation, no sequence consumption, no new work on seen keys.
    std::optional<RequestAdmission> classifySeen(const RequestKey& key,const RequestScope& trusted,
                           std::span<const uint8_t> payload)const noexcept {
        if(!owner()||!validScope(trusted)||!key.sequence)return deny(RequestStatus::Reject);
        if(key.scope!=trusted){
            // Authenticated current principal asking about a retired epoch
            // gets Expired, never a new allocation. No other principal data.
            if(key.scope.principal==trusted.principal&&
               (key.scope.sessionEpoch!=sessionEpoch_||key.scope.domainEpoch!=domainEpoch_))
                return deny(RequestStatus::Expired);
            return deny(RequestStatus::Reject);
        }
        const Principal* p=nullptr;
        for(const auto& item:principals_)if(item&&item->scope.principal==trusted.principal){p=&*item;break;}
        if(!p||!p->active||p->scope!=trusted)return deny(RequestStatus::Expired);
        if(payload.empty()||payload.size()>MaxPayload)return deny(RequestStatus::Reject);
        for(const auto& e:outcomes_)if(e&&e->key==key){
            if(e->bytes!=payload.size()||!std::equal(payload.begin(),payload.end(),e->payload.begin()))
                return deny(RequestStatus::Conflict);
            return RequestAdmission{e->outcome,false};
        }
        if(key.sequence<=p->highwater)return deny(RequestStatus::Expired);
        return {};
    }
    template<class Intent,class GameplayKey>
    std::optional<RequestAdmission> classifySeenValidated(const Intent& i,const GameplayKey& trusted)const noexcept {
        if(i.world!=world_||i.fieldEpoch!=fieldEpoch_)return deny(RequestStatus::Reject);
        const auto payload=canonicalPayload(i);
        return classifySeen(keyOf(i.key),scopeOf(trusted),payload);
    }
    // Fresh requests must pass D1 before this call.
    RequestAdmission admit(const RequestKey& key,const RequestScope& trusted,
                           std::span<const uint8_t> payload,uint64_t acceptedTick)noexcept {
        if(auto seen=classifySeen(key,trusted,payload))return *seen;
        auto* p=principal(trusted.principal);
        if(!p)return deny(RequestStatus::Reject);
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
    // Exact metadata derived from the already admitted immutable payload,
    // never from a retransmitted packet or a newly supplied cost.
    std::optional<F5::RequestMetadata> durableMetadata(const RequestKey& key,J::RequestKey id)noexcept{
        auto* e=pending(key,id);
        if(!e||!e->commitInFlight||e->bytes!=52||!e->outcome.acceptedTick)return {};
        F5::RequestMetadata result;result.key=key;result.request=id;result.acceptedTick=e->outcome.acceptedTick;
        std::copy_n(e->payload.begin(),52,result.payload.begin());
        for(size_t n=0;n<4;++n)result.cost|=uint64_t(result.payload[48+n])<<(8*n);
        return result;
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
        if(receipt->ledger.isV2()){
            if constexpr(requires{gate.publishedMetadata(active);}){
                const auto expected=durableMetadata(key,id);
                const auto actual=gate.publishedMetadata(active);
                if(!expected||!actual||*actual!=*expected||cost!=expected->cost)return false;
            }else return false;
        }
        e->outcome.status=RequestStatus::Success;
        e->outcome.activation=retained.committed;e->outcome.receipt=receipt;e->outcome.cost=cost;
        e->commitInFlight=false;
        return true;
    }
};
}
