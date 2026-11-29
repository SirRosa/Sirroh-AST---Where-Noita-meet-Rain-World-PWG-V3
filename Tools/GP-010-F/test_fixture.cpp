#include "SandboxPanel/PWGv3FixtureCore.h"
#include "Persistence/PWGv3PersistenceCore.h"
#include <iostream>
#include <cstdlib>
#include <limits>
using namespace PWGv3Fixture;
static unsigned Checks=0;
#define CHECK(x) do { ++Checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} }while(0)
struct Hooks {
    std::string Trace;
    char Fail='-';
    bool RollbackOk=true, Nested=false;
    Transaction* T=nullptr;
    Status NestedResult=Status::Ok;
    bool step(char c){Trace+=c;return Fail!=c;}
    bool Preflight(const Request&,const Plan&){return step('P');}
    bool Begin(){return step('B');}
    bool Apply(const Request& r,const Plan&){if(Nested)NestedResult=T->Apply({true,true,true},r,*this);return step('A');}
    bool Observe(const Request&,const Plan&){return step('O');}
    bool Finalize(){return step('F');}
    bool Commit(const Request&,const Plan&){return step('C');}
    bool Rollback(){Trace+='R';return RollbackOk;}
};
int main(){
    Request r; Access host{true,true,true};
    CHECK(ParseScenario("GP010A_Control")==Scenario::Control);
    CHECK(ParseScenario("GP010F_Climb")==Scenario::Climb);
    CHECK(!ParseScenario("unknown"));
    CHECK(Build(r).has_value()); const auto p=*Build(r);
    CHECK(p.Blocks.size()==2); CHECK(p.Blocks==Build(r)->Blocks);
    CHECK(p.Marker==Build(r)->Marker);
    auto labels=r; labels.Depth=999;labels.Biome=Profile::Ruins;
    CHECK(Build(labels)->Blocks==p.Blocks); CHECK(Build(labels)->Marker==p.Marker);
    auto other=r;other.Scene=Scenario::Climb;
    CHECK(Build(other)->Blocks.size()==4);CHECK(Build(other)->Blocks!=p.Blocks);
    CHECK(Build(other)->Marker!=p.Marker);
    // Real D1 codec round-trip of F-owned marker and scenario.
    // No UE/storage or D2 lifecycle is exercised by this test.
    namespace P=PWGv3Persistence;
    P::Snapshot snap;
    snap.WorldId=std::string(32,'1');snap.SessionId=std::string(32,'2');
    snap.Seed=other.Seed;snap.Scenario=Name(other.Scene);snap.FixtureMarker=Build(other)->Marker;
    snap.Players.push_back({std::string(32,'3'),std::string(32,'4'),-9600,1150,5});
    std::string bytes;CHECK(P::Encode(snap,bytes)==P::Status::Ok);
    P::Snapshot decoded;CHECK(P::Decode(bytes,decoded)==P::Status::Ok);
    auto scene=ParseScenario(decoded.Scenario);CHECK(scene==other.Scene);
    Request restore;restore.Scene=*scene;restore.Seed=decoded.Seed;
    CHECK(Build(restore)->Marker==decoded.FixtureMarker);
    CHECK(decoded.Players.size()==1);CHECK(decoded.Players[0].Xmm==-9600);
    CHECK(decoded.Players[0].Zmm==1150);CHECK(decoded.Players[0].Marker==5);
    CHECK(Build(r)->Marker!=decoded.FixtureMarker);
    unsigned differences=0;
    for(int s=-100;s<=100;++s){auto v=r;v.Seed=s;auto a=Build(v);CHECK(a.has_value());
        CHECK(a->Blocks==Build(v)->Blocks);CHECK(a->Marker==Build(v)->Marker);
        if(a->Blocks!=p.Blocks)++differences;
        for(auto b:a->Blocks){CHECK(b.Width>0);CHECK(b.Height>0);}
    }
    CHECK(differences>190);
    for(auto s:{std::numeric_limits<std::int32_t>::min(),std::numeric_limits<std::int32_t>::max()}){
        auto v=r;v.Seed=s;CHECK(Build(v).has_value());CHECK(Build(v)->Blocks==Build(v)->Blocks);
    }
    auto bad=r;bad.StartZ=99;CHECK(!Build(bad));bad=r;bad.StartX=801;CHECK(!Build(bad));
    bad=r;bad.Depth=-1;CHECK(!Build(bad));bad=r;bad.Biome=static_cast<Profile>(99);CHECK(!Build(bad));
    bad=r;bad.Scene=static_cast<Scenario>(99);CHECK(!Build(bad));
    Transaction tx;Hooks h;
    for(auto a:{Access{false,true,true},Access{true,false,true},Access{true,true,false}}){
        CHECK(tx.Apply(a,r,h)==Status::Denied);CHECK(h.Trace.empty());
    }
    CHECK(tx.Apply(host,bad,h)==Status::BadRequest);CHECK(h.Trace.empty());
    CHECK(tx.Apply(host,r,h)==Status::Ok);CHECK(h.Trace=="PBAOFC");CHECK(!tx.IsBusy());
    for(char stage:std::string("PBAOFC")){
        Hooks f;f.Fail=stage;
        auto result=tx.Apply(host,r,f);
        CHECK(result==((stage=='P'||stage=='B')?Status::NotReady:Status::ApplyFailed));
        CHECK(!tx.IsBusy());CHECK(!tx.IsPoisoned());
        CHECK((f.Trace.back()=='R')==(stage!='P'&&stage!='B'));
        if(stage!='C')CHECK(f.Trace.find('C')==std::string::npos);
    }
    Hooks nested;nested.Nested=true;nested.T=&tx;
    CHECK(tx.Apply(host,r,nested)==Status::Ok);CHECK(nested.NestedResult==Status::Busy);
    Hooks poisoned;poisoned.Fail='O';poisoned.RollbackOk=false;
    CHECK(tx.Apply(host,r,poisoned)==Status::RollbackFailed);CHECK(tx.IsPoisoned());
    Hooks later;CHECK(tx.Apply(host,r,later)==Status::NotReady);CHECK(later.Trace.empty());
    std::cout<<"TOTAL "<<Checks<<" PASS (offline plan/transaction only)\n";
}
