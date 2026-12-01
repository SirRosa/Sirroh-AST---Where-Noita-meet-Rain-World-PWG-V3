#include "WorldField/J1FieldOwner.h"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace pwg::field;
namespace J=pwg::j1;
namespace P=pwg::field::a2::j1prep;
using Owner=pwg::field::a2::J1FieldOwner;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
static std::string hex(const J::Digest& digest){
    std::string result;const char* h="0123456789abcdef";
    for(auto b:digest){result+=h[b>>4];result+=h[b&15];}return result;
}
int main(){
    P::Sha256 sha;CHECK(hex(sha.finish())=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    sha.ascii("abc");CHECK(hex(sha.finish())=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    P::Sha256 multi;multi.ascii("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    CHECK(hex(multi.finish())=="248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    auto r=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;cfg.side=128;cfg.cellCmNumerator=10;
    auto chunks=P::fixture(cfg,*r,1,64,4,7,42);
    J::Origin origin{{0,0},1,2};J::RequestKey key{1,1,9,0};
    std::thread task;
    auto o=Owner::create(cfg,r,chunks,1,[&](std::function<void()> job){
        if(task.joinable())return false;
        task=std::thread(std::move(job));return true;
    },true);
    CHECK(o);
    auto old=o->diagnosticRoot();
    CHECK(o->beginInitial(9,origin,{}).code==J::Code::Pending);
    CHECK(o->beginInitial(9,origin,{}).code==J::Code::Busy);
    CHECK(o->diagnosticRoot()==old);
    task.join();
    auto first=o->poll(key);CHECK(first.code==J::Code::Ok&&first.lease);
    CHECK(first.lease->base==old&&first.lease->id.baseTx==0&&first.lease->id.nextTx==1);
    CHECK(first.lease->id.geometryRevision==1&&first.lease->totalRuns==4&&first.lease->owners.size()==2);
    CHECK(first.lease->id.digest==P::canonicalDigest(*first.lease));
    CHECK(first.lease->id.digest!=J::Digest{});
    std::cout<<"J1 canonical initial digest "<<hex(first.lease->id.digest)<<"\n";
    Run out;CHECK(!o->resolveFeature(old,{},out));
    CHECK(o->cancel(key)==J::Code::Cancelled&&o->diagnosticRoot()==old);
    CHECK(o->beginInitial(9,origin,{}).code==J::Code::Pending);task.join();
    auto second=o->poll(key);CHECK(second.lease&&second.lease->id.job!=first.lease->id.job);
    CHECK(second.lease->id.digest==first.lease->id.digest); // job excluded
    CHECK(o->cancel(key)==J::Code::Cancelled);
    CHECK(o->beginInitial(10,origin,{}).code==J::Code::Stale);
    CHECK(o->diagnosticRoot()==old);
    // A worker that executes inline cannot fabricate an asynchronous receipt.
    auto sync=Owner::create(cfg,r,chunks,1,[](std::function<void()> job){job();return true;},true);
    CHECK(sync&&sync->beginInitial(9,origin,{}).code==J::Code::Pending);
    CHECK(sync->poll(key).code==J::Code::Invalid);
    // Cancellation before dispatch completion preserves mailbox lifetime; no owner UAF.
    std::function<void()> delayed;
    auto late=Owner::create(cfg,r,chunks,1,[&](std::function<void()> job){delayed=std::move(job);return true;},true);
    CHECK(late&&late->beginInitial(9,origin,{}).code==J::Code::Pending);
    CHECK(late->cancel(key)==J::Code::Cancelled);
    CHECK(late->beginInitial(9,origin,{}).code==J::Code::Busy);
    late.reset();
    std::thread afterDestroy(std::move(delayed));afterDestroy.join();
    auto throwing=Owner::create(cfg,r,chunks,1,[](std::function<void()>){throw std::bad_alloc();return false;},true);
    CHECK(throwing&&throwing->beginInitial(9,origin,{}).code==J::Code::Poisoned);
    CHECK(throwing->poll(key).code==J::Code::Poisoned&&throwing->diagnosticRoot()->tick()==0);
    std::cout<<"PASS "<<checks<<" J1 A owner checks; permit/CAS/receipts require D4 integration tests\n";
}
