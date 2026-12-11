#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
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
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(){
 constexpr auto Mode=W::TraversalReceipt::Version2Owners;
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,9,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(world.capsule(p1,{-185,180},30,86,80)&&world.capsule(p2,{185,180},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    auto admission=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(admission);
    CHECK(admission->objects.size()==2);
    auto wrongRoster=roster;wrongRoster[1].capsule.id=5;
    CHECK(!C::authoredNativeBodyAdmission32(17,9,wrongRoster));
    // Recorded CP432 actual source values, only for a portable native
    // reproduction, not a second authored owner or runtime asset substitute.
    D::topology::Body crate;crate.key={9,5};crate.shape=D::topology::Shape::Box;
    crate.half=D::cm(D::meters({100.099998474f,100.125f}));crate.pose.p={0,150};
    crate.mass=60;crate.friction=.25f;crate.lock=false;
    admission->objects.push_back({{crate.key,crate.shape,crate.half,1,0},crate});
    for(uint64_t j=1;j<=2;++j){
        const double x=j==1?-100.:99.6000019;
        C::ObjectAdmission::POIFeature f{"CP432-real-placement","BP_Pushable_U_Crate_C_0",
            {Source::POI,5138664556722274644ULL,9,j,0xe32138287ef6ULL,0},crate.key,1,4,
            {x,crate.half.z},{x,crate.half.z},{0,1}};
        f.lane=C::ObjectAdmission::POIFeature::LaneSource{j==1?"ParkourActor2":"ParkourActor3",2,0,{x,100}};
        admission->poiFeatures.push_back(f);
    }
    CHECK(admission->valid());
    for(const auto& e:admission->objects){
        const auto& b=e.body;
        CHECK(world.highWater()+1==b.key.id);
        CHECK(world.box(b.key,b.pose.p,b.half,b.mass,b.lock,b.friction));
        const auto canonical=D::cm(D::meters(b.half));
        CHECK(canonical.x==e.owner.half.x&&canonical.z==e.owner.half.z);
        CHECK(world.bindingValid(b.key));
    }
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    CHECK(runtime.begin(9,9,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.bundle());
    for(int tick=0;tick<60;++tick){
        events.clear();const auto next=runtime.step(clock.nextNative(),events);
        CHECK(next.stepped&&runtime.healthy());const auto pumped=runtime.pump();
        CHECK(pumped==J::Code::Ok||pumped==J::Code::Pending||pumped==J::Code::NotReady);
    }
    CHECK(world.ground(p1).support.id);
    D::topology::Registry ledger;ledger.bodies={p1,p2};
    for(const auto& o:admission->objects){ledger.bodies.push_back(o.owner.key);ledger.objectOwners.push_back(o.owner);}
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto p=runtime.capture(ledger,1,Mode);CHECK(p);
    CHECK(admission->descriptor(*p,roster,1));
    CHECK(!runtime.capture(ledger,1,W::TraversalReceipt::Version1));
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.1};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    // Reproduce CP464 numeric contact directly in the actual immutable
    // canonical terrain. Only query positions, no pose injection.
    const auto contact=world.ground(p1);
    const auto proof=N::clientView({b,N::stampOf(b),p->seed.frame},b,p->seed,contact,p1,
        {cap.radiusCm,cap.halfHeightCm},[&](D::Key k){return world.bindingValid(k);});
    CHECK(proof.status==N::Status::Ready&&proof.space==N::Space::Clear);
    const auto& edges=frame.field->geometry().edges();
    auto floor=std::find_if(edges.begin(),edges.end(),[&](const auto& e){
        return e.a.z==e.b.z&&e.a.x>e.b.x&&frame.capsuleCenter.x>=e.b.x&&frame.capsuleCenter.x<=e.a.x&&
            std::abs(e.a.z+cap.halfHeightCm-frame.capsuleCenter.z)<.05;
    });
    CHECK(floor!=edges.end());
    const CapsuleProfile strict{cap.revision,cap.radiusCm,cap.halfHeightCm,.01};
    const Vec2 contactStart{frame.capsuleCenter.x,floor->a.z+cap.halfHeightCm-.011};
    const auto sweep=[&](Vec2 from,Vec2 to,const CollisionEdge* f){
        return sweepCapsulePath(frame.field->view(),strict,{{from,0},{to,0}},frame.field->geometry(),1,65536,1.e7,f).evidence.status;};
    CHECK(sweep(contactStart,contactStart+Vec2{0,30},nullptr)==Availability::Removed);
    CHECK(sweep(contactStart,contactStart+Vec2{0,30},&*floor)==Availability::Valid);
    CHECK(sweep(contactStart,contactStart,&*floor)==Availability::Valid);
    CHECK(sweep(contactStart,contactStart+Vec2{0,-.001},&*floor)==Availability::Removed);
    CHECK(sweep(contactStart-Vec2{0,.06},contactStart+Vec2{0,30},&*floor)==Availability::Removed);
    auto wrong=*floor;wrong.a.x+=1.;
    CHECK(sweep(contactStart,contactStart+Vec2{0,30},&wrong)==Availability::Removed);
    std::cout<<"CP465 floor contact exact proof and negative controls profile="<<side<<std::endl;

    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    // Real native force on a portable single-owner fixture. Do not write
    // positions, angles, receipt samples or the feature provider by hand.
    const auto body=world.nativeBody(crate.key);CHECK(b2Body_IsValid(body));
    const auto oldTyped=N::nativeObjectInventory(p->seed,*admission);
    CHECK(oldTyped);
    const auto oldMoving=N::movingFrame(frame,p->seed,p1,coverage,*oldTyped,true,[&](D::Key k){return world.bindingValid(k);});CHECK(oldMoving);
    namespace TW=C::traversalwire;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto ground=world.ground(p1).support;CHECK(ground.id);
    const auto bind=[&](D::Key k){return world.bindingValid(k);};
    TW::Definition def;auto& action=def.action;
    action.id=2;action.revision=10;action.asset=1;action.assetRevision=11;action.profile=6;
    action.length=1.;action.velocitySpace=RootVelocitySpace::World;
    action.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
    action.supportRoles.fill(Role::Front);action.gripOffsets[0]={-60,-60};action.gripOffsets[1]={-60,-60};
    action.limits[0]={600.,235440.,20.,12.};action.limits[1]=action.limits[0];
    const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
    const auto graph=TW::NativeCatchGraph::build(def,*closure,*admission,*p,roster,1,frame,coverage,bind,ground);
    CHECK(graph);CHECK(graph->edges().size()==1&&graph->nodes().size()==2);
    CHECK(graph->nodes()[0].kind==TW::NativeCatchGraph::Kind::Stand);
    CHECK(graph->nodes()[1].kind==TW::NativeCatchGraph::Kind::Hang&&graph->nodes()[1].mantle);
    const auto& edge=graph->edges().front();
    CHECK(edge.from==0&&edge.to==1&&!edge.dependencies.empty());
    const auto target=graph->nodes()[1].target;CHECK(target&&target->body==crate.key&&target->ref.source==Source::POI);
    for(double mass:{40.,160.}){
        const auto half=Vec2{45.,100.};const Vec2 c{mass==40.?-700.:700.,130.};
        for(int sideSign:{-1,1}){
            const auto corner=Vec2{sideSign*half.x,half.z};
            const Vec2 offset{sideSign*52.32,-77.52};
            for(double angle:{0.,.05,-.05,.1,-.1,.2,-.2,.3,-.3,.4,-.4}){
                const auto a=c+Vec2{std::cos(angle)*corner.x-std::sin(angle)*corner.z,
                    std::sin(angle)*corner.x+std::cos(angle)*corner.z};
                const auto hang=a+offset;
                const auto clearance=sweepMovingBox(cap,hang,hang,c,c,half,angle,0.,0.);
                const Anchor top{a.x,a.z,-std::sin(angle),std::cos(angle),0,0};
                const auto relative=nativeRelativeOffset(top,offset);
                const auto rotated=a+relative;
                const auto updated=sweepMovingBox(cap,rotated,rotated,c,c,half,angle,0.,0.);
                CHECK(std::abs(std::hypot(relative.x,relative.z)-std::hypot(offset.x,offset.z))<1.e-9);
                if(angle==0.)CHECK(clearance==Availability::Valid&&updated==clearance);
                if(angle*sideSign>=.2&&angle*sideSign<=.3)CHECK(clearance!=Availability::Valid&&updated==Availability::Valid);
                if(angle*sideSign>=.4)CHECK(updated==Availability::Valid);
                std::cout<<"BODY ROTATED status="<<int(updated)<<std::endl;
                std::cout<<"BODY CLEARANCE mass="<<mass<<" side="<<sideSign<<" angle="<<angle
                  <<" anchor="<<a.x<<","<<a.z<<" hang="<<hang.x<<","<<hang.z<<" status="<<int(clearance)<<std::endl;
            }
        }
    }
    CHECK(graph->freshness(0,*closure,*admission,*p,roster,1,frame,ground)==GraphFreshness::Current);
    CHECK(graph->freshness(0,*closure,*admission,*p,roster,1,frame,{})==GraphFreshness::NeedsRecheck);
    CHECK(!TW::NativeCatchGraph::build(def,*closure,*admission,*p,roster,1,frame,coverage,bind));
    auto altered=*admission;altered.poiFeatures[0].lane->componentId+="Changed";
    CHECK(altered.valid());
    CHECK(graph->freshness(0,*closure,altered,*p,roster,1,frame,ground)==GraphFreshness::Dirty);
    C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=p->seed.frame+1;offer.expires=offer.start+300;
    offer.definition=2;offer.definitionRevision=10;offer.asset=1;offer.assetRevision=11;offer.profile=6;
    offer.initial=C::TerrainStartClip{1,0.,1.};offer.nativeFront=target;
    const auto witness=graph->witness(0,offer,*closure,*admission,*p,roster,1,frame,coverage,bind,ground);CHECK(witness);
    // Same physical area, same actual native inventory, same immutable row,
    // differing cell resolution only. Measure local query and independent
    // witness separately, not UE render/NP frame time.
    const auto unchanged=world.stateHash();
    std::vector<double> graphMs,witnessMs;
    for(int repeat=0;repeat<110;++repeat){
        const auto start=std::chrono::steady_clock::now();
        auto g=TW::NativeCatchGraph::build(def,*closure,*admission,*p,roster,1,frame,coverage,bind,ground);
        const auto mid=std::chrono::steady_clock::now();
        CHECK(g&&g->nodes().size()==2&&g->edges().size()==1);
        CHECK(g->witness(0,offer,*closure,*admission,*p,roster,1,frame,coverage,bind,ground));
        const auto end=std::chrono::steady_clock::now();
        if(repeat>=10){
            graphMs.push_back(std::chrono::duration<double,std::milli>(mid-start).count());
            witnessMs.push_back(std::chrono::duration<double,std::milli>(end-mid).count());
        }
    }
    CHECK(world.stateHash()==unchanged&&world.tick()==p->seed.frame);
    std::sort(graphMs.begin(),graphMs.end());std::sort(witnessMs.begin(),witnessMs.end());
    size_t graphVisibleBytes=graph->nodes().capacity()*sizeof(TW::NativeCatchGraph::Node)+graph->edges().capacity()*sizeof(TW::NativeCatchGraph::Edge);
    for(const auto& e:graph->edges())graphVisibleBytes+=e.dependencies.capacity()*sizeof(pwg::j1::OwnerManifest);
    std::cout<<"GRAPH_COST profile="<<side<<" cell_cm="<<cfg.cellCmNumerator<<" resident="<<b->source->owners.size()
        <<" segments="<<p->seed.segments.size()<<" bodies="<<p->seed.bodies.size()
        <<" nodes="<<graph->nodes().size()<<" edges="<<graph->edges().size()
        <<" visible_bytes="<<graphVisibleBytes<<" graph_p50_ms="<<graphMs[49]
        <<" graph_p95_ms="<<graphMs[94]<<" witness_p50_ms="<<witnessMs[49]
        <<" witness_p95_ms="<<witnessMs[94]<<std::endl;

    const char* failure=nullptr;
    auto badOffer=offer;++badOffer.definitionRevision;
    CHECK(!TW::NativeFrontStep::prepare(badOffer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,bind,&failure));
    CHECK(failure&&std::string(failure)=="bind_offer");
    CHECK(TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,bind,&failure));
    CHECK(failure&&std::string(failure)=="ready");
    const auto encoded=TW::encode(offer,Mode);CHECK(encoded);
    TW::Dependencies index(Mode);
    CHECK(index.admit(*encoded,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto tp=W::transport::Profile::Scaled;
    const auto resolver=[&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& a){return index.resolve(g,m,tick,a);};
    C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
    const auto contract=std::make_shared<const C::ObjectAdmission>(*admission);
    C::ClientDomain ap(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,Mode,Mode,resolver,contract);
    const auto initialBytes=W::encode(*p,W::Profile::Legacy,tp,Mode);CHECK(initialBytes);
    CHECK(ap.receive(*initialBytes,roster,installed)==C::Receive::Reseeded);
    const auto* localSeed=ap.gameplay(roster,installed);CHECK(localSeed);
    const auto actualKeys=ap.nativeObjectBindings(*localSeed,p->geometry,roster,installed);CHECK(actualKeys);
    CHECK(actualKeys->size()==localSeed->bodies.size()+localSeed->segments.size());
    const auto copy=*localSeed;
    CHECK(!ap.nativeObjectBindings(copy,p->geometry,roster,installed));
    auto wrongStamp=p->geometry;++wrongStamp.job;
    CHECK(!ap.nativeObjectBindings(*localSeed,wrongStamp,roster,installed));
    // Compare the old per-key gate against the new same-frame batch.
    // Time only the binding inventory; no claim about full UE frame time.
    std::vector<double> oldCosts,newCosts;
    for(int i=0;i<100;++i){
        auto t=std::chrono::steady_clock::now();
        for(auto k:*actualKeys)CHECK(ap.supportBinding(k,roster,installed));
        auto u=std::chrono::steady_clock::now();
        const auto batch=ap.nativeObjectBindings(*localSeed,p->geometry,roster,installed);
        CHECK(batch&&*batch==*actualKeys);
        auto v=std::chrono::steady_clock::now();
        oldCosts.push_back(std::chrono::duration<double,std::milli>(u-t).count());
        newCosts.push_back(std::chrono::duration<double,std::milli>(v-u).count());
    }
    std::sort(oldCosts.begin(),oldCosts.end());std::sort(newCosts.begin(),newCosts.end());
    std::cout<<"NP10 BINDING BENCH profile="<<side<<" keys="<<actualKeys->size()<<" old_p95_ms="<<oldCosts[94]<<" new_p95_ms="<<newCosts[94]<<std::endl;
    auto prepareAP=[&](const ActionState* old){
        const auto* seed=ap.gameplay(roster,installed);
        if(!seed)return std::optional<TW::NativeFrontStep>{};
        const auto keys=ap.nativeObjectBindings(*seed,p->geometry,roster,installed);
        if(!keys)return std::optional<TW::NativeFrontStep>{};
        const auto apBind=[&](D::Key k){return std::find(keys->begin(),keys->end(),k)!=keys->end();};
        const auto fld=N::seedField({b,N::stampOf(b),seed->frame},b,*seed,p1,scope,cap,coverage,
            [](const F::Material& m){return uint64_t(m.traversal);},apBind);
        return TW::NativeFrontStep::prepare(offer,def,*closure,*admission,{p->geometry,*seed,{}},roster,1,p1,fld,coverage,old,apBind);
    };
    CHECK(!graph->witness(0,offer,*closure,*admission,*p,roster,1,frame,coverage,bind,{}));
auto wrongOffer=offer;wrongOffer.nativeFront->localAnchor.x+=1.;
    CHECK(!graph->witness(0,wrongOffer,*closure,*admission,*p,roster,1,frame,coverage,bind,ground));

    // Portable physical fixture only: deliberately synthetic action
    // definition/clip; no game input or UE acceptance is asserted.
    const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,bind);
    CHECK(prepared);
    ClipSample clip{scope,offer.sequence,offer.asset,offer.assetRevision,1,0,offer.start,0.,1.,1.,0.,ClipPhase::Playing};
    const auto beginFrame=prepared->accept(beginAction(prepared->plan(),prepared->definition(),clip,prepared->view(),*prepared));
    CHECK(beginFrame);
    CHECK(beginFrame->drive&&beginFrame->drive->poi);
    // Reproduce the Ground Mantle initial authored interval with a
    // downward floor component; owner must project only the real floor
    // tangent, not remove the native-support sweep. No product input/pose write.
    auto down=beginAction(prepared->plan(),prepared->definition(),clip,prepared->view(),*prepared);
    CHECK(down.status==ActionStatus::Ready&&down.drive.status==DriveStatus::Ready);
    down.drive.command.relativeVelocity={-5.,-30.};
    const char* projectedReason=nullptr;
    auto projected=prepared->accept(down,&projectedReason);
    CHECK(projected&&projected->drive&&projectedReason&&std::string(projectedReason)=="ready");
    CHECK(std::abs(projected->drive->command.relativeVelocity.x+5.)<1.e-9&&projected->drive->command.relativeVelocity.z==0.);
    // The projected frame has the same independently validated immutable
    // local proof and is valid at exactly the accepted tick.
    CHECK(D::validAcceptedTraversal(*projected,p1,offer.start));

    auto missingProof=*beginFrame;missingProof.drive->poi.reset();
    CHECK(!D::validAcceptedTraversal(missingProof,p1,offer.start));
    auto badPoint=*beginFrame;badPoint.drive->localAnchor.x+=1.f;
    CHECK(!D::validAcceptedTraversal(badPoint,p1,offer.start));
    auto badBody=*beginFrame;badBody.drive->support={9,3};
    CHECK(!D::validAcceptedTraversal(badBody,p1,offer.start));
    auto badReceipt=*beginFrame;++badReceipt.drive->command.receipt;
    CHECK(!D::validAcceptedTraversal(badReceipt,p1,offer.start));

    auto capture=[&](){
        for(auto& m:ledger.members){
            const auto used=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& u){return u.input.pawn==m.capsule;});
            if(used==clock.lastUsed().end())return std::optional<W::Packet>{};
            m.last=used->input;m.lastCommand=used->missing?0:clock.tick();
        }
        return runtime.capture(ledger,1,Mode);
    };
    auto submit=[&](const D::AcceptedTraversalFrame& command){
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,command})==D::SubmitResult::Accepted);
        CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
        events.clear();const auto next=runtime.step(clock.nextNative(),events);
        CHECK(next.stepped&&runtime.healthy());
    };
    const auto apStart=prepareAP(nullptr);CHECK(apStart);
    const auto apBegin=apStart->accept(beginAction(apStart->plan(),apStart->definition(),clip,apStart->view(),*apStart));
    CHECK(apBegin&&*apBegin==*beginFrame);
    CHECK(ap.advance({p1,0,0,false,*apBegin},roster,installed));
    submit(*beginFrame);
    CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
    const auto initialPawn=world.pose(p1);
    const auto initialCrate=world.pose(crate.key);
    int attachedTicks=0;bool corrected=false,replayed=false;
    for(int tick=0;tick<45&&attachedTicks<6;++tick){
        const auto packet=capture();CHECK(packet);
        const auto state=world.traversalAction(p1);CHECK(state&&state->ticket.active);
        const auto fld=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
        const auto native=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*packet,roster,1,p1,fld,coverage,&*state,bind);
        CHECK(native);
        const auto pos=world.pose(p1).p;
        const auto delta=native->hang()-Vec2{pos.x,pos.z};
        const double error=std::hypot(delta.x,delta.z);
        // Synthetic supported approach first, just as a real montage must
        // close the gap before entering the strict 20cm grip envelope.
        const bool attach=attachedTicks||error<12.;
        const Vec2 velocity=attach?Vec2{}:delta*6.;
        auto nextClip=state->clip;++nextClip.simTick;nextClip.position+=1./60.;
        const auto nextFrame=native->accept(advanceAction(*state,native->view(),attach?Phase::Attached:Phase::Approach,false,nextClip,*native,
            [&](const ClipSample&,const ClipSample&,const Decision&,Vec2& v){v=velocity;return true;}));
        CHECK(nextFrame);
        auto stale=*nextFrame;stale.drive->poi=beginFrame->drive->poi;
        CHECK(!D::validAcceptedTraversal(stale,p1,nextClip.simTick));
        const auto apState=ap.receipt()->members.front().action;CHECK(apState&&apState->ticket.active);
        const auto apStep=prepareAP(&*apState);CHECK(apStep);
        auto apMotor=[&](const TW::NativeFrontStep& step,const ActionState& old,Vec2 vel){
            return step.accept(advanceAction(old,step.view(),attach?Phase::Attached:Phase::Approach,false,nextClip,step,
                [&](const ClipSample&,const ClipSample&,const Decision&,Vec2& v){v=vel;return true;}));
        };
        const auto predicted=apMotor(*apStep,*apState,velocity);
        CHECK(predicted&&predicted->drive&&nextFrame->drive);
        if(!(*predicted==*nextFrame)){
            const auto& x=*predicted->drive;const auto& y=*nextFrame->drive;
            std::cerr.precision(17);
            std::cerr<<"DIFF tick="<<tick<<" action="<<D::sameAction(predicted->state,nextFrame->state)<<" proof="<<(x.poi==y.poi)
              <<" anchor="<<x.command.anchor.x<<","<<x.command.anchor.z<<","<<x.command.anchor.vx<<","<<x.command.anchor.vz
              <<" host="<<y.command.anchor.x<<","<<y.command.anchor.z<<","<<y.command.anchor.vx<<","<<y.command.anchor.vz
              <<" receipt="<<x.command.receipt<<","<<y.command.receipt<<" local="<<x.localAnchor.x<<","<<y.localAnchor.x<<std::endl;
        }
        // Independently restored solver state is not necessarily byte-exact
        // with the continuously stepped authority. Require exact identity,
        // valid proof and bounded pose/velocity difference, not fake equality.
        CHECK(D::sameAction(predicted->state,nextFrame->state)&&predicted->drive->poi==nextFrame->drive->poi);
        const auto& pa=predicted->drive->command.anchor;const auto& ha=nextFrame->drive->command.anchor;
        CHECK(std::hypot(pa.x-ha.x,pa.z-ha.z)<.5&&std::hypot(pa.vx-ha.vx,pa.vz-ha.vz)<10.);
        const bool divergence=attach&&attachedTicks==2&&!corrected;
        if(divergence){
            const auto other=apMotor(*apStep,*apState,{0,150.});CHECK(other&&*other!=*predicted);
            CHECK(ap.advance({p1,0,0,false,*other},roster,installed));
            const auto spec=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);CHECK(spec);
            CHECK(ap.restoreLocal(packet->seed.frame,p->geometry,roster,installed));
            const auto restoredState=ap.receipt()->members.front().action;CHECK(restoredState);
            const auto restored=prepareAP(&*restoredState);CHECK(restored);
            const auto again=apMotor(*restored,*restoredState,{0,150.});CHECK(again&&*again==*other);
            CHECK(ap.advance({p1,0,0,false,*again},roster,installed));
            const auto replay=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);
            CHECK(replay&&*replay==*spec);replayed=true;
            submit(*nextFrame);
            const auto actual=capture();CHECK(actual);
            const auto bytes=W::encode(*actual,W::Profile::Legacy,tp,Mode);CHECK(bytes&&*bytes!=*spec);
            const auto receive=ap.receive(*bytes,roster,installed);
            CHECK(receive==C::Receive::Reseeded||receive==C::Receive::Restored);
            CHECK(ap.receipt()->members.front().action&&ap.receipt()->members.front().action->ticket.active);
            const auto after=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);
            CHECK(after&&*after==*bytes);corrected=true;
        }else{
            CHECK(ap.advance({p1,0,0,false,*predicted},roster,installed));
            submit(*nextFrame);
        }
        CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
        CHECK(ap.receipt()->members.front().action&&ap.receipt()->members.front().action->ticket.active);
        CHECK(D::sameAction(*world.traversalAction(p1),*ap.receipt()->members.front().action));
        for(auto k:{p1,crate.key}){
            const auto x=std::find_if(ap.receipt()->bodies.begin(),ap.receipt()->bodies.end(),[&](const auto& y){return y.key==k;});
            CHECK(x!=ap.receipt()->bodies.end());
            const auto y=world.pose(k);
            CHECK(std::hypot(x->pose.p.x-y.p.x,x->pose.p.z-y.p.z)<.5);
        }
        if(!divergence&&tick%4==3){
            const auto actual=capture();CHECK(actual);
            const auto bytes=W::encode(*actual,W::Profile::Legacy,tp,Mode);CHECK(bytes);
            const auto receive=ap.receive(*bytes,roster,installed);
            CHECK(receive==C::Receive::Reseeded||receive==C::Receive::Restored||receive==C::Receive::Reused||receive==C::Receive::Duplicate);
            CHECK(ap.ready()&&ap.receipt()->members.front().action&&ap.receipt()->members.front().action->ticket.active);
        }
        std::cout<<"motor tick="<<tick<<" error="<<error<<" attached="<<attach<<" active="<<
            (world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active)<<"\\n";
        CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
        if(attach)++attachedTicks;
    }
    CHECK(attachedTicks==6&&corrected&&replayed);
    const auto afterPawn=world.pose(p1),afterCrate=world.pose(crate.key);
    CHECK(std::hypot(afterPawn.p.x-initialPawn.p.x,afterPawn.p.z-initialPawn.p.z)>.1);
    CHECK(std::hypot(afterCrate.p.x-initialCrate.p.x,afterCrate.p.z-initialCrate.p.z)>.001||
          std::abs(afterCrate.angle-initialCrate.angle)>.0001||
          std::hypot(afterCrate.v.x-initialCrate.v.x,afterCrate.v.z-initialCrate.v.z)>.1);
    const auto activeState=world.traversalAction(p1);CHECK(activeState&&activeState->ticket.phase==Phase::Attached);
    // Actual portable field owner mutation during Attached. Never modify a
    // production save, nor the historical refused runtime operation.
    const auto beforeCutover=capture();CHECK(beforeCutover);
    const auto current=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    const auto continuing=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*beforeCutover,roster,1,p1,current,coverage,&*activeState,bind);
    CHECK(continuing);
    auto nextClip=activeState->clip;++nextClip.simTick;nextClip.position+=1./60.;
    const auto next=continuing->accept(advanceAction(*activeState,continuing->view(),Phase::Attached,false,nextClip,*continuing,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& v){v={0,0};return true;}));CHECK(next);
    const auto address=A::addressFromLocalCm(b->finalRoot->config(),b->id.content.origin,5.,25.);
    CHECK(address);const auto chunk=b->finalRoot->chunks().find(address->chunk);CHECK(chunk!=b->finalRoot->chunks().end());
    const auto material=chunk->second->at(address->x,address->z);
    CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
    J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,chunk->second->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,*next})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    events.clear();const auto changed=runtime.step(clock.nextNative(),events);
    CHECK(changed.stepped&&changed.committed&&runtime.healthy()&&runtime.bundle()->bound->id.content.nextTx==2);
    CHECK(!world.traversalAction(p1));CHECK(world.bindingValid(crate.key));
    CHECK(runtime.pump()==J::Code::Ok);
    const auto newBound=runtime.bundle()->bound;const auto newClosure=C::GeometryClosure::deriveVerified(newBound,*active);CHECK(newClosure);
    ledger.terrain=*runtime.nativeCommittedKeys();
    const auto nextPacket=capture();CHECK(nextPacket);
    const auto bytes=W::encode(*nextPacket,W::Profile::Legacy,tp,Mode);CHECK(bytes);
    CHECK(ap.receive(*bytes,roster,installed)==C::Receive::WaitingGeometry&&!ap.ready());
    C::InstalledField installed2{newClosure,newBound->finalRoot,newBound,C::FieldInstall::Delta};
    CHECK(ap.receive(*bytes,roster,installed2)==C::Receive::Reseeded);
    CHECK(ap.ready()&&ap.receipt()->frame==nextPacket->seed.frame&&!ap.receipt()->members.front().action);
    CHECK(!ap.restoreLocal(offer.start,p->geometry,roster,installed2));
    CHECK(ap.advance({p1,0,0,false},roster,installed2));
    std::cout<<"NEW CP446 native POI grip reaction + AP correction/replay + active TX2 retirement profile="<<side<<" pawnDelta="<<
       std::hypot(afterPawn.p.x-initialPawn.p.x,afterPawn.p.z-initialPawn.p.z)<<" crateDelta="<<
       std::hypot(afterCrate.p.x-initialCrate.p.x,afterCrate.p.z-initialCrate.p.z)<<" crateAngle="<<afterCrate.angle-initialCrate.angle<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused physical fixture checks\n";
}
