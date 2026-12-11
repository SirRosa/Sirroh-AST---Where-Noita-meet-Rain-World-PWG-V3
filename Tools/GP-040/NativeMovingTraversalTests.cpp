#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
using namespace pwg::traversal;
static int checks=0;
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
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    if(dense){
        // Same physical cross-section and area at both resolutions, extra
        // disconnected obstacles away from the test actors and sweep paths.
        auto k=F::Key{0,0};const auto it=chunks.find(k);CHECK(it!=chunks.end());
        std::vector<F::MaterialId> cells(size_t(side)*side);
        const int cm=int(cfg.cellCmNumerator);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=x*cm,zz=z*cm;
            const bool extra=xx>=200&&xx<1000&&zz>=800&&zz<1200&&xx%100<40&&zz%100<40;
            cells[size_t(z)*side+x]=extra?7:it->second->at(uint16_t(x),uint16_t(z));
        }
        auto ch=F::Chunk::create({k,1,1},side,std::move(cells),*reg);CHECK(ch);
        chunks[k]=std::move(ch);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2},platform{9,3},ball{9,4},wall{9,5};
    CHECK(world.capsule(p1,{-260,920},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
    CHECK(world.box(platform,{300,600},{100,15},20,false,.7f));
    CHECK(world.initialMotion(platform,{30,0},0,1));
    CHECK(world.circle(ball,{500,600},20,10));
    CHECK(world.box(wall,{700,600},{20,60},0,true,.7f));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());
    CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.bundle()&&runtime.interactive());
    auto bundle=runtime.bundle();const auto b=bundle->bound;
    CHECK(b&&b->finalRoot->tick()==world.tick());
    // Actual GP030 CAS and Box2D installed geometry. Render backend is portable mock.
    View v{{17,9,1,1},world.tick(),6,b->id.content.job,true};
    const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    auto view=BoundFieldTraversal::build(v,b,b,world.tick(),coverage,materials);
    CHECK(view);
    namespace N=F::traversal32;
    auto hf=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,v.scope,{6,30,86,.1},coverage,materials);
    CHECK(hf.field&&hf.field->lease()==b);
    CHECK(!N::hostField({b,N::stampOf(b),world.tick()+1},runtime,p1,v.scope,{6,30,86,.1},coverage,materials).field);
    D::topology::Registry ledger;ledger.bodies={p1,p2,platform,ball,wall};
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto packet=runtime.capture(ledger,1);CHECK(packet);
    const auto& seed=packet->seed;
    auto frozen=D::topology::FrozenDomain::fromAuthority(seed);CHECK(frozen);
    auto binding=[&](D::Key k){return frozen->binding(k);};
    N::FrameRequest original{b,N::stampOf(b),seed.frame};
    CapsuleProfile cap{6,30,86,.1};
    auto frame=N::seedField(original,b,frozen->receipt(),p1,v.scope,cap,coverage,materials,binding);
    CHECK(frame.field);
    const auto native=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& o){return o.key==platform;});
    CHECK(native!=seed.bodies.end());
    // Owner records are supplied from the actual creation arguments, not
    // inferred from a replicated pose or an anonymous collider.
    const std::vector<N::NativeObjectOwnerRecord> ownerRecords{
        {platform,D::topology::Shape::Box,D::cm(D::meters({100,15})),1,1},
        {ball,D::topology::Shape::Circle,D::cm(D::meters({20,20})),1,0},
        {wall,D::topology::Shape::StaticBox,D::cm(D::meters({20,60})),1,0}};
    auto ownerBindings=N::nativeObjectInventory(seed,ownerRecords);
    CHECK(ownerBindings&&ownerBindings->size()==1);
    auto target=ownerBindings->front();
    CHECK(target.body==platform&&target.ref.source==Source::Body&&target.ref.owner==platform.id&&target.ref.generation==platform.epoch);
    CHECK(target.a.x==-ownerRecords[0].half.x&&target.b.x==ownerRecords[0].half.x&&target.a.z==ownerRecords[0].half.z&&target.b.z==ownerRecords[0].half.z);
    auto incomplete=ownerRecords;incomplete.pop_back();CHECK(!N::nativeObjectInventory(seed,incomplete));
    auto wrongOwner=ownerRecords;wrongOwner[0].half.x+=1;CHECK(!N::nativeObjectInventory(seed,wrongOwner));
    wrongOwner=ownerRecords;wrongOwner[1].ledgeCapabilities=1;CHECK(!N::nativeObjectInventory(seed,wrongOwner));
    wrongOwner=ownerRecords;wrongOwner.push_back(wrongOwner[0]);CHECK(!N::nativeObjectInventory(seed,wrongOwner));
    wrongOwner=ownerRecords;wrongOwner[0].key.epoch++;CHECK(!N::nativeObjectInventory(seed,wrongOwner));
    auto poi=target;poi.ref={Source::POI,1001,4,7,2,0};poi.a.x=-20;poi.b.x=20;
    std::vector<N::MovingTargetBinding> bindings{target,poi};

    auto moving=N::movingFrame(frame,frozen->receipt(),p1,coverage,bindings,true,binding);
    CHECK(moving&&moving->obstacles.size()==4&&moving->bindings.size()==2);
    CHECK(moving->terrainShapeCount==seed.segments.size());
    auto wrongFrame=frame;wrongFrame.capsuleCenter.x+=1;
    CHECK(!N::movingFrame(wrongFrame,seed,p1,coverage,bindings,true,binding));
    const auto other=std::find_if(moving->obstacles.begin(),moving->obstacles.end(),[&](const auto& o){return o.key==p2;});
    CHECK(other!=moving->obstacles.end());
    const Vec2 c{other->pose.p.x,other->pose.p.z};
    const Vec2 near{c.x+65,c.z};
    CHECK(sweepMovingDisk(cap,near,near,c,c,other->half.z,0)==Availability::Unavailable);
    CHECK(moving->sweep(cap,near,near,{},0,true)==Availability::Valid);
    CHECK(moving->sweep(cap,c,c,{},0,true)==Availability::Unavailable);
    CHECK(sweepMovingCapsule(cap,{65,0},{165,0},{0,0},{100,0},{30,86},0)==Availability::Valid);
    CHECK(sweepMovingCapsule(cap,{65,0},{165,0},{0,0},{100,0},{30,86},6)==Availability::Unavailable);
    CHECK(sweepMovingCapsule(cap,{-65,0},{65,0},{0,0},{0,0},{30,86},0)==Availability::Unavailable);
    CHECK(sweepMovingCapsule(cap,{65,0},{65,0},{0,0},{0,0},{86,30},0)==Availability::Invalid);
    if(dense)CHECK(moving->terrainShapeCount>100);
    auto wrongGhost=seed;wrongGhost.segments.front().ghostBefore.x+=1.;
    CHECK(!N::movingFrame(frame,wrongGhost,p1,coverage,bindings,true,binding));
    auto wrongFriction=seed;wrongFriction.segments.front().friction=.6f;
    CHECK(!N::movingFrame(frame,wrongFriction,p1,coverage,bindings,true,binding));
    auto duplicate=seed;
    auto firstKey=duplicate.segments[0].key;
    duplicate.segments[0]=duplicate.segments[1];duplicate.segments[0].key=firstKey;
    CHECK(!N::movingFrame(frame,duplicate,p1,coverage,bindings,true,binding));
    std::vector<double> timings;
    for(int trial=0;trial<20;++trial){
        auto start=std::chrono::steady_clock::now();
        auto sample=N::movingFrame(frame,frozen->receipt(),p1,coverage,bindings,true,binding);
        auto end=std::chrono::steady_clock::now();CHECK(sample);
        timings.push_back(std::chrono::duration<double,std::micro>(end-start).count());
    }
    std::sort(timings.begin(),timings.end());
    const auto n=moving->terrainShapeCount;
    std::cout<<"MOVING_INVENTORY profile="<<side<<" dense="<<dense
        <<" runs="<<n<<" old_exact_comparisons="<<n*n<<" new_sort_comparisons="<<moving->terrainIndexComparisons
        <<" new_pair_checks="<<n<<" full_view_p95_us="<<timings[18]<<std::endl;
    auto ref=target.ref;ref.parameter=.5;
    auto e=moving->targets->resolve(ref,frame.field->view());
    CHECK(e.status==Availability::Valid);
    auto support=moving->support(ref,frame.field->view());
    CHECK(support&&support->first==platform&&support->second.x==0&&support->second.z==ownerRecords[0].half.z);
    auto pr=poi.ref;pr.parameter=.5;
    auto pe=moving->targets->resolve(pr,frame.field->view());
    CHECK(pe.status==Availability::Valid&&std::abs(pe.anchor.x-e.anchor.x)<1.e-6&&std::abs(pe.anchor.vz-e.anchor.vz)<1.e-6);
    auto ps=moving->support(pr,frame.field->view());CHECK(ps&&ps->first==platform);
    // Compare provider coordinates and point velocity with the installed
    // solver body, not merely two aliases computed by the same provider.
    auto live=N::movingFrame(hf,seed,p1,coverage,bindings,true,[&](D::Key k){return world.bindingValid(k);});
    CHECK(live&&std::abs(world.pose(platform).omega)>.1);
    for(auto identity:{target.ref,poi.ref})for(double u:{0.,.25,.5,.75,1.}){
        identity.parameter=u;
        const auto h=live->targets->resolve(identity,hf.field->view());
        const auto f=moving->targets->resolve(identity,frame.field->view());
        const auto local=live->support(identity,hf.field->view());
        CHECK(h.status==Availability::Valid&&f.status==Availability::Valid&&local&&local->first==platform);
        const auto point=b2Body_GetWorldPoint(world.nativeBody(local->first),
            {float(local->second.x*.01),float(local->second.z*.01)});
        CHECK(std::hypot(h.anchor.x-point.x*100.,h.anchor.z-point.y*100.)<.001);
        const auto vpoint=world.pointVelocity(platform,{float(h.anchor.x),float(h.anchor.z)});
        CHECK(std::hypot(h.anchor.vx-vpoint.x,h.anchor.vz-vpoint.z)<.001);
        CHECK(std::hypot(h.anchor.x-f.anchor.x,h.anchor.z-f.anchor.z)<.001);
        CHECK(std::hypot(h.anchor.vx-f.anchor.vx,h.anchor.vz-f.anchor.vz)<.001);
    }
    std::cout<<"MOVING_SUPPORT_NATIVE_POINT_VELOCITY profile="<<side<<" dense="<<dense<<" PASS"<<std::endl;
    auto stale=pr;++stale.generation;
    CHECK(moving->targets->resolve(stale,frame.field->view()).status==Availability::Stale);
    CHECK(!moving->support(stale,frame.field->view()));
    CHECK(!N::movingFrame(frame,seed,p1,coverage,bindings,false,binding));
    auto bad=bindings;bad[0].half.x+=1;
    CHECK(!N::movingFrame(frame,seed,p1,coverage,bad,true,binding));
    bad=bindings;bad[0].a.z=14;
    CHECK(!N::movingFrame(frame,seed,p1,coverage,bad,true,binding));
    bad=bindings;bad[0].ref.owner=ball.id;
    CHECK(!N::movingFrame(frame,seed,p1,coverage,bad,true,binding));
    auto omitted=seed;omitted.segments.pop_back();
    CHECK(!N::movingFrame(frame,omitted,p1,coverage,bindings,true,binding));
    CHECK(!N::movingFrame(frame,seed,p1,coverage,bindings,true,[&](D::Key k){return k!=ball&&binding(k);}));
    CHECK(moving->sweep(cap,{-800,600},{-800,600},{},0,true)==Availability::Valid);
    CHECK(moving->sweep(cap,{500,600},{500,600},{},0,true)==Availability::Unavailable);
    CHECK(moving->sweep(cap,{700,600},{700,600},{},0,true)==Availability::Unavailable);
    CHECK(moving->sweep(cap,{-800,600},{-700,600},{},0)==Availability::Unavailable);
    std::vector<N::MotionBound> motion;
    for(const auto& o:moving->obstacles)if(o.shape!=D::topology::Shape::StaticBox)motion.push_back({o.key,{o.pose.p.x,o.pose.p.z},0,0});
    CHECK(moving->sweep(cap,{-800,600},{-700,600},motion,0)==Availability::Valid);
    motion.pop_back();
    CHECK(moving->sweep(cap,{-800,600},{-700,600},motion,0)==Availability::Unavailable);
    const auto h=frozen->hash();std::vector<D::Input> inputs;
    for(const auto& m:seed.members)inputs.push_back(m.last);
    CHECK(frozen->step(seed.frame+1,inputs));
    CHECK(!N::movingFrame(frame,frozen->receipt(),p1,coverage,bindings,true,binding));
    CHECK(frozen->restore(seed.frame)&&frozen->hash()==h);
    auto restored=N::movingFrame(frame,frozen->receipt(),p1,coverage,bindings,true,binding);
    CHECK(restored);
    auto again=restored->targets->resolve(pr,frame.field->view());
    CHECK(again.status==Availability::Valid&&again.anchor.x==pe.anchor.x&&again.anchor.z==pe.anchor.z&&again.anchor.vx==pe.anchor.vx&&again.anchor.vz==pe.anchor.vz);
    std::cout<<"CP06 native admitted body/POI binding, obstacle inventory and exact restore PASS "<<side<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP06 focused checks"<<std::endl;
}