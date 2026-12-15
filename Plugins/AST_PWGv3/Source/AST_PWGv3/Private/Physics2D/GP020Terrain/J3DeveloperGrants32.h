// GP050 A1. Server-local Developer authorization ledger only.
// No membership, solver, production verifier, RPC, or native reservation owner.
#pragma once
#include "J3GP050Negotiation32.h"
#include "J3PeerIdentity32.h"
#include <charconv>
#include <chrono>
#include <string_view>

namespace d32::terrain::j3::developer {
using Profile=gp050profile::Offer;
using Exact=pwg::gp050::ExactIdentity;
inline constexpr size_t MaxDeveloperGrants=64,MaxDeveloperGrantFileBytes=65536;
inline constexpr uint64_t DeveloperIssuer=0x4750353044455601ULL,MaxGrantLifetimeSeconds=3600;
enum class Source:uint8_t {Developer=1};
enum class Kind:uint8_t {JoinNew,ReconnectExisting};
enum class State:uint8_t {Pending,Bound,Consumed,Revoked};
enum class Life:uint8_t {Unknown,NeverAdmitted,Retired,Occupied};
struct Scope {
    Exact session;
    uint64_t domainEpoch=0;
    Profile profile{};
    bool operator==(const Scope&)const=default;
    bool valid()const noexcept {
        return session.valid()&&domainEpoch&&profile[0]=='G'&&profile[1]=='P'&&profile[2]=='5'&&profile[3]=='0'&&
            profile[4]==1&&profile[5]==0&&profile[6]==1&&profile[7]==0&&profile[8]==2&&profile[9]==0&&
            profile[10]==2&&profile[11]==0&&profile[12]==1&&!profile[13]&&!profile[14]&&!profile[15]&&
            (profile[16]==9||profile[16]==10)&&profile[17]==1;
    }
};
struct Spec {
    Exact id;
    uint64_t subject=0,grantGeneration=0,previousPawnGeneration=0,expiresUtc=0;
    Kind kind=Kind::JoinNew;
    bool revoked=false;
    bool operator==(const Spec&)const=default;
    bool valid()const noexcept {
        return id.valid()&&subject&&grantGeneration&&expiresUtc&&
            ((kind==Kind::JoinNew&&!previousPawnGeneration)||(kind==Kind::ReconnectExisting&&previousPawnGeneration));
    }
};
struct Document {Scope scope; std::array<Spec,MaxDeveloperGrants> grants{};size_t count=0;};
inline std::optional<Profile> parseProfile(std::string_view text)noexcept{
    Profile v{};
    if(text.size()!=v.size()*2)return {};
    auto nib=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    for(size_t i=0;i<v.size();++i){const int a=nib(text[2*i]),b=nib(text[2*i+1]);if(a<0||b<0)return {};v[i]=uint8_t(a*16+b);}
    return v;
}
struct TravelSelection {Exact grant;Profile profile;};
inline std::optional<TravelSelection> parseTravel(std::string_view options)noexcept{
    if(options.empty()||options.size()>4096)return {};
    auto equalFold=[](std::string_view a,std::string_view b){
        if(a.size()!=b.size())return false;
        for(size_t n=0;n<a.size();++n){
            auto lower=[](char c){return c>='A'&&c<='Z'?char(c-'A'+'a'):c;};
            if(lower(a[n])!=lower(b[n]))return false;
        }
        return true;
    };
    TravelSelection result{};bool grant=false,profile=false;
    for(;;){
        const auto end=options.find('?');const auto part=options.substr(0,end);
        const auto at=part.find('=');const auto key=part.substr(0,at);
        if(equalFold(key,"PWGv3GrantId")){
            if(grant||key!="PWGv3GrantId"||at==std::string_view::npos)return {};
            result.grant=Exact(part.substr(at+1));if(!result.grant.valid())return {};
            grant=true;
        }else if(equalFold(key,"PWGv3M1Profile")){
            if(profile||key!="PWGv3M1Profile"||at==std::string_view::npos)return {};
            const auto p=parseProfile(part.substr(at+1));if(!p)return {};
            result.profile=*p;profile=true;
        }
        if(end==std::string_view::npos)break;
        options.remove_prefix(end+1);
    }
    return grant&&profile?std::optional<TravelSelection>(result):std::nullopt;
}
// Intentionally small canonical JSON subset. Exact field order; no unknown or
// duplicate keys, no escaped strings, no floating-point numbers. u64 values
// are decimal strings (never JSON doubles). No generic untrusted JSON tree.
class Parser final {
    std::string_view s_;size_t pos_=0;
    void space()noexcept{while(pos_<s_.size()&&(s_[pos_]==' '||s_[pos_]=='\r'||s_[pos_]=='\n'||s_[pos_]=='\t'))++pos_;}
    bool token(std::string_view t)noexcept{space();if(s_.substr(pos_,t.size())!=t)return false;pos_+=t.size();return true;}
    std::optional<std::string_view> quoted()noexcept{
        if(!token("\""))return {};
        const auto start=pos_;
        while(pos_<s_.size()&&s_[pos_]!='"'){
            const auto c=static_cast<unsigned char>(s_[pos_]);
            if(c<32||c>=127||c=='\\')return {};
            ++pos_;
        }
        if(pos_==s_.size())return {};
        const auto result=s_.substr(start,pos_-start);++pos_;return result;
    }
    bool key(std::string_view k)noexcept {const auto q=quoted();return q&&*q==k&&token(":");}
    bool num(uint64_t& v)noexcept{
        const auto q=quoted();if(!q||q->empty()||(q->size()>1&&q->front()=='0'))return false;
        const auto r=std::from_chars(q->data(),q->data()+q->size(),v);
        return r.ec==std::errc{}&&r.ptr==q->data()+q->size();
    }
    bool exact(Exact& v)noexcept{const auto q=quoted();if(!q)return false;v=Exact(*q);return v.valid();}
    bool profile(Profile& v)noexcept{
        const auto q=quoted();if(!q)return false;
        const auto parsed=parseProfile(*q);if(!parsed)return false;v=*parsed;return true;
    }
    bool row(Spec& v)noexcept{
        if(!token("{")||!key("id")||!exact(v.id)||!token(",")||!key("subject")||!num(v.subject)||
           !token(",")||!key("generation")||!num(v.grantGeneration)||!token(",")||!key("previousPawnGeneration")||!num(v.previousPawnGeneration)||
           !token(",")||!key("expiresUtc")||!num(v.expiresUtc)||!token(",")||!key("kind"))return false;
        const auto kind=quoted();if(!kind)return false;
        if(*kind=="JoinNew")v.kind=Kind::JoinNew;else if(*kind=="ReconnectExisting")v.kind=Kind::ReconnectExisting;else return false;
        if(!token(",")||!key("revoked"))return false;
        if(token("true"))v.revoked=true;else if(token("false"))v.revoked=false;else return false;
        return token("}")&&v.valid();
    }
public:
    explicit Parser(std::string_view s):s_(s){}
    std::optional<Document> parse()noexcept {
        if(s_.empty()||s_.size()>MaxDeveloperGrantFileBytes)return {};
        Document d;
        if(!token("{")||!key("version")||!token("1")||!token(",")||!key("session")||!exact(d.scope.session)||
           !token(",")||!key("domainEpoch")||!num(d.scope.domainEpoch)||!token(",")||!key("profile")||!profile(d.scope.profile)||
           !token(",")||!key("grants")||!token("["))return {};
        if(!token("]"))for(;;){
            if(d.count==MaxDeveloperGrants||!row(d.grants[d.count]))return {};
            const auto& g=d.grants[d.count];
            if(d.count&&g.grantGeneration<=d.grants[d.count-1].grantGeneration)return {};
            for(size_t i=0;i<d.count;++i)if(g.id==d.grants[i].id)return {};
            ++d.count;
            if(token("]"))break;
            if(!token(","))return {};
        }
        if(!token("}")||!d.scope.valid())return {};
        space();if(pos_!=s_.size())return {};return d;
    }
};
// Actual membership/retirement must be observed independently by the sole
// existing owner. This read-only witness is not a reservation or proof.
struct Lifecycle {
    PeerPrincipal principal;
    Life state=Life::Unknown;
    uint64_t lastPawnGeneration=0;
    bool slotAvailable=false;
};
using Clock=std::chrono::steady_clock;
struct Time {uint64_t utc=0;Clock::time_point steady{};};
template<class Handle> struct Ticket {
    Source source=Source::Developer;
    Scope scope;
    Exact grantId;
    PeerPrincipal principal;
    uint64_t grantGeneration=0,previousPawnGeneration=0;
    Kind kind=Kind::JoinNew;
    Handle channel;
    bool operator==(const Ticket&)const=default;
};
enum class BindCode:uint8_t {Denied,Fresh,AlreadyBound};
template<class Handle> struct BindResult {BindCode code=BindCode::Denied;std::optional<Ticket<Handle>> ticket;};
template<class Handle> class GrantRegistry final {
    struct Row {
        Spec spec;
        State state=State::Pending;
        Clock::time_point deadline{};
        std::optional<Ticket<Handle>> bound;
    };
    const Scope scope_;
    const uint64_t hostSubject_;
    const bool enabled_;
    std::array<Row,MaxDeveloperGrants> rows_{};
    size_t count_=0;
    uint64_t utcHigh_=0;
    Clock::time_point steadyHigh_{};
    bool haveTime_=false,closed_=false;
    bool open()const noexcept{return enabled_&&!closed_&&scope_.valid()&&hostSubject_;}
    bool timeAllowed(Time now)const noexcept{
        return open()&&now.utc&&(!haveTime_||(now.utc>=utcHigh_&&now.steady>=steadyHigh_));
    }
    bool time(Time now)noexcept{
        if(!timeAllowed(now))return false;
        haveTime_=true;utcHigh_=now.utc;steadyHigh_=now.steady;return true;
    }
    // Shared native append-only checks; read-only operator preflight must
    // use the actual accepted server prefix, not a second empty ledger.
    bool documentAllowed(const Document& doc,Time now)const noexcept{
        if(doc.scope!=scope_||doc.count<count_)return false;
        for(size_t i=0;i<doc.count;++i){
            const auto& g=doc.grants[i];
            if(g.subject==hostSubject_)return false;
            if(i<count_){
                auto old=rows_[i].spec;
                if(old.revoked&&!g.revoked)return false;
                old.revoked=g.revoked;
                if(old!=g)return false;
            }else if(g.expiresUtc>now.utc&&g.expiresUtc-now.utc>MaxGrantLifetimeSeconds)return false;
        }
        return true;
    }
    static bool live(const Row& r,Time now)noexcept {
        return !r.spec.revoked&&now.utc<r.spec.expiresUtc&&now.steady<r.deadline;
    }
    Row* find(const Exact& id)noexcept {for(size_t i=0;i<count_;++i)if(rows_[i].spec.id==id)return &rows_[i];return nullptr;}
    const Row* exact(const Ticket<Handle>& t)const noexcept {
        if(t.source!=Source::Developer||t.scope!=scope_)return nullptr;
        for(size_t i=0;i<count_;++i)if(rows_[i].bound&&*rows_[i].bound==t)return &rows_[i];
        return nullptr;
    }
public:
    GrantRegistry(Scope trustedScope,uint64_t hostSubject,bool explicitlyEnabled):
        scope_(trustedScope),hostSubject_(hostSubject),enabled_(explicitlyEnabled){}
    GrantRegistry(const GrantRegistry&)=delete;
    GrantRegistry& operator=(const GrantRegistry&)=delete;
    size_t size()const noexcept{return count_;}
    const Scope& scope()const noexcept{return scope_;}
    std::optional<PeerPrincipal> hostPrincipal()const noexcept{
        return open()?std::optional<PeerPrincipal>(PeerPrincipal{DeveloperIssuer,hostSubject_}):std::nullopt;
    }
    // Read-only preflight of an operator's baseline or proposed document.
    // Absent registry is acceptable ONLY before any row was ever accepted.
    // Does not advance clocks, load rows, bind, issue or authenticate.
    bool operatorDocumentCompatible(std::optional<std::string_view> bytes,Time now)const noexcept{
        if(!timeAllowed(now))return false;
        if(!bytes)return count_==0;
        const auto doc=Parser(*bytes).parse();
        return doc&&documentAllowed(*doc,now);
    }
    // Atomic append-only import. Operator may flip revoked false->true,
    // never remove/change an existing record, reuse its ID, or reopen it.
    // Time is observed independently of the local file.
    bool load(std::string_view bytes,Time now)noexcept {
        if(!time(now))return false;
        const auto doc=Parser(bytes).parse();
        if(!doc||!documentAllowed(*doc,now))return false;
        for(size_t i=0;i<doc->count;++i){
            const auto& g=doc->grants[i];
            auto& r=rows_[i];
            if(i>=count_){
                r.spec=g;
                r.deadline=now.steady+std::chrono::seconds(g.expiresUtc>now.utc?g.expiresUtc-now.utc:0);
                if(g.revoked||!live(r,now))r.state=State::Revoked;
            }else{
                r.spec.revoked=g.revoked;
                if(g.revoked||(r.state!=State::Consumed&&!live(r,now)))r.state=State::Revoked;
            }
        }
        count_=doc->count;return true;
    }
    // A selector only chooses a preissued row; actual channel and lifecycle
    // are provided by the server, not from travel options. No grant issuance.
    BindResult<Handle> bind(const Exact& id,const Handle& actual,const Scope& current,
                            const Lifecycle& life,Time now)noexcept{
        if(!time(now)||current!=scope_||!id.valid()||!actual.valid())return {};
        auto* r=find(id);if(!r)return {};
        if(!live(*r,now)){if(r->state!=State::Consumed)r->state=State::Revoked;return {};}
        if(r->state==State::Bound){
            if(r->bound&&r->bound->channel==actual)return {BindCode::AlreadyBound,r->bound};
            return {};
        }
        if(r->state!=State::Pending)return {};
        const PeerPrincipal principal{DeveloperIssuer,r->spec.subject};
        if(life.principal!=principal||!life.slotAvailable||life.lastPawnGeneration!=r->spec.previousPawnGeneration||
           (r->spec.kind==Kind::JoinNew?life.state!=Life::NeverAdmitted:life.state!=Life::Retired))return {};
        for(size_t i=0;i<count_;++i)if(rows_[i].bound&&
            (rows_[i].bound->channel==actual||(rows_[i].state==State::Bound&&rows_[i].bound->principal==principal)))return {};
        r->bound=Ticket<Handle>{Source::Developer,scope_,id,principal,r->spec.grantGeneration,r->spec.previousPawnGeneration,r->spec.kind,actual};
        r->state=State::Bound;
        return {BindCode::Fresh,r->bound}; // ONLY Fresh may enter the single reservation callsite
    }
    bool pending(const Ticket<Handle>& t,const Handle& actual,Time now)noexcept {
        if(!time(now)||!actual.valid()||t.channel!=actual)return false;
        const auto* r=exact(t);return r&&r->state==State::Bound&&live(*r,now);
    }
    // After quarantined attachment, check at the existing activation barrier
    // too. Expiry/revocation before activation must never activate gameplay.
    bool admissionLive(const Ticket<Handle>& t,const Handle& actual,Time now)noexcept{
        if(!time(now)||!actual.valid()||t.channel!=actual)return false;
        const auto* r=exact(t);return r&&(r->state==State::Bound||r->state==State::Consumed)&&live(*r,now);
    }
    // Consume on actual accepted quarantined possession. NOT gameplay-ready.
    // Caller owns the existing membership reservation/attachment; never
    // creates a new one in this registry. It must cancel on false.
    bool consume(const Ticket<Handle>& t,const Handle& actual,Time now)noexcept {
        if(!pending(t,actual,now))return false;
        auto* r=find(t.grantId);r->state=State::Consumed;return true;
    }
    // Exact cancellation, even when the channel has already died. A delayed
    // callback for an old grant cannot affect a successor or another channel.
    bool revoke(const Ticket<Handle>& t,const Handle& exactChannel)noexcept{
        if(!open()||t.channel!=exactChannel||!exact(t))return false;
        auto* r=find(t.grantId);if(r->state!=State::Bound&&r->state!=State::Consumed)return false;
        r->state=State::Revoked;return true;
    }
    // Source of trusted lifecycle query is the owner, not the client or file.
    std::optional<PeerPrincipal> principalFor(const Exact& id)const noexcept {
        if(!open())return {};
        for(size_t i=0;i<count_;++i)if(rows_[i].spec.id==id)return PeerPrincipal{DeveloperIssuer,rows_[i].spec.subject};
        return {};
    }
    void close()noexcept{closed_=true;for(size_t i=0;i<count_;++i)if(rows_[i].state==State::Bound||rows_[i].state==State::Pending)rows_[i].state=State::Revoked;}
};
}
