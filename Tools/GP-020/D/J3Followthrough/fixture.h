// Exact reusable fixture from accepted J3 client.cpp (9980a0a...); no accepted suite entry point.
#pragma once
#include "J3ClientDomain32.h"
#include "J3RemovalAuthority32.h"
#include "J3FieldFraming32.h"
#include "J3ReplicaDomain32.h"
#include "JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <functional>
#include <thread>
#include <stdexcept>
#include <iomanip>
using namespace d32;
namespace j=pwg::j1;namespace f=pwg::field;namespace c=terrain::j3;
using R=f::a2::J1RenderOwner;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<std::endl;if(!pass)throw std::runtime_error(label);}
static Key k(uint64_t id){return {9,id};}
static c::Roster roster={c::Participant{256,1,k(1),30,80,80},c::Participant{257,1,k(2),30,80,80}};
struct Mock final:R::Backend{
    struct B final:R::Batch{};
    uint64_t frame=0;
    bool failUpload=false,failVisibility=false;
    j::RenderEvidence evidence()const noexcept override{return j::RenderEvidence::PortableMock;}
    R::Build buildHidden(const j::ContentLease&)override{return {j::Code::Ok,std::make_unique<B>()};}
    j::Code pollUpload(R::Batch&)override{return failUpload?j::Code::Invalid:j::Code::Ok;}
    j::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& submitted)override{submitted=++frame;return j::Code::Ok;}
    j::Code pollVisibility(R::Batch&)override{return failVisibility?j::Code::Invalid:j::Code::Ok;}
    j::Code beginRetire(R::Batch&)override{return j::Code::Ok;}
    j::Code pollRetired(R::Batch&)override{return j::Code::Ok;}
};
// Two separately constructed canonical fields and independent solver instances
// in the portable test. Mirror reconstructs via existing J1 API, NOT via a
// claimed network decoder. Actual UE transport and rendered proof are pending.
struct Fixture {
    World w{9,4,8*1024*1024,61};
    std::unique_ptr<Session> session;std::unique_ptr<Coordinator> clock;
    f::a2::J1FieldOwner* owner=nullptr;
    std::function<void()> pending;
    std::unique_ptr<terrain::JointRuntime> runtime;
    std::vector<Event> ev;
    bool drain(){if(!pending)return false;auto job=std::move(pending);pending={};std::thread worker(std::move(job));worker.join();return true;}
    bool present(){
        for(int i=0;i<8&&!runtime->interactive();++i)runtime->pump();
        return runtime->healthy()&&runtime->interactive();
    }
    bool init(int64_t nativeOrigin=500){
        f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
        auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
        if(!reg)return false;
        auto chunks=f::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
        auto dispatch=[&](std::function<void()> job){if(pending)return false;pending=std::move(job);return true;};
        auto own=f::a2::J1FieldOwner::create(cfg,reg,std::move(chunks),1,dispatch,true);
        if(!own||!w.capsule(k(1),{0,160},30,80,80)||!w.capsule(k(2),{400,160},30,80,80)||
           !w.setPawn(k(1))||!w.setPawn(k(2)))return false;
        owner=own.get();auto root=owner->diagnosticRoot();
        session=std::make_unique<Session>(w,9,std::vector<Key>{k(1),k(2)});
        clock=std::make_unique<Coordinator>(*session,9,nativeOrigin);
        runtime=std::make_unique<terrain::JointRuntime>(std::move(own),std::make_unique<R>(std::make_unique<Mock>()),root,
            [](const j::ContentView& x){return terrain::digest::validateContent(x);});
        if(!runtime->begin(9,1,{{0,0},1,2})||!drain()||runtime->pump()!=j::Code::Ok||!runtime->attach(*clock))return false;
        auto first=runtime->step(clock->nextNative(),ev);
        return first.committed&&first.stepped&&present();
    }
    bool step(int n){for(int i=0;i<n;++i)if(!runtime->step(clock->nextNative(),ev).stepped)return false;return true;}
    topology::Registry registry(){
        topology::Registry r;r.bodies={k(1),k(2)};
        const auto& used=clock->lastUsed();if(used.size()!=2)return {};
        for(size_t i=0;i<2;++i)r.members.push_back({256+i,1,used[i].input.pawn,0,used[i].input,0});
        return r;
    }
    std::optional<wire::Packet> packet(uint64_t recipient=257){return runtime->capture(registry(),recipient);}
    c::InstalledField installed(c::FieldInstall kind){
        auto b=runtime->bundle();auto lease=b?b->bound:j::BoundLease{};
        return {c::GeometryClosure::deriveVerified(lease),owner->diagnosticRoot(),runtime->interactive()?lease:j::BoundLease{},kind};
    }
    bool remove(uint64_t req){
        auto root=owner->diagnosticRoot();j::Request q;
        q.key={17,1,9,req};q.authorityPlayer=256;q.intentTick=w.tick();q.baseTransaction=root->transaction();
        const uint16_t half=req==1?20:21;
        const uint16_t left=uint16_t(128-half),right=uint16_t(half-1);
        for(uint16_t i=left;i<(req==1?128:left+1);++i)q.cells.push_back({{{-1,0},i,2},root->chunks().at({-1,0})->stamp(),7});
        for(uint16_t i=(req==1?0:right);i<=right;++i)q.cells.push_back({{{0,0},i,2},root->chunks().at({0,0})->stamp(),42});
        if(runtime->submit(q).code!=j::Code::Pending||!drain()||runtime->pump()!=j::Code::Ok)return false;
        auto done=runtime->step(clock->nextNative(),ev);
        return done.committed&&done.stepped&&present();
    }
};
