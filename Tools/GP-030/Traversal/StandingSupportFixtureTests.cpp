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
    auto content=runtime.initialContent();CHECK(content);
    // Test-only activation envelope of the actual canonical prepared field.
    // No claim of host joint CAS or production authority here.
    J::BoundLease b1=std::make_shared<const J::BoundView>(J::BoundView{
        {content->id,0,1,1},content,content->unboundPreview});
    CHECK(T::validLease(b1));
    const T::Capsule capsule{30,86};
    CHECK(T::clearance(b1,{-3,186},capsule)==T::Space::Clear);
    CHECK(T::clearance(b1,{-3,95},capsule)==T::Space::Blocked);
    CHECK(T::clearance(b1,{-5000,186},capsule)==T::Space::Unknown);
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
    auto foreign=cq;foreign.expected=b1;
    CHECK(T::clientView(foreign,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    auto stale=*client.handle;stale.feature.originRevision++;
    CHECK(T::validate(cq,local,cq.frame,stale)==T::Status::LostHandle);
    stale=*client.handle;stale.run.ghostBefore.x++;
    CHECK(T::validate(cq,local,cq.frame,stale)==T::Status::LostHandle);
    CHECK(T::validate(cq,local,cq.frame,*client.handle)==T::Status::Ready);
    auto wrong=frozen->receipt();++wrong.geometryRevision;
    CHECK(T::clientView(cq,local,wrong,frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    CHECK(T::clientView(cq,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,[&](D::Key k){return k==pawn&&bind(k);}).status==T::Status::LostHandle);
    // Exact restored history within current geometry; wrong tick must refuse.
    auto old=cq;--old.frame;
    CHECK(T::clientView(old,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::NeedResync);
    CHECK(frozen->restore(old.frame));
    CHECK(T::clientView(old,local,frozen->receipt(),frozen->ground(pawn),pawn,capsule,bind).status==T::Status::Ready);
    std::cout<<"profile="<<side<<"/"<<cell<<" client local native contact + exact history + clearance PASS\n";
 }
 std::cout<<"PASS "<<checks<<" checks; standalone native Box2D, prepared fixture activation; NOT host joint/UE MP acceptance\n";
}