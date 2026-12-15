// One-shot confirmation binding. The production adapter is the sole source
// of OS consent; this portable policy does not authenticate anyone itself.
#pragma once
#include "OperatorGrantIssue32.h"

namespace pwg::gp050::operator_issue {
struct Request {
    G::Scope scope;
    G::Lifecycle lifecycle;
    uint64_t hostInstance=0,nativeRevision=0,fieldRevision=0,confirmation=0;
    G::Kind kind=G::Kind::JoinNew;
    bool initial=false;
    G::Clock::time_point deadline{};
};
inline bool sameRequest(const Request& a,const Request& b) noexcept {
    return a.scope==b.scope&&a.lifecycle.principal==b.lifecycle.principal&&
        a.lifecycle.state==b.lifecycle.state&&
        a.lifecycle.lastPawnGeneration==b.lifecycle.lastPawnGeneration&&
        a.lifecycle.slotAvailable&&b.lifecycle.slotAvailable&&a.hostInstance&&
        a.hostInstance==b.hostInstance&&a.nativeRevision&&a.nativeRevision==b.nativeRevision&&
        a.fieldRevision==b.fieldRevision&&a.confirmation&&a.confirmation==b.confirmation&&
        a.kind==b.kind&&a.initial==b.initial&&a.deadline==b.deadline;
}
class OneShot final {
    enum class State { Idle, Awaiting, Confirmed, Consumed };
    State state_=State::Idle;
    Request pinned_{};
public:
    bool begin(const Request& r,G::Clock::time_point now) noexcept {
        if(state_!=State::Idle||!r.scope.valid()||!r.hostInstance||!r.nativeRevision||
           !r.confirmation||!r.lifecycle.slotAvailable||r.deadline<=now)return false;
        pinned_=r;state_=State::Awaiting;return true;
    }
    bool confirm(bool osVerified,bool sameOperator,const Request& actual,G::Clock::time_point now) noexcept {
        if(state_!=State::Awaiting)return false;
        state_=State::Consumed; // even denial or stale result consumes this challenge
        if(!osVerified||!sameOperator||now>=pinned_.deadline||!sameRequest(pinned_,actual))return false;
        state_=State::Confirmed;return true;
    }
    bool usable(bool sameOperator,const Request& actual,G::Clock::time_point now)const noexcept {
        return state_==State::Confirmed&&sameOperator&&now<pinned_.deadline&&sameRequest(pinned_,actual);
    }
    void consume() noexcept {state_=State::Consumed;}
};
}
