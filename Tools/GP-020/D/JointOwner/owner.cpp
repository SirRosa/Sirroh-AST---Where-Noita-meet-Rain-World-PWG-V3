#include "JointBoundary32.h"
#include "WorldField/J1FieldOwner.h"
#include <iostream>
#include <thread>
#include <atomic>
using namespace d32;
namespace j=pwg::j1;namespace f=pwg::field;namespace a=f::a1;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
struct Render final:j::IRenderOwner{
    struct Token final:j::RenderToken{Token(Render* o,j::ContentLease c):RenderToken(o,c){}};
    j::RenderObservation visible;int published=0,discarded=0;
    bool pending=false,badReceipt=false,failPublish=false,resourcesOnly=false;
    j::RenderStageResult stage(const j::ContentLease& c)override{return {j::Code::Ok,std::make_unique<Token>(this,c)};}
    j::Code pollReady(j::RenderToken&)override{return pending?j::Code::Pending:j::Code::Ok;}
    j::RenderSealResult seal(j::RenderToken& t,const j::CommitPermit& p,const j::BoundLease& b)override{
        if(t.source()!=b->source||!p.live())return {};
        return {j::Code::Ok,{b,1,p.serial(),b->source->owners.size()+(badReceipt?1:0),resourcesOnly?j::RenderEvidence::ResourcesReady:j::RenderEvidence::PortableMock}};
    }
    bool publishCommitted(j::RenderToken&,const j::BoundLease& b)noexcept override{
        if(failPublish)return false;
        ++published;visible={j::Code::Ok,b->id,resourcesOnly?j::RenderEvidence::ResourcesReady:j::RenderEvidence::PortableMock,1,0};return true;
    }
    void discard(j::RenderToken&)noexcept override{++discarded;}
    j::RenderObservation observeCommitted()const noexcept override{return visible;}
    j::Code pollRetirement()override{return j::Code::Ok;}
};

int main(){
    using Owner=f::a2::J1FieldOwner;
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    if(!reg)return 1;
    auto chunks=f::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    std::thread worker;std::atomic<bool> release{false};
    auto dispatch=[&](std::function<void()> work){
        if(worker.joinable())return false;
        release=false;worker=std::thread([&,work=std::move(work)](){while(!release.load(std::memory_order_acquire))std::this_thread::yield();work();});return true;
    };
    struct Join {std::thread& t;std::atomic<bool>& flag;~Join(){flag=true;if(t.joinable())t.join();}} join{worker,release};
    auto owner=Owner::create(cfg,reg,std::move(chunks),1,dispatch,true);if(!owner)return 1;
    auto initial=owner->diagnosticRoot();
    World w(9,4,8*1024*1024,61);
    if(!w.capsule(k(1),{0,160},30,80,80)||!w.capsule(k(2),{400,160},30,80,80)||!w.setPawn(k(1))||!w.setPawn(k(2)))return 1;
    Session session(w,9,{k(1),k(2)});Coordinator clock(session,9,500);Render render;
    terrain::JointBoundary boundary(clock,*owner,render,initial);std::vector<Event> ev;
    j::RequestKey init{17,1,9,0};
    check("actual A worker dispatched",owner->beginInitial(9,{{0,0},1,2},{}).code==j::Code::Pending);
    check("initial worker pending and no fake playable root",owner->poll(init).code==j::Code::Pending&&!boundary.activeForGameplay());
    release=true;worker.join();auto p=owner->poll(init);
    check("actual A content resident cells and render/geometry complete",p.code==j::Code::Ok&&p.lease&&p.lease->totalCells==196608&&p.lease->owners.size()==2);
    if(!p.lease)return 1;
    auto t=render.stage(p.lease);
    auto step=boundary.step(clock.nextNative(),p.lease,t.token.get(),ev);
    auto old=boundary.activeForGameplay();
    check("actual A sole CAS initial activation",step.committed&&step.stepped&&old&&owner->diagnosticRoot()==old->bound->finalRoot&&w.tick()==1);
    if(!old)return 1;
    check("actual initial rebound root shares content not pointer",old->bound->finalRoot!=p.lease->unboundPreview&&old->bound->finalRoot->tick()==1);
    for(int i=0;i<59;++i)if(!boundary.step(clock.nextNative(),{},nullptr,ev).stepped)return 1;
    auto root=owner->diagnosticRoot();auto pose=w.pose(k(1)),peer=w.pose(k(2));
    check("actual A geometry supports two real capsules",std::abs(pose.p.z-110)<2&&std::abs(peer.p.z-110)<2&&w.ground(k(1)).support.id);
    j::Request q;q.key={17,1,9,1};q.authorityPlayer=256;q.intentTick=w.tick();q.baseTransaction=root->transaction();
    for(uint16_t i=108;i<128;++i)q.cells.push_back({{{-1,0},i,2},root->chunks().at({-1,0})->stamp(),7});
    for(uint16_t i=0;i<20;++i)q.cells.push_back({{{0,0},i,2},root->chunks().at({0,0})->stamp(),42});
    check("real asynchronous removal request",owner->submit(q).code==j::Code::Pending);
    auto n=w.tick();
    for(int i=0;i<5;++i)if(!boundary.step(clock.nextNative(),{},nullptr,ev).stepped)return 1;
    check("old bundle progresses during worker job",owner->poll(q.key).code==j::Code::Pending&&w.tick()==n+5&&boundary.activeForGameplay()==old&&owner->diagnosticRoot()==root);
    release=true;worker.join();auto edit=owner->poll(q.key);
    check("exact two material sinks and provisional tick",edit.code==j::Code::Ok&&edit.lease&&edit.lease->sink.size()==2&&edit.lease->sink[0].removed==20&&edit.lease->sink[1].removed==20&&edit.lease->unboundPreview->tick()==2);
    if(!edit.lease)return 1;
    auto et=render.stage(edit.lease);const auto at=w.tick();
    auto done=boundary.step(clock.nextNative(),edit.lease,et.token.get(),ev);auto next=boundary.activeForGameplay();
    check("actual A late bind N+1 and one physics step",done.committed&&done.stepped&&next&&w.tick()==at+1&&next->bound->finalRoot->tick()==at+1&&next->bound->finalRoot!=edit.lease->unboundPreview&&owner->diagnosticRoot()==next->bound->finalRoot);
    check("geometry stamp binds A actual digest and activation",next&&boundary.geometryStamp()&&boundary.geometryStamp()->digest==edit.lease->id.digest&&boundary.geometryStamp()->activationTick==at+1&&boundary.geometryStamp()->digest!=old->bound->id.content.digest);
    check("duplicate committed removal idempotent",owner->submit(q).code==j::Code::DuplicateCommitted);
    auto wrong=q;wrong.cells[0].expectedSolid=42;
    check("conflicting duplicate refused",owner->submit(wrong).code==j::Code::Conflict);
    for(int i=0;i<20;++i)if(!boundary.step(clock.nextNative(),{},nullptr,ev).stepped)return 1;
    std::cout<<"fall_cm="<<pose.p.z-w.pose(k(1)).p.z<<" peer_delta_cm="<<w.pose(k(2)).p.z-peer.p.z<<"\n";
    check("actual A removal produces fall without peer drift",pose.p.z-w.pose(k(1)).p.z>30&&std::abs(w.pose(k(2)).p.z-peer.p.z)<2);
    std::cout<<"J1_ACTUAL_A_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
