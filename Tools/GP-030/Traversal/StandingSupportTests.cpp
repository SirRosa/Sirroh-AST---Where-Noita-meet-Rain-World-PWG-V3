#include "NativeStandingSupport32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J3ReplicaOwnerA.h"
#include <iostream>
#include <thread>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace P=A::j1prep;
namespace J=pwg::j1;namespace D=d32;namespace T=F::traversal32;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
    using R=A::J1RenderOwner;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
    J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t&)override{return J::Code::Invalid;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Invalid;}
    J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
static D::topology::Seed seedFor(const J::BoundLease& b,uint64_t frame,float floor){
    D::topology::Seed s;s.epoch=9;s.frame=frame;s.revision=100;s.geometryRevision=b->id.content.geometryRevision;
    s.originId=b->id.content.origin.revision;s.nativeOrigin=1;s.ownPlayer=1;
    s.transportProfile=pwg::j3transport::Profile::Scaled;
    uint64_t id=0;
    for(const auto& p:b->source->geometry)for(const auto& r:p.runs)
        s.segments.push_back({{9,++id},T::cm(r.a),T::cm(r.b),true,T::cm(r.ghostBefore),T::cm(r.ghostAfter),.7f});
    for(uint64_t player=1;player<=2;++player){
        D::topology::Body v;v.key={9,++id};v.shape=D::topology::Shape::Capsule;v.half={30,86};
        v.mass=80;v.friction=0;v.lock=true;v.pose.p={player==1?-3.f:100.f,floor+87.f};
        s.bodies.push_back(v);s.members.push_back({player,1,v.key,0,{v.key,0,0,false},0});
    }
    s.high=id;return s;
}
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    const int cell=side==128?10:5;const uint16_t top=uint16_t(100/cell);
    const F::Config cfg{123,1,1,7,1,uint32_t(cell),1,side};
    const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{1,1,1,1000,1,0,0,true}});
    CHECK(reg);
    const auto profile=A::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);CHECK(profile);
    const auto active=*profile;CHECK(active.resident().size()==16);
    const F::a1::Origin origin{{0,0},1,2};
    F::Chunks chunks;
    for(auto key:active.resident()){
        std::vector<F::MaterialId> data(size_t(side)*side,0);
        if(key.z==0)for(uint16_t z=0;z<top;++z)for(uint16_t x=0;x<side;++x)data[size_t(z)*side+x]=1;
        chunks.emplace(key,F::Chunk::create({key,1,1},side,std::move(data),*reg));
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,chunks,1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);
    const D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-3,220},30,86,80)&&world.capsule(p2,{100,220},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto render=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),active);
    J::FixtureLimits limits{4,16,512,active.cells(),1};
    D::terrain::JointRuntime runtime(std::move(owner),std::move(render),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),active);},limits,active);
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.attach(clock));std::vector<D::Event> events;
    auto first=runtime.step(clock.nextNative(),events);
    std::cout<<"profile="<<side<<" first="<<int(first.code)<<" committed="<<first.committed<<std::endl;
    CHECK(first.committed);
    for(int i=0;i<60;++i){runtime.pump();CHECK(runtime.step(clock.nextNative(),events).stepped);}
    auto b1=runtime.bundle()->bound;auto q=T::FrameRequest{b1,T::stampOf(b1),world.tick()};
    const T::Capsule capsule{30,86};
    auto h=T::hostCurrent(q,runtime,p1,capsule);
    CHECK(h.status==T::Status::Ready&&h.handle&&h.space==T::Space::Clear);
    CHECK(h.localSupport==world.ground(p1).support);
    CHECK(T::validate(q,b1,world.tick(),*h.handle)==T::Status::Ready);
    CHECK(T::clearance(b1,{-3,186},capsule)==T::Space::Clear);
    CHECK(T::clearance(b1,{-3,95},capsule)==T::Space::Blocked);
    CHECK(T::clearance(b1,{-5000,186},capsule)==T::Space::Unknown);
    CHECK(T::hostCurrent(q,runtime,p1,{25,75}).status==T::Status::Unsupported);
    auto bad=q;++bad.stamp.job;CHECK(T::hostCurrent(bad,runtime,p1,capsule).status==T::Status::NeedResync);
    bad=q;--bad.frame;CHECK(T::hostCurrent(bad,runtime,p1,capsule).status==T::Status::NeedResync);
    bad=q;bad.expected=std::make_shared<J::BoundView>(*b1);
    CHECK(T::hostCurrent(bad,runtime,p1,capsule).status==T::Status::NeedResync);
    auto badHandle=*h.handle;++badHandle.feature.originRevision;
    CHECK(T::validate(q,b1,world.tick(),badHandle)==T::Status::LostHandle);
    badHandle=*h.handle;++badHandle.run.ghostBefore.x;
    CHECK(T::validate(q,b1,world.tick(),badHandle)==T::Status::LostHandle);
    // Independent canonical client lease, real native Box2D contact via existing FrozenDomain.
    const auto snap=A::J3FieldCodec::encode(b1,A::j3wire::Kind::Snapshot,active);CHECK(snap);
    A::j3wire::Identity identity{cfg,reg,1,9,origin,active};
    auto decoded=A::J3FieldCodec::decode(*snap,identity,{},true);CHECK(decoded.value);
    auto local=decoded.value->bound();CHECK(local!=b1&&T::stampOf(local)==T::stampOf(b1));
    auto closure=D::terrain::j3::GeometryClosure::deriveVerified(local,active);CHECK(closure);
    auto seed=seedFor(local,1,100);CHECK(D::topology::valid(seed));
    auto frozen=D::topology::FrozenDomain::fromAuthority(seed);CHECK(frozen);
    for(uint64_t i=2;i<=61;++i)CHECK(frozen->step(i,{seed.members[0].last,seed.members[1].last}));
    auto pawn=seed.members[0].capsule;
    auto cq=T::FrameRequest{local,T::stampOf(local),frozen->receipt().frame};
    auto bind=[&](D::Key k){return frozen->binding(k);};
    auto client=T::clientView(cq,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind);
    CHECK(client.status==T::Status::Ready&&client.handle&&client.space==T::Space::Clear);
    CHECK(client.handle->feature==h.handle->feature);
    CHECK(T::validate(cq,local,cq.frame,*h.handle)==T::Status::LostHandle);
    CHECK(T::clientView(q,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    auto wrong=frozen->receipt();++wrong.geometryRevision;
    CHECK(T::clientView(cq,local,wrong,frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    CHECK(T::clientView(cq,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,[&](D::Key k){return k==pawn&&bind(k);}).status==T::Status::LostHandle);
    // Exact restored history within current geometry; wrong tick must refuse.
    auto old=cq;--old.frame;
    CHECK(T::clientView(old,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    CHECK(frozen->restore(old.frame));
    CHECK(T::clientView(old,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::Ready);
    // Actual host canonical removal crosses the negative/positive seam.
    J::Request req;req.key=b1->id.content.request;req.key.id=1;req.baseTransaction=1;
    req.authorityPlayer=1;req.intentTick=world.tick();
    for(int x=-1;x<=0;++x){
        F::Key k{x,0};const auto ch=b1->finalRoot->chunks().at(k);
        const uint16_t start=x<0?uint16_t(side-100/cell):0,end=x<0?side:uint16_t(100/cell);
        for(uint16_t z=0;z<top;++z)for(uint16_t i=start;i<end;++i)
            req.cells.push_back({{k,i,z},ch->stamp(),1});
    }
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
    CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.step(clock.nextNative(),events).committed);
    auto b2=runtime.bundle()->bound;CHECK(b2!=b1&&b2->id.content.nextTx==2);
    auto nq=T::FrameRequest{b2,T::stampOf(b2),world.tick()};
    CHECK(T::validate(nq,b2,world.tick(),*h.handle)==T::Status::LostHandle);
    CHECK(T::hostCurrent(q,runtime,p1,capsule).status==T::Status::NeedResync);
    for(int i=0;i<5;++i){runtime.pump();CHECK(runtime.step(clock.nextNative(),events).stepped);}
    nq.frame=world.tick();CHECK(T::hostCurrent(nq,runtime,p1,capsule).status==T::Status::NoGround);
    CHECK(T::clearance(b2,{-3,95},capsule)==T::Space::Clear);
    std::cout<<"profile="<<side<<"/"<<cell<<" host and local client solver contact, seam, exact history, removal PASS\n";
 }
 std::cout<<"PASS "<<checks<<" checks; standalone native Box2D + portable render mock, NOT UE MP acceptance\n";
}