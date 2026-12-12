// GP050 M3: one bounded authenticated J3 domain; no field/NP owner.
// Generation is independent from pawn generation and never chosen by packet.
// Existing owner RPC serials are monotonically fenced across subscription
// generations. Both endpoints rotate only on the exact existing resync RPC.
#pragma once
#include "WorldField/ActiveSetA.h"
#include <algorithm>
#include <array>
#include <optional>
#include "WorldField/J3TransportLimits.h"
#include <span>
#include <cstdint>
#include <limits>

namespace d32::terrain::j3::gp050join {class Completed;}
namespace d32::terrain::j3::gp050 {
using ActiveSet=pwg::field::a2::ActiveSet;
using Key=pwg::field::Key;
enum class SubscriptionAdmission:uint8_t {Stale,Rejected,Conflict,Current,Next};
struct TransferEnvelope {
    uint64_t tx=0;
    uint32_t total=0;
    uint16_t count=0;
    std::array<uint8_t,32> digest{};
    bool operator==(const TransferEnvelope&)const=default;
    bool valid()const noexcept{
        namespace L=pwg::j3transport;
        return tx&&tx<=uint64_t(std::numeric_limits<int64_t>::max())&&total&&
            total<=L::field(L::Profile::Scaled)&&count&&count==(total+L::Part-1)/L::Part&&
            std::any_of(digest.begin(),digest.end(),[](auto b){return b!=0;});
    }
};
class SubscriptionFence final {
    uint64_t generation_=0,first_=0,high_=0,installed_=0;
    bool live_=false,needSnapshot_=true,closed_=false;
    std::optional<TransferEnvelope> envelope_;
    std::array<Key,4> owners_{};
    std::array<Key,36> halo_{};
    uint16_t side_=0;
    uint8_t ownerCount_=0,haloCount_=0;
    size_t maxRuns_=0;
    static constexpr uint64_t Max=uint64_t(std::numeric_limits<int64_t>::max());
    static bool fullClosure(const ActiveSet& expected,std::span<const Key> owners,
                            std::span<const Key> halo)noexcept{
        return !expected.isLegacy()&&owners.size()<=4&&halo.size()<=36&&owners.size()==expected.owners().size()&&
               halo.size()==expected.resident().size()&&
               std::equal(owners.begin(),owners.end(),expected.owners().begin())&&
               std::equal(halo.begin(),halo.end(),expected.resident().begin());
    }
    bool matchesPinned(const ActiveSet& expected,std::span<const Key> owners,
                       std::span<const Key> halo)const noexcept{
        return !generation_||(side_==expected.side()&&maxRuns_==expected.maxRuns()&&
            owners.size()==ownerCount_&&halo.size()==haloCount_&&
            std::equal(owners.begin(),owners.end(),owners_.begin())&&
            std::equal(halo.begin(),halo.end(),halo_.begin()));
    }
    friend class d32::terrain::j3::gp050join::Completed;
    // A virgin ordinary peer already pinned M1 at construction. Only the
    // finished J2 proof can advance its cursors over the consumed catch-up
    // range. Never overwrite an existing live or retired subscription.
    bool adoptJ2(uint64_t generation,uint64_t first,uint64_t last,
                 const TransferEnvelope& e,const ActiveSet& expected)noexcept{
        if(closed_||!live_||generation_!=1||first_!=1||high_||installed_||
           !needSnapshot_||envelope_||!generation||generation>=Max||
           !first||last<=first||last>=Max||!e.valid()||
           !fullClosure(expected,expected.owners(),expected.resident())||
           !matchesPinned(expected,expected.owners(),expected.resident()))return false;
        generation_=generation;first_=first;high_=installed_=last;
        envelope_=e;needSnapshot_=false;return true;
    }
public:
    uint64_t generation()const noexcept{return generation_;}
    uint64_t highSerial()const noexcept{return high_;}
    uint64_t firstSerial()const noexcept{return first_;}
    bool live()const noexcept{return live_;}
    bool needsSnapshot()const noexcept{return needSnapshot_;}
    // Called with independently admitted complete M1 closure, not untrusted
    // payload owner lists. Counts are checked before reading any element.
    bool BeginSubscription(uint64_t generation,uint64_t firstSerial,
                           const ActiveSet& expected,std::span<const Key> owners,
                           std::span<const Key> fullHalo)noexcept{
        if(closed_||live_||generation_==Max||high_==Max||generation!=generation_+1||
           firstSerial!=high_+1||!fullClosure(expected,owners,fullHalo)||
           !matchesPinned(expected,owners,fullHalo))return false;
        if(!generation_){
            side_=expected.side();maxRuns_=expected.maxRuns();ownerCount_=uint8_t(owners.size());haloCount_=uint8_t(fullHalo.size());
            std::copy(owners.begin(),owners.end(),owners_.begin());std::copy(fullHalo.begin(),fullHalo.end(),halo_.begin());
        }
        generation_=generation;first_=firstSerial;installed_=0;envelope_.reset();
        live_=true;needSnapshot_=true;return true;
    }
    SubscriptionAdmission classify(uint64_t generation,uint64_t serial)const noexcept{
        using A=SubscriptionAdmission;
        if(!generation||!serial||serial>Max)return A::Rejected;
        if(generation<generation_)return A::Stale;
        if(generation>generation_)return A::Rejected;
        if(!live_||serial<first_||serial<high_)return A::Stale;
        if(serial==high_)return A::Current;
        if(high_<Max&&serial==high_+1&&(serial==first_||installed_==high_))return A::Next;
        return A::Rejected;
    }
    // Existing J3 transport never reuses serials on a live owner channel.
    // The generation need not be taken from packet bytes: old generation
    // occupies serials strictly below first_. A skipped serial is rejected.
    SubscriptionAdmission classifyWire(uint64_t serial)const noexcept{
        return classify(generation_,serial);
    }
    SubscriptionAdmission inspect(uint64_t generation,uint64_t serial,const TransferEnvelope& e)const noexcept{
        using A=SubscriptionAdmission;
        const auto a=classify(generation,serial);
        if(a==A::Stale||a==A::Rejected)return a;
        if(!e.valid())return A::Rejected;
        if(a==A::Current&&(!envelope_||*envelope_!=e))return A::Conflict;
        return a;
    }
    SubscriptionAdmission inspectWire(uint64_t serial,const TransferEnvelope& e)const noexcept{
        return inspect(generation_,serial,e);
    }
    bool observe(uint64_t generation,uint64_t serial,const TransferEnvelope& e)noexcept{
        const auto a=inspect(generation,serial,e);
        if(a==SubscriptionAdmission::Next){high_=serial;envelope_=e;return true;}
        return a==SubscriptionAdmission::Current;
    }
    bool observeWire(uint64_t serial,const TransferEnvelope& e)noexcept{return observe(generation_,serial,e);}
    // Only AFTER the existing J1/render installed proof (or exact installed
    // acknowledgement on host); NP alignment remains a separate gate.
    // Never mark installed from receive/assembly completion.
    bool installed(uint64_t generation,uint64_t serial,bool snapshot)noexcept{
        if(classify(generation,serial)!=SubscriptionAdmission::Current||!envelope_||
           (needSnapshot_&&!snapshot)||serial<=installed_)return false;
        installed_=serial;needSnapshot_=false;return true;
    }
    bool installedWire(uint64_t serial,bool snapshot)noexcept{
        return installed(generation_,serial,snapshot);
    }
    bool leave(uint64_t generation,uint64_t exactSerial)noexcept{
        if(!live_||generation!=generation_||exactSerial!=high_||exactSerial<first_)return false;
        live_=false;needSnapshot_=true;return true;
    }
    // All checks before changing state. Failed/cancelled offers leave existing
    // subscription and stage untouched. No new root, membership, or world.
    bool resubscribe(uint64_t generation,uint64_t exactSerial,
                     const ActiveSet& expected,std::span<const Key> owners,
                     std::span<const Key> fullHalo)noexcept{
        if(!live_||generation!=generation_||exactSerial!=high_||
           !exactSerial||generation_==Max||high_==Max||
           !fullClosure(expected,owners,fullHalo))return false;
        auto candidate=*this;
        if(!candidate.leave(generation,exactSerial)||
           !candidate.BeginSubscription(generation+1,exactSerial+1,expected,owners,fullHalo))return false;
        *this=candidate;return true;
    }
    bool resubscribeWire(uint64_t exactSerial,const ActiveSet& expected)noexcept{
        return resubscribe(generation_,exactSerial,expected,expected.owners(),expected.resident());
    }
    void close()noexcept{live_=false;closed_=true;needSnapshot_=true;envelope_.reset();}
};
} // namespace d32::terrain::j3::gp050
