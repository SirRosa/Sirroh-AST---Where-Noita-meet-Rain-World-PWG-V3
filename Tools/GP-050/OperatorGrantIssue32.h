// CP234 / D50-AUTH-DEV: operator issuance transaction, no runtime adapter.
// The only authority is the existing live server owner. Do NOT implement
// Authority with log parsing, operator-entered scope/lifecycle, or CLI flags.
#pragma once
#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include <limits>
#include <string>
#include <functional>

namespace pwg::gp050::operator_issue {
namespace G=d32::terrain::j3::developer;
namespace J=d32::terrain::j3;

struct Observation {
    G::Scope scope;
    G::Lifecycle lifecycle;
    G::Time now;
    // Opaque process/session and local operator-confirmation identities,
    // obtained from the authenticated native adapter, never from CLI data.
    uint64_t hostInstance=0, operatorConfirmation=0, ownerRevision=0;
};
using Bytes=std::optional<std::string>; // nullopt = verified absent file
struct Authority {
    virtual ~Authority()=default;
    // None unless actual local operator identity and explicit per-action
    // confirmation have been verified AND live host/slot/owner are exact.
    // The subject is selected by that owner, not inferred from a client.
    virtual std::optional<Observation> observe()=0;
    virtual std::optional<G::Exact> freshSelector()=0;
    // Must inspect the actual live accepted native ledger, without loading
    // or altering it. No default fallback to a temporary empty validator.
    virtual bool validateLedger(const Bytes& baseline,std::string_view proposed)=0;
};
enum class Status { Published, AuthorityUnavailable, InvalidState, InvalidLedger,
                    Stale, Conflict, StorageFailure };
struct Result {
    Status status=Status::AuthorityUnavailable;
    // Not for logging; only return to authorized local operator adapter.
    std::optional<G::Spec> localOnly;
};
struct Store {
    virtual ~Store()=default;
    // Held under one exclusive cooperating-writer lock for entire transaction.
    virtual bool acquire()=0;
    virtual void release() noexcept=0;
    virtual bool read(Bytes& out)=0;
    // Must atomically replace same-directory file; exact prior bytes/absence
    // must still match. No delete-and-recreate or overwrite fallback.
    virtual Status replaceExact(const Bytes& old,const std::string& next,
                                const std::function<bool()>& stillAuthorized)=0;
};
inline std::string exactText(const G::Exact& v) {
    return std::string(v.value.data(),v.bytes);
}
inline std::string profileText(const G::Profile& v){
    std::string s; s.reserve(v.size()*2);
    for(auto b:v){s+="0123456789abcdef"[b>>4];s+="0123456789abcdef"[b&15];}
    return s;
}
inline std::string serialize(const G::Document& doc){
    std::string s="{\"version\":1,\"session\":\""+exactText(doc.scope.session)+
        "\",\"domainEpoch\":\""+std::to_string(doc.scope.domainEpoch)+
        "\",\"profile\":\""+profileText(doc.scope.profile)+"\",\"grants\":[";
    for(size_t i=0;i<doc.count;++i){
        const auto& g=doc.grants[i];
        if(i)s+=',';
        s+="{\"id\":\""+exactText(g.id)+"\",\"subject\":\""+std::to_string(g.subject)+
            "\",\"generation\":\""+std::to_string(g.grantGeneration)+
            "\",\"previousPawnGeneration\":\""+std::to_string(g.previousPawnGeneration)+
            "\",\"expiresUtc\":\""+std::to_string(g.expiresUtc)+
            "\",\"kind\":\""+(g.kind==G::Kind::JoinNew?"JoinNew":"ReconnectExisting")+
            "\",\"revoked\":"+(g.revoked?"true":"false")+"}";
    }
    return s+"]}";
}
inline bool valid(const Observation& o,G::Kind kind) noexcept{
    const auto& l=o.lifecycle;
    if(!o.scope.valid()||o.scope.profile[16]!=9||!o.hostInstance||!o.operatorConfirmation||
       !o.ownerRevision||!o.now.utc||!l.slotAvailable||l.principal.issuer!=G::DeveloperIssuer||
       l.principal.subject<=1)return false;
    if(kind==G::Kind::JoinNew)return l.state==G::Life::NeverAdmitted&&!l.lastPawnGeneration;
    if(kind==G::Kind::ReconnectExisting)return l.state==G::Life::Retired&&l.lastPawnGeneration;
    return false;
}
inline bool same(const Observation& a,const Observation& b,G::Kind kind) noexcept{
    return valid(b,kind)&&a.scope==b.scope&&a.hostInstance==b.hostInstance&&
        a.operatorConfirmation==b.operatorConfirmation&&a.ownerRevision==b.ownerRevision&&
        a.lifecycle.principal==b.lifecycle.principal&&a.lifecycle.state==b.lifecycle.state&&
        a.lifecycle.lastPawnGeneration==b.lifecycle.lastPawnGeneration&&
        b.now.utc>=a.now.utc&&b.now.steady>=a.now.steady&&
        b.now.utc-a.now.utc<=5&&b.now.steady-a.now.steady<=std::chrono::seconds(5);
}
// The native registry is used here solely as a temporary validator of proposed
// bytes. No reservation/bind/consume, and no competing live owner is created.
struct ValidationHandle {
    bool valid()const noexcept{return false;}
    bool operator==(const ValidationHandle&)const=default;
};
inline Result issue(Authority& authority,Store& store,G::Kind kind){
    auto first=authority.observe();
    if(!first)return {Status::AuthorityUnavailable,{}};
    if(!valid(*first,kind))return {Status::InvalidState,{}};
    if(!store.acquire())return {Status::Conflict,{}};
    struct Guard{Store& s;~Guard(){s.release();}} guard{store};
    Bytes old;
    if(!store.read(old))return {Status::StorageFailure,{}};
    auto current=authority.observe();
    if(!current||!same(*first,*current,kind))return {Status::Stale,{}};
    G::Document doc;doc.scope=current->scope;
    G::GrantRegistry<ValidationHandle> validator(doc.scope,1,true);
    if(old){
        const auto p=G::Parser(*old).parse();
        if(!p||p->scope!=doc.scope||!validator.load(*old,current->now))
            return {Status::InvalidLedger,{}};
        doc=*p;
    }
    if(doc.count>=G::MaxDeveloperGrants)return {Status::InvalidLedger,{}};
    const uint64_t last=doc.count?doc.grants[doc.count-1].grantGeneration:0;
    if(last==(std::numeric_limits<uint64_t>::max)()||
       current->now.utc>(std::numeric_limits<uint64_t>::max)()-300)
        return {Status::InvalidLedger,{}};
    const auto subject=current->lifecycle.principal.subject;
    bool seen=false;
    for(size_t i=0;i<doc.count;++i){
        auto& g=doc.grants[i];
        if(g.subject!=subject)continue;
        seen=true;
        // Never allow a new grant for an already allocated subject. For a
        // genuinely retired principal, irreversibly revoke older selectors
        // for that subject in the same append transaction.
        if(kind==G::Kind::JoinNew)return {Status::InvalidState,{}};
        g.revoked=true;
    }
    if(kind==G::Kind::ReconnectExisting&&!seen)return {Status::InvalidLedger,{}};
    const auto id=authority.freshSelector();
    if(!id||!id->valid())return {Status::AuthorityUnavailable,{}};
    for(size_t i=0;i<doc.count;++i)if(doc.grants[i].id==*id)
        return {Status::InvalidLedger,{}};
    const G::Spec spec{*id,subject,last+1,current->lifecycle.lastPawnGeneration,
                      current->now.utc+300,kind,false};
    if(!spec.valid())return {Status::InvalidState,{}};
    doc.grants[doc.count++]=spec;
    const auto bytes=serialize(doc);
    if(!validator.load(bytes,current->now)||!authority.validateLedger(old,bytes))
        return {Status::InvalidLedger,{}};
    // Revalidate the authenticated operator, actual owner and lifecycle just
    // before publication. The live adapter must serialize this with its
    // native owner; external files/logs cannot supply this guarantee.
    auto final=authority.observe();
    if(!final||!same(*first,*final,kind)||!same(*current,*final,kind))return {Status::Stale,{}};
    const auto status=store.replaceExact(old,bytes,[&]{
        auto latest=authority.observe();
        return latest&&same(*first,*latest,kind)&&same(*final,*latest,kind)&&
            authority.validateLedger(old,bytes);
    });
    return status==Status::Published?Result{status,spec}:Result{status,{}};
}
}
