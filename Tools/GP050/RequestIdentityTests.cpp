#include "WorldField/GP050/RequestIdentity.h"
#include "Integration/GP050ToolIntake.h"
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace pwg::gp050;
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);} } while(0)

int main(){
    using S=RequestStatus;
    RequestIdentity<2,2,8> m(17,2,"session-3",4,50);
    const RequestScope a{11,"conn-a",1,"session-3",4},b{12,"conn-b",1,"session-3",4},
        a2{11,"conn-a2",2,"session-3",4},c{13,"conn-c",1,"session-3",4};
    const std::array<uint8_t,3> payload{1,2,3},altered{1,2,4};
    CHECK(m.bind(a));CHECK(m.bind(b));CHECK(!m.bind(c));
    CHECK(!m.admit({a,1},b,payload,20).execute);
    CHECK(!m.admit({a,0},a,payload,20).execute);
    const RequestKey key{a,1};
    auto first=m.admit(key,a,payload,21);
    CHECK(first.execute&&first.outcome.status==S::Pending&&first.outcome.j1.id==51);
    unsigned dispatches=1;
    for(unsigned n=0;n<10;++n){
        auto r=m.admit(key,a,payload,99);
        dispatches+=r.execute?1u:0u;
        CHECK(!r.execute&&r.outcome==first.outcome);
    }
    CHECK(dispatches==1&&m.requestHighwater()==51&&m.sequenceHighwater(a)==1);
    CHECK(m.admit(key,a,altered,22).outcome.status==S::Conflict);
    CHECK(m.beginDurable(key,first.outcome.j1));
    CHECK(!m.reject(key,first.outcome.j1));CHECK(!m.noChange(key,first.outcome.j1));
    CHECK(m.admit(key,a,payload,99).outcome.status==S::Pending);
    CHECK(!m.retire(a));CHECK(!m.bind(a2));
    auto second=m.admit({b,1},b,payload,22);
    CHECK(second.execute&&second.outcome.j1.id==52);
    CHECK(m.admit({a,2},a,payload,23).outcome.status==S::Backpressure);
    CHECK(m.sequenceHighwater(a)==1&&m.requestHighwater()==52);
    CHECK(m.confirmPreDurableAbort(key,first.outcome.j1));
    CHECK(m.admit(key,a,payload,24).outcome.status==S::Reject);
    CHECK(m.noChange({b,1},second.outcome.j1));
    auto no=m.admit({b,1},b,payload,999);
    CHECK(!no.execute&&no.outcome.status==S::NoChange&&no.outcome.cost==0&&!no.outcome.receipt);
    auto third=m.admit({a,2},a,payload,25);
    CHECK(third.execute&&third.outcome.j1.id==53);
    CHECK(m.admit(key,a,payload,26).outcome.status==S::Expired);
    CHECK(m.admit(key,a,altered,26).outcome.status==S::Expired);
    CHECK(m.reject({a,2},third.outcome.j1));
    CHECK(m.retire(a));CHECK(!m.bind(a));CHECK(m.bind(a2));
    CHECK(m.admit({a,3},a,payload,27).outcome.status==S::Expired);
    CHECK(m.admit({a,3},a2,payload,27).outcome.status==S::Reject);
    auto after=m.admit({a2,1},a2,payload,28);
    CHECK(after.execute&&after.outcome.j1.id==54);
    CHECK(!m.bind(a));CHECK(m.bind(a2));CHECK(m.sequenceHighwater(a2)==1);
    CHECK(m.admit({a2,1},a2,payload,29).outcome.status==S::Pending);
    bool otherThreadAccepted=true;
    std::thread t([&]{otherThreadAccepted=m.admit({a2,2},a2,payload,30).execute;});t.join();
    CHECK(!otherThreadAccepted&&m.requestHighwater()==54);
    RequestIdentity<1,1,8> recovered(17,2,"session-3",4,100);
    CHECK(recovered.bind(a,7));
    CHECK(recovered.admit({a,7},a,payload,30).outcome.status==S::Expired);
    CHECK(recovered.admit({a,8},a,payload,31).outcome.j1.id==101);
    RequestIdentity<1,1,8> exhausted(17,2,"session-3",4,UINT64_MAX);
    CHECK(exhausted.bind(a));
    CHECK(exhausted.admit({a,1},a,payload,32).outcome.status==S::Backpressure);
    CHECK(exhausted.sequenceHighwater(a)==0);
    // Compile and exercise the exact MAIN D1 contract (not a local replica).
    GameplayRequestKey trusted{11,"conn-a",1,1,"session-3",4};
    RequestIdentity<> d1(17,2,"session-3",4);
    CHECK(d1.bind(scopeOf(trusted)));
    ValidatedIntent intent;intent.key=trusted;intent.world=17;intent.fieldEpoch=2;
    intent.target.cell={{-1,2},127,3};intent.target.offsetXmm=5;intent.acceptedTick=15;
    auto d1first=d1.admitValidated(intent,trusted);
    CHECK(d1first.execute&&d1first.outcome.status==S::Pending);
    ++intent.acceptedTick;++intent.baseTx;
    CHECK(d1.admitValidated(intent,trusted).outcome==d1first.outcome);
    ++intent.target.offsetXmm;
    CHECK(d1.admitValidated(intent,trusted).outcome.status==S::Conflict);
    --intent.target.offsetXmm;++intent.tool.cost;
    CHECK(d1.admitValidated(intent,trusted).outcome.status==S::Conflict);
    intent.key.connectionIncarnation="conn-A";
    CHECK(d1.admitValidated(intent,trusted).outcome.status==S::Reject);
    intent.key=trusted;intent.key.connectionIncarnation=std::string(81,'a');
    CHECK(!d1.bind(scopeOf(intent.key)));
    CHECK(!d1.bind({11,"conn-old",1,"session-3",4}));
    CHECK(!d1.bind({11,"conn-a!",2,"session-3",4}));
    std::puts("PASS D3 request adapter: 10 duplicates, altered payload, no-change, eviction, stale generation, pending, full and overflow, recovery seed, wrong thread");
}
