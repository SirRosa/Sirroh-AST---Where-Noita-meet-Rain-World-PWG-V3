#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <cstdlib>
using namespace pwg::field;
namespace J=pwg::j1;
namespace P=pwg::field::a2::j1prep;
using R=pwg::field::a2::J1RenderOwner;
using Code=J::Code;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
struct Counters {size_t build=0,upload=0,present=0,retire=0,destroy=0;bool failBuild=false,failUpload=false;};
struct Batch final:R::Batch{
    Counters& c;explicit Batch(Counters& n):c(n){}
    ~Batch()override{++c.destroy;}
};
struct Mock final:R::Backend{
    Counters& c;explicit Mock(Counters& n):c(n){}
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{
        ++c.build;return {c.failBuild?Code::Backpressure:Code::Ok,std::make_unique<Batch>(c)};
    }
    Code pollUpload(R::Batch&)override{
        ++c.upload;if(c.failUpload)return Code::NotReady;
        return c.upload%2?Code::Pending:Code::Ok;
    }
    Code submitVisibility(R::Batch&,R::Batch*,uint64_t& frame)override{++c.present;frame=1;return Code::Ok;}
    Code pollVisibility(R::Batch&)override{return Code::Ok;}
    Code beginRetire(R::Batch&)override{++c.retire;return Code::Ok;}
    Code pollRetired(R::Batch&)override{return Code::Ok;}
};
int main(){
    auto registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;cfg.side=128;cfg.cellCmNumerator=10;
    auto chunks=P::fixture(cfg,*registry,1,64,4,7,42);
    std::thread task;
    auto field=pwg::field::a2::J1FieldOwner::create(cfg,registry,std::move(chunks),1,[&](std::function<void()> job){
        if(task.joinable())return false;
        task=std::thread(std::move(job));return true;
    },true);
    CHECK(field&&field->beginInitial(9,{{0,0},1,2},{}).code==Code::Pending);
    task.join();
    auto result=field->poll({1,1,9,0});CHECK(result.code==Code::Ok&&result.lease);
    const auto c=result.lease;
    Counters n;R render(std::make_unique<Mock>(n));
    CHECK(render.observeCommitted().code==Code::NotReady);
    CHECK(render.stage({}).code==Code::Invalid&&n.build==0);
    auto malformed=std::make_shared<J::ContentView>(*c);
    malformed->render[1]=malformed->render[0];
    CHECK(render.stage(malformed).code==Code::Invalid&&n.build==0);
    malformed=std::make_shared<J::ContentView>(*c);
    malformed->render[0].channels[0]=65535;
    CHECK(render.stage(malformed).code==Code::Invalid&&n.build==0);
    malformed=std::make_shared<J::ContentView>(*c);
    malformed->render[0].localX++;
    CHECK(render.stage(malformed).code==Code::Invalid&&n.build==0);
    malformed=std::make_shared<J::ContentView>(*c);
    malformed->id.digest[0]^=1;
    CHECK(render.stage(malformed).code==Code::Invalid&&n.build==0);
    malformed=std::make_shared<J::ContentView>(*c);
    malformed->owners[0].halo[0].revision++;
    CHECK(render.stage(malformed).code==Code::Invalid&&n.build==0);
    auto staged=render.stage(c);CHECK(staged.code==Code::Ok&&staged.token&&n.build==1);
    CHECK(render.stage(c).code==Code::Busy);
    CHECK(render.pollReady(*staged.token)==Code::Pending);
    CHECK(render.pollReady(*staged.token)==Code::Ok);
    CHECK(render.pollReady(*staged.token)==Code::Ok&&n.upload==2);
    CHECK(n.present==0&&render.observeCommitted().code==Code::NotReady);
    render.discard(*staged.token);
    CHECK(n.retire==0&&n.destroy==0&&n.present==0);
    CHECK(render.pollReady(*staged.token)==Code::Stale);
    CHECK(render.stage(c).code==Code::Busy);
    CHECK(render.pollRetirement()==Code::Ok&&n.retire==1&&n.destroy==1);
    staged.token.reset();
    CHECK(render.pollRetirement()==Code::Ok&&n.retire==1&&n.destroy==1);
    n.failBuild=true;
    CHECK(render.stage(c).code==Code::Backpressure&&n.build==2);
    CHECK(render.pollRetirement()==Code::Ok&&n.retire==2&&n.destroy==2);
    n.failBuild=false;n.failUpload=true;
    staged=render.stage(c);CHECK(staged.token);
    CHECK(render.pollReady(*staged.token)==Code::NotReady);
    CHECK(render.pollRetirement()==Code::Ok&&n.retire==3&&n.destroy==3);
    staged.token.reset();n.failUpload=false;
    staged=render.stage(c);CHECK(staged.token);
    staged.token.reset(); // abandonment retires hidden resources, not active view
    CHECK(render.pollRetirement()==Code::Ok&&n.retire==4&&n.destroy==4&&n.present==0);
    CHECK(render.observeCommitted().code==Code::NotReady);
    std::cout<<"PASS "<<checks<<" J1 A render preparation checks; no D4 permit or GPU evidence\n";
}
