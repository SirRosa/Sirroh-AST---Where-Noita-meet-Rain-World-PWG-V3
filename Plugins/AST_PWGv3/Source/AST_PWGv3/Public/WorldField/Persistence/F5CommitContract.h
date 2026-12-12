#pragma once
#include "Integration/GP020GP030J1.h"
#include "WorldField/GP050/RequestKey.h"
#include <variant>
namespace pwg::field::a2::f5 {
namespace J=pwg::j1;
using Digest=J::Digest;
// One canonical ledger representation, selected explicitly by the local
// journal identity. Fixed-capacity v2 receipt copies remain noexcept.
struct LedgerTotal {field::MaterialId id=0;uint64_t removed=0;bool operator==(const LedgerTotal&)const=default;};
struct Ledger {
    static constexpr size_t MaxMaterials=256;
    using Legacy=std::array<uint64_t,2>;
    struct Generalized {
        std::array<LedgerTotal,MaxMaterials> entries{};
        size_t count=0;
        bool operator==(const Generalized&)const=default;
    };
    std::variant<Legacy,Generalized> value{Legacy{}};
    Ledger()=default;
    Ledger(uint64_t a,uint64_t b):value(Legacy{a,b}){}
    static Ledger v2(){Ledger l;l.value=Generalized{};return l;}
    bool isV2()const noexcept{return std::holds_alternative<Generalized>(value);}
    const Generalized* generalized()const noexcept{return std::get_if<Generalized>(&value);}
    Generalized* generalized()noexcept{return std::get_if<Generalized>(&value);}
    // Historical witness parser only; v2 callers must use stable IDs.
    uint64_t& operator[](size_t n){return std::get<Legacy>(value).at(n);}
    const uint64_t& operator[](size_t n)const{return std::get<Legacy>(value).at(n);}
    bool operator==(const Ledger&)const=default;
};
struct RequestMetadata {
    gp050::RequestKey key;
    J::RequestKey request;
    std::array<uint8_t,52> payload{};
    uint64_t acceptedTick=0,cost=0;
    bool operator==(const RequestMetadata&)const=default;
};
struct Receipt { uint64_t tx=0;Digest record{},root{};Ledger ledger{};
    bool operator==(const Receipt&)const=default;
};
struct ReplayRecord { J::BoundLease bound; Receipt receipt; std::optional<RequestMetadata> metadata; };
// A-owned joint boundary invokes this only after native/render/field
// preparation and token sealing, immediately before the existing CAS.
// No caller may ACK while a gate is armed or recovery is incomplete.
class ICommitGate {
public:
    virtual ~ICommitGate()=default;
    virtual bool deferred()const noexcept{return false;}
    virtual bool productViewport()const noexcept{return false;}
    virtual uint64_t leadTicks()const noexcept{return 0;}
    virtual bool schedule(const J::BoundLease&){return false;}
    virtual bool pollIO()noexcept{return true;}
    virtual bool prepared(const J::BoundLease&)const noexcept{return false;}
    virtual bool publicationPending()const noexcept{return false;}
    virtual bool recoveredHead(const J::BoundLease&)const noexcept{return false;}
    // Independently observed exact published durable receipt; unsupported gates fail closed.
    virtual std::optional<Receipt> publishedReceipt(const J::BoundLease&)const noexcept{return std::nullopt;}
    virtual bool compactedReady(const J::BoundLease&,const Receipt&)const noexcept{return false;}
    virtual bool checkpointReady(const J::BoundLease&,const Receipt&)const noexcept{return false;}
    virtual bool checkpointScope(const gp050::ExactIdentity&,uint64_t,const gp050::ExactIdentity&,uint64_t,uint64_t,int64_t)const noexcept{return false;}
    virtual J::Code before(const J::CommitPermit&,const J::BoundLease&)noexcept=0;
    virtual bool published(const J::BoundLease&,const J::Root&)noexcept=0;
    // A successful durable write cannot be undone. After a later failure
    // the whole native epoch must be poisoned, not silently rolled back.
    virtual void abandoned()noexcept=0;
    virtual bool replaying()const noexcept=0;
    virtual bool readyForAdmission()const noexcept=0;
    virtual std::optional<ReplayRecord> nextReplay()const=0;
};
}
