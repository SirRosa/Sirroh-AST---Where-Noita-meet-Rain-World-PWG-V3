// DEC-050-037 focused delta only; no real consent prompt or live data.
#define PWG_GP050_PORTABLE_TEST 1
#include "Physics2D/GP020Terrain/Operator/OperatorRequestBinding32.h"
#include "Physics2D/GP020Terrain/Operator/OperatorLocalConsentWin32.h"
#include "Physics2D/GP020Terrain/J3NativeRegistry32.h"
#include <iostream>
#include <cstdlib>

namespace O=pwg::gp050::operator_issue;
namespace G=O::G;
namespace J=O::J;
struct H{uint64_t id=0;bool valid()const noexcept{return id!=0;}bool operator==(const H&)const=default;};
static unsigned n=0;
#define CHECK(x) do{++n;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<"\n";std::exit(1);}}while(false)
struct Store final:O::Store{
    O::Bytes data;unsigned writes=0,locks=0;bool held=false;
    bool acquire() override{++locks;if(held)return false;held=true;return true;}
    void release() noexcept override{held=false;}
    bool read(O::Bytes& b) override{if(!held)return false;b=data;return true;}
    O::Status replaceExact(const O::Bytes& old,const std::string& next,
        const std::function<bool()>& approved) override{
        if(!held||old!=data)return O::Status::Conflict;
        if(!approved())return O::Status::Stale;
        data=next;++writes;return O::Status::Published;
    }
};
struct FixtureAuthority final:O::Authority{
    O::OneShot& gate;O::Request actual;
    G::GrantRegistry<H>& accepted;
    bool account=true;unsigned observations=0,denyAt=0;
    G::Time now;
    FixtureAuthority(O::OneShot& g,O::Request r,G::GrantRegistry<H>& a,G::Time t):
        gate(g),actual(r),accepted(a),now(t){}
    std::optional<O::Observation> observe() override{
        if(++observations==denyAt)account=false;
        if(!gate.usable(account,actual,now.steady))return {};
        return O::Observation{actual.scope,actual.lifecycle,now,actual.hostInstance,
            actual.confirmation,actual.nativeRevision};
    }
    std::optional<G::Exact> freshSelector() override{return G::Exact("inert-authority-delta");}
    bool validateLedger(const O::Bytes& b,std::string_view next) override{
        if(!observe())return false;
        return accepted.operatorDocumentCompatible(b?std::optional<std::string_view>(*b):std::nullopt,now)&&
            accepted.operatorDocumentCompatible(next,now);
    }
};
int main(){
    const G::Profile profile{'G','P','5','0',1,0,1,0,2,0,2,0,1,0,0,0,9,1};
    const G::Scope scope{G::Exact("inert-operator-binding"),1,profile};
    const G::Time time{1000,G::Clock::time_point(std::chrono::seconds(100))};
    J::NativePeerRegistry<H> native(1,64,J::DeveloperNativePolicy{});
    G::GrantRegistry<H> accepted(scope,1,true);
    CHECK(!native.operatorPrincipal(false));
    const auto host=native.reserveDeveloperHost(accepted,{1});
    CHECK(host&&native.attach(*host,{{1},{2},{3},{4}}));
    const auto subject=native.operatorPrincipal(false);
    CHECK(subject&&subject->subject==2);
    CHECK(!native.operatorPrincipal(true));
    O::Request r{scope,native.developerLifecycle<G::Lifecycle>(*subject,true),123,
        native.operatorRevision(),0,456,G::Kind::JoinNew,true,time.steady+std::chrono::seconds(60)};
    CHECK(r.nativeRevision>0);
    {
        O::LocalConsent unstarted;
        CHECK(!unstarted.begin(L"")); // invalid input, no OS prompt
        CHECK(unstarted.poll()==O::ConsentResult::Denied);
        CHECK(!unstarted.bindingCurrent()&&!unstarted.hostInstance());
        CHECK(!unstarted.showLocalReceipt(L"inert"));
    }
    {
        O::OneShot gate;Store s;FixtureAuthority a(gate,r,accepted,time);
        CHECK(O::issue(a,s,r.kind).status==O::Status::AuthorityUnavailable&&s.locks==0);
        CHECK(gate.begin(r,time.steady));
        CHECK(!gate.begin(r,time.steady));
        CHECK(!gate.confirm(false,true,r,time.steady));
        CHECK(!gate.confirm(true,true,r,time.steady));
        CHECK(O::issue(a,s,r.kind).status==O::Status::AuthorityUnavailable&&s.locks==0);
    }
    for(unsigned mode=0;mode<10;++mode){
        O::OneShot gate;CHECK(gate.begin(r,time.steady));
        auto changed=r;bool account=true;auto now=time.steady;
        switch(mode){
        case 0:account=false;break;
        case 1:++changed.hostInstance;break;
        case 2:++changed.nativeRevision;break;
        case 3:++changed.fieldRevision;break;
        case 4:++changed.scope.domainEpoch;break;
        case 5:++changed.confirmation;break;
        case 6:changed.lifecycle.state=G::Life::Occupied;break;
        case 7:changed.lifecycle.slotAvailable=false;break;
        case 8:changed.kind=G::Kind::ReconnectExisting;break;
        case 9:now=r.deadline;break;
        }
        CHECK(!gate.confirm(true,account,changed,now));
        CHECK(!gate.usable(true,r,time.steady));
    }
    {
        O::OneShot gate;CHECK(gate.begin(r,time.steady)&&gate.confirm(true,true,r,time.steady));
        CHECK(!gate.confirm(true,true,r,time.steady));
        FixtureAuthority a(gate,r,accepted,time);Store s;
        a.denyAt=4; // late OS/account loss, before publication
        CHECK(O::issue(a,s,r.kind).status!=O::Status::Published&&s.writes==0&&!s.data);
        gate.consume();CHECK(!gate.usable(true,r,time.steady));
    }
    {
        O::OneShot gate;CHECK(gate.begin(r,time.steady)&&gate.confirm(true,true,r,time.steady));
        FixtureAuthority a(gate,r,accepted,time);Store s;
        const auto issued=O::issue(a,s,r.kind);
        gate.consume();CHECK(issued.status==O::Status::Published&&issued.localOnly&&s.writes==1);
        CHECK(s.data&&accepted.load(*s.data,time));
        CHECK(O::issue(a,s,r.kind).status==O::Status::AuthorityUnavailable&&s.writes==1);
        const auto bind=accepted.bind(issued.localOnly->id,H{5},scope,
            native.developerLifecycle<G::Lifecycle>(*subject,true),time);
        CHECK(bind.ticket);
        const auto peer=native.reserveDeveloper(accepted,*bind.ticket,H{5},time);
        CHECK(peer&&!native.operatorPrincipal(false)&&!native.operatorPrincipal(true));
        const J::NativeObjects<H> objects{{5},{6},{7},{8}};
        const auto pos=native.attach(*peer,objects);
        CHECK(pos&&accepted.consume(*bind.ticket,H{5},time)&&native.publishDeveloper(*peer,objects));
        CHECK(native.close(*peer,H{5}));
        CHECK(!native.operatorPrincipal(true));
        CHECK(native.confirmDeveloperRetired(*peer,H{5}));
        const auto retired=native.operatorPrincipal(true),next=native.operatorPrincipal(false);
        CHECK(retired&&*retired==*subject&&next&&next->subject==3);
        CHECK(native.operatorRevision()!=r.nativeRevision);
        O::Request rr{scope,native.developerLifecycle<G::Lifecycle>(*retired,true),123,
            native.operatorRevision(),2,457,G::Kind::ReconnectExisting,false,r.deadline};
        O::OneShot reconnectGate;
        CHECK(reconnectGate.begin(rr,time.steady)&&reconnectGate.confirm(true,true,rr,time.steady));
        FixtureAuthority reauth(reconnectGate,rr,accepted,time);
        // Distinct inert selector, use the same transaction with current
        // retirement and field revision pinned.
        struct ReconnectAuthority final:O::Authority{
            FixtureAuthority& a;
            explicit ReconnectAuthority(FixtureAuthority& x):a(x){}
            std::optional<O::Observation> observe() override{return a.observe();}
            std::optional<G::Exact> freshSelector() override{return G::Exact("inert-reconnect-delta");}
            bool validateLedger(const O::Bytes& b,std::string_view p)override{return a.validateLedger(b,p);}
        } wrapper(reauth);
        const auto reconnect=O::issue(wrapper,s,rr.kind);
        reconnectGate.consume();
        CHECK(reconnect.status==O::Status::Published&&reconnect.localOnly&&s.writes==2);
        CHECK(reconnect.localOnly->subject==subject->subject&&reconnect.localOnly->previousPawnGeneration==pos->pawn);
        CHECK(O::issue(wrapper,s,rr.kind).status==O::Status::AuthorityUnavailable&&s.writes==2);
    }
    {
        J::NativePeerRegistry<H> full(1,1,J::DeveloperNativePolicy{});
        G::GrantRegistry<H> ledger(scope,1,true);
        const auto hostOnly=full.reserveDeveloperHost(ledger,{21});
        CHECK(hostOnly&&full.attach(*hostOnly,{{21},{22},{23},{24}}));
        CHECK(!full.operatorPrincipal(false)&&!full.operatorPrincipal(true));
    }
    std::cout<<"CP234_AUTHORITY_DELTA "<<n<<"/"<<n<<" PASS\n";
}
