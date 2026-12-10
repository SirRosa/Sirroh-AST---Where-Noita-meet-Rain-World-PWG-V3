#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/SceneMode.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/J3FieldWireA.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3CutoverReceipt32.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
namespace C=D::terrain::j3;namespace W=D::wire;namespace S=F::visual::showcase;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
// CP003 new density layout: prove actual initial field/receipt admission,
// exact assembly and independent client restoration under unchanged caps.
// Portable core only; no UE transport timing or actual POI asset load.
int main(){
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    constexpr auto TP=W::transport::Profile::Scaled;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
        const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(registry);
        const uint16_t scale=uint16_t(10/cfg.cellCmNumerator);
        auto chunks=S::chunks(cfg,*registry,9,*active,uint16_t(2*scale),scale,uint16_t(12*scale));CHECK(chunks.size()==16);
        if(dense){auto v=S::denseWorldFixture(cfg,*registry,9,*active,chunks);CHECK(v);chunks=std::move(*v);}
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,registry,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        CHECK(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);D::Key p1{9,1},p2{9,2};
        const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
        CHECK(world.capsule(p1,{-500,200},30,86,80)&&world.capsule(p2,{-300,200},30,86,80));
        CHECK(world.setPawn(p1)&&world.setPawn(p2));
        auto contract=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(contract);
        // Same recorded CP432 crate dimensions used in existing portable
        // NativeMantleGraphTests; not evidence of live UE asset loading.
        D::topology::Body crate;crate.key={9,5};crate.shape=D::topology::Shape::Box;
        crate.half=D::cm(D::meters({100.099998474f,100.125f}));crate.pose.p={0,150};
        crate.mass=60;crate.friction=.25f;crate.lock=false;
        contract->objects.push_back({{crate.key,crate.shape,crate.half,1,0},crate});
        CHECK(contract->valid());
        for(const auto& item:contract->objects){
            const auto& b=item.body;
            CHECK(world.box(b.key,b.pose.p,b.half,b.mass,b.lock,b.friction));
        }
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        const J::Origin origin{{0,0},1,2};
        CHECK(runtime.begin(9,9,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
        CHECK(runtime.initialReady()&&runtime.attach(clock));
        std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
        CHECK(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok&&runtime.bundle());
        const auto b=runtime.bundle()->bound;CHECK(b&&b->source->totalRuns==(dense?215u:71u));
        D::topology::Registry ledger;ledger.bodies={p1,p2};
        for(const auto& item:contract->objects){ledger.bodies.push_back(item.owner.key);ledger.objectOwners.push_back(item.owner);}
        ledger.terrain=*runtime.nativeCommittedKeys();
        for(const auto& u:clock.lastUsed()){
            const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
            ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
        }
        const auto packet=runtime.capture(ledger,2,Mode);CHECK(packet&&contract->descriptor(*packet,roster,2));
        const auto receipt=W::encode(*packet,W::Profile::Legacy,TP,Mode);CHECK(receipt&&receipt->size()<=W::transport::cutover(TP));
        const auto raw=A::J3FieldCodec::encode(b,A::j3wire::Kind::Snapshot,*active);CHECK(raw);
        const bool pack=C::fieldPackingAllowed(true,1,false,true,TP);
        const auto packed=C::packRepairField(*raw,pack,TP);CHECK(packed&&packed->size()<=W::transport::field(TP));
        const C::TransferId transfer{17,9,9,2,1,1,1};
        C::FieldAssembler assembler(transfer,TP);
        auto pinned=std::make_shared<const C::ObjectAdmission>(*contract);
        C::CutoverReceipt cutover(transfer,{},W::Profile::Legacy,W::Profile::Legacy,TP,Mode,pinned);
        unsigned parts=0;
        CHECK(C::emitField(transfer,*packed,[&](const C::PartHeader& h,std::span<const uint8_t> bytes){
            CHECK(cutover.part(h,h.index?std::span<const uint8_t>{}:std::span<const uint8_t>(*receipt),roster));
            const auto result=assembler.accept(h,bytes);++parts;
            CHECK(result==(h.index+1==h.count?C::PartStatus::Complete:C::PartStatus::Pending));
            return true;
        },TP));
        const auto assembled=assembler.take();CHECK(assembled&&*assembled==*packed);
        const auto unpacked=C::unpackRepairField(*assembled,pack,TP);CHECK(unpacked&&*unpacked==*raw);
        const A::j3wire::Identity identity{cfg,registry,9,9,origin,*active};
        const auto decoded=A::J3FieldCodec::decode(*unpacked,identity,{},true);CHECK(decoded.status==A::j3wire::Status::Ok&&decoded.value);
        const auto local=decoded.value->bound();CHECK(local&&local!=b&&local->id==b->id);
        const auto closure=C::GeometryClosure::deriveVerified(local,*active);CHECK(closure&&closure->matches(*packet));
        const C::InstalledField installed{closure,local->finalRoot,local,C::FieldInstall::Snapshot};
        // No traversal offer in this initial receipt; retain the required
        // resolver and reject every unexpected action stamp.
        C::traversalwire::Dependencies emptyIndex(Mode);
        const auto resolver=[&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& a){return emptyIndex.resolve(g,m,tick,a);};
        C::ClientDomain ap(2,{},W::Profile::Legacy,W::Profile::Legacy,TP,Mode,Mode,resolver,pinned);
        CHECK(ap.receive(cutover.forTransfer(transfer),roster,installed)==C::Receive::Reseeded);
        const auto* seed=ap.gameplay(roster,installed);CHECK(seed);
        const auto keys=ap.nativeObjectBindings(*seed,packet->geometry,roster,installed);
        CHECK(keys&&keys->size()==seed->bodies.size()+seed->segments.size());
        CHECK(W::encode({packet->geometry,*seed,{}},W::Profile::Legacy,TP,Mode)==receipt);
        std::cout<<"WORLD_DENSITY_WIRE side="<<resolution<<" dense="<<dense<<" runs="<<b->source->totalRuns
            <<" receipt_bytes="<<receipt->size()<<" raw_field_bytes="<<raw->size()<<" wire_field_bytes="<<packed->size()
            <<" parts="<<parts<<" exact_bindings="<<keys->size()<<" PASS"<<std::endl;
    }
    std::cout<<"PASS "<<checks<<" density initial wire and client seed checks"<<std::endl;
}
