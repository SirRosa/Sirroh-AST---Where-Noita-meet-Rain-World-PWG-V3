#pragma once
#include "Integration/GP020GP030J1.h"
namespace pwg::field::a2::f5 {
namespace J=pwg::j1;
using Digest=J::Digest;
using Ledger=std::array<uint64_t,2>;
struct Receipt { uint64_t tx=0;Digest record{},root{};Ledger ledger{};
    bool operator==(const Receipt&)const=default;
};
struct ReplayRecord { J::BoundLease bound; Receipt receipt; };
// A-owned joint boundary invokes this only after native/render/field
// preparation and token sealing, immediately before the existing CAS.
// No caller may ACK while a gate is armed or recovery is incomplete.
class ICommitGate {
public:
    virtual ~ICommitGate()=default;
    virtual bool deferred()const noexcept{return false;}
    virtual uint64_t leadTicks()const noexcept{return 0;}
    virtual bool schedule(const J::BoundLease&){return false;}
    virtual bool pollIO()noexcept{return true;}
    virtual bool prepared(const J::BoundLease&)const noexcept{return false;}
    virtual bool publicationPending()const noexcept{return false;}
    virtual bool recoveredHead(const J::BoundLease&)const noexcept{return false;}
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
