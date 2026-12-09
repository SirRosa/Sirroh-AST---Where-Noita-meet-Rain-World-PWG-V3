#include "WorldField/Traversal/NativeMovingTraversal32.h"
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
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,9,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    if(dense){
        auto k=F::Key{0,0};const auto it=chunks.find(k);CHECK(it!=chunks.end());
        std::vector<F::MaterialId> cells(size_t(side)*side);
        const int cm=int(cfg.cellCmNumerator);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=x*cm,zz=z*cm;
            const bool extra=xx>=200&&xx<1000&&zz>=800&&zz<1200&&xx%100<40&&zz%100<40;
            cells[size_t(z)*side+x]=extra?7:it->second->at(uint16_t(x),uint16_t(z));
        }
        auto ch=F::Chunk::create({k,9,1},side,std::move(cells),*reg);CHECK(ch);
        chunks[k]=std::move(ch);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(world.capsule(p1,{-585,160},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    const auto admission=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(admission);
    CHECK(admission->objects.size()==2);
    auto wrongRoster=roster;wrongRoster[1].capsule.id=5;
    CHECK(!C::authoredNativeBodyAdmission32(17,9,wrongRoster));
    for(const auto& spec:C::AuthoredNativeBoxes32)
        CHECK(world.box({9,spec.id},spec.center,spec.half,spec.mass,false,.25f));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    CHECK(runtime.begin(9,9,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.bundle());
    D::topology::Registry ledger;ledger.bodies={p1,p2};
    for(const auto& o:admission->objects){ledger.bodies.push_back(o.owner.key);ledger.objectOwners.push_back(o.owner);}
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto p=runtime.capture(ledger,1,Mode);CHECK(p);
    namespace TW=C::traversalwire;
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.01};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=p->seed.frame+1;offer.expires=offer.start+300;
    offer.definition=189;offer.definitionRevision=10;offer.asset=94;offer.assetRevision=11;offer.profile=6;
    offer.initial=C::TerrainStartClip{1,0.,1.};
    C::NativeActionTarget32 t;t.activation=b->id;t.ref=inventory->front().ref;t.ref.parameter=1.;
    t.body=inventory->front().body;t.shapeRevision=1;t.capabilities=1;
    const auto local=moving->support(t.ref,moving->view);CHECK(local);t.localAnchor=local->second;offer.nativeFront=t;
    TW::Definition def;auto& a=def.action;
    a.id=offer.definition;a.revision=offer.definitionRevision;a.asset=offer.asset;a.assetRevision=offer.assetRevision;a.profile=offer.profile;
    a.length=1.;a.velocitySpace=RootVelocitySpace::World;
    a.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};a.supportRoles.fill(Role::Front);
    a.gripOffsets[0]={60,-60};a.gripOffsets[1]={60,-60};
    a.limits[0]={600.,235440.,20.,12.};a.limits[1]=a.limits[0];
    const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
    CHECK(N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,1)==std::optional<int>(0));
    CHECK(!N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,-1));
    // Independent fixture of the same actual native body with a different
    // initial rotation. The world-down foot probe is now outside its top
    // corner: the correct native AST row is Free (95), not Braced (94).
    auto angled=*p;
    auto rotated=std::find_if(angled.seed.bodies.begin(),angled.seed.bodies.end(),[&](const auto& x){return x.key==t.body;});
    CHECK(rotated!=angled.seed.bodies.end());rotated->pose.angle=-.08f;
    const auto angledDomain=D::topology::FrozenDomain::fromAuthority(angled.seed);CHECK(angledDomain);
    const auto angledBinding=[&](D::Key k){return angledDomain->binding(k);};
    angled.seed=angledDomain->receipt();
    const auto angledField=N::seedField({b,N::stampOf(b),angled.seed.frame},b,angled.seed,p1,scope,cap,coverage,
        [](const F::Material& x){return uint64_t(x.traversal);},angledBinding);
    const auto angledMoving=N::movingFrame(angledField,angled.seed,p1,coverage,*inventory,true,angledBinding);
    CHECK(angledMoving);
    CHECK(N::nativeCatchStyle(angledField,*angledMoving,t,cap.halfHeightCm,1)==std::optional<int>(1));
    auto freeOffer=offer;freeOffer.asset=95;freeOffer.definition=191;
    auto freeDef=def;freeDef.action.asset=95;freeDef.action.id=191;
    CHECK(!TW::NativeFrontWitness::prove(freeOffer,freeDef,*closure,*admission,*p,roster,1,frame,coverage,[&](D::Key k){return world.bindingValid(k);}));
    CHECK(!TW::NativeFrontWitness::prove(offer,def,*closure,*admission,angled,roster,1,angledField,coverage,angledBinding));
    CHECK(TW::NativeFrontWitness::prove(freeOffer,freeDef,*closure,*admission,angled,roster,1,angledField,coverage,angledBinding));
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,angled,roster,1,p1,angledField,coverage,nullptr,angledBinding));
    const auto freeStep=TW::NativeFrontStep::prepare(freeOffer,freeDef,*closure,*admission,angled,roster,1,p1,angledField,coverage,nullptr,angledBinding);
    CHECK(freeStep);
    const ClipSample freeClip{scope,freeOffer.sequence,95,freeOffer.assetRevision,1,0,freeOffer.start,0.,1.,1.,0.,ClipPhase::Playing};
    const auto freeCommand=freeStep->accept(beginAction(freeStep->plan(),freeStep->definition(),freeClip,freeStep->view(),*freeStep));
    CHECK(freeCommand);
    TW::Dependencies freeIndex(Mode);
    const auto freeWitness=TW::NativeFrontWitness::prove(freeOffer,freeDef,*closure,*admission,angled,roster,1,angledField,coverage,angledBinding);
    const auto freeBytes=TW::encode(freeOffer,Mode);CHECK(freeWitness&&freeBytes);
    CHECK(freeIndex.admit(*freeBytes,roster,*closure,freeDef,&*freeWitness)==TW::Admission::Accepted);
    const auto freeResolver=[&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return freeIndex.resolve(g,m,tick,action);};
    C::ClientDomain rotatedAP(1,{},W::Profile::Legacy,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,Mode,freeResolver,std::make_shared<const C::ObjectAdmission>(*admission));
    C::InstalledField rotatedInstalled{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
    const auto rotatedBytes=W::encode(angled,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(rotatedBytes);
    CHECK(rotatedAP.receive(*rotatedBytes,roster,rotatedInstalled)==C::Receive::Reseeded);
    const auto rotatedBinding=[&](D::Key k){return rotatedAP.supportBinding(k,roster,rotatedInstalled);};
    const auto* rotatedSeed=rotatedAP.gameplay(roster,rotatedInstalled);CHECK(rotatedSeed);
    const auto rotatedField=N::seedField({b,N::stampOf(b),rotatedSeed->frame},b,*rotatedSeed,p1,scope,cap,coverage,
        [](const F::Material& x){return uint64_t(x.traversal);},rotatedBinding);
    const auto rotatedFrame=TW::NativeFrontStep::prepare(freeOffer,freeDef,*closure,*admission,{angled.geometry,*rotatedSeed,{}},roster,1,p1,rotatedField,coverage,nullptr,rotatedBinding);
    CHECK(rotatedFrame);
    const auto rotatedCommand=rotatedFrame->accept(beginAction(rotatedFrame->plan(),rotatedFrame->definition(),freeClip,rotatedFrame->view(),*rotatedFrame));
    CHECK(rotatedCommand&&*rotatedCommand==*freeCommand);
    CHECK(rotatedAP.advance({p1,0,0,false,*rotatedCommand},roster,rotatedInstalled));
    CHECK(angledDomain->step(freeOffer.start,{{p1,0,0,false,*freeCommand},{p2,0,0,false}}));
    const auto expectedRotated=W::encode({angled.geometry,angledDomain->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    const auto actualRotated=W::encode({angled.geometry,*rotatedAP.receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(expectedRotated&&actualRotated&&*expectedRotated==*actualRotated);
    CHECK(rotatedAP.confirmExact(*expectedRotated,roster,rotatedInstalled));

    CHECK(angledDomain->receipt().members.front().action&&angledDomain->receipt().members.front().action->ticket.active);
    // The historical ACK fixture at z=160 is outside the actual ingress
    // probe. It may not be promoted to a local graph route candidate.
    const auto tooFar=TW::NativeCatchGraph::build(def,*closure,*admission,*p,roster,1,frame,coverage,[&](D::Key k){return world.bindingValid(k);});
    CHECK(tooFar&&tooFar->nodes().size()==1&&tooFar->edges().empty());
    // Actual independently reconstructed native bodies, airborne sample
    // inside the original query envelope. Two distinct capability rows
    // (fixture AST metadata, not resolution or a claimed live capture).
    auto graphPacket=*p;
    auto graphPawn=std::find_if(graphPacket.seed.bodies.begin(),graphPacket.seed.bodies.end(),[&](const auto& x){return x.key==p1;});
    CHECK(graphPawn!=graphPacket.seed.bodies.end());graphPawn->pose.p.z=190.f;
    auto graphDomain=D::topology::FrozenDomain::fromAuthority(graphPacket.seed);CHECK(graphDomain);
    graphPacket.seed=graphDomain->receipt();
    const auto graphBinding=[&](D::Key k){return graphDomain->binding(k);};
    const auto graphField=N::seedField({b,N::stampOf(b),graphPacket.seed.frame},b,graphPacket.seed,p1,scope,cap,coverage,
        [](const F::Material& x){return uint64_t(x.traversal);},graphBinding);
    const auto graph=TW::NativeCatchGraph::build(def,*closure,*admission,graphPacket,roster,1,graphField,coverage,graphBinding);
    CHECK(graph&&graph->profile()==6&&graph->nodes().size()==2&&graph->edges().size()==1);
    CHECK(graph->nodes()[0].kind==TW::NativeCatchGraph::Kind::Air&&graph->nodes()[1].kind==TW::NativeCatchGraph::Kind::Hang);
    CHECK(graph->edges()[0].from==0&&graph->edges()[0].to==1&&!graph->edges()[0].dependencies.empty());
    CHECK(graph->freshness(0,*closure,*admission,graphPacket,roster,1,graphField)==GraphFreshness::Current);
    CHECK(graph->witness(0,offer,*closure,*admission,graphPacket,roster,1,graphField,coverage,graphBinding));
    CHECK(!graph->witness(1,offer,*closure,*admission,graphPacket,roster,1,graphField,coverage,graphBinding));
    auto forged=offer;forged.nativeFront->localAnchor.x+=1.;
    CHECK(!graph->witness(0,forged,*closure,*admission,graphPacket,roster,1,graphField,coverage,graphBinding));
    CHECK(!graph->witness(0,offer,*closure,*admission,graphPacket,roster,1,graphField,coverage,
        [&](D::Key k){return k!=t.body&&graphBinding(k);}));
    auto movedGraphPacket=graphPacket;
    auto movedGraphBody=std::find_if(movedGraphPacket.seed.bodies.begin(),movedGraphPacket.seed.bodies.end(),[&](const auto& x){return x.key==t.body;});
    CHECK(movedGraphBody!=movedGraphPacket.seed.bodies.end());movedGraphBody->pose.angle=-.08f;
    const auto graphFreeDomain=D::topology::FrozenDomain::fromAuthority(movedGraphPacket.seed);CHECK(graphFreeDomain);
    movedGraphPacket.seed=graphFreeDomain->receipt();
    const auto graphFreeBinding=[&](D::Key k){return graphFreeDomain->binding(k);};
    CHECK(graph->freshness(0,*closure,*admission,movedGraphPacket,roster,1,graphField)==GraphFreshness::NeedsRecheck);
    CHECK(!graph->witness(0,offer,*closure,*admission,movedGraphPacket,roster,1,graphField,coverage,graphFreeBinding));
    auto graphFreeDef=freeDef;graphFreeDef.action.profile=7;
    auto graphFreeOffer=freeOffer;graphFreeOffer.profile=7;
    const CapsuleProfile capFree{7,30,86,.01};
    const auto graphFreeField=N::seedField({b,N::stampOf(b),movedGraphPacket.seed.frame},b,movedGraphPacket.seed,p1,scope,capFree,coverage,
        [](const F::Material& x){return uint64_t(x.traversal);},graphFreeBinding);
    const auto graphFree=TW::NativeCatchGraph::build(graphFreeDef,*closure,*admission,movedGraphPacket,roster,1,graphFreeField,coverage,graphFreeBinding);
    CHECK(graphFree&&graphFree->profile()==7&&graphFree->nodes().size()==2&&graphFree->edges().size()==1);
    CHECK(!TW::NativeCatchGraph::build(def,*closure,*admission,movedGraphPacket,roster,1,graphFreeField,coverage,graphFreeBinding));
    CHECK(graphFree->witness(0,graphFreeOffer,*closure,*admission,movedGraphPacket,roster,1,graphFreeField,coverage,graphFreeBinding));
    CHECK(!graphFree->witness(0,offer,*closure,*admission,movedGraphPacket,roster,1,graphFreeField,coverage,graphFreeBinding));
    CHECK(graphFree->freshness(0,*closure,*admission,movedGraphPacket,roster,1,graphField)==GraphFreshness::Unavailable);
    // Consume each actual graph edge through the existing canonical
    // dependency index, same motor provider and native Box2D step.
    auto consumeGraph=[&](const TW::NativeCatchGraph& g,const C::TerrainActionDependency& offerValue,const TW::Definition& rowValue,
            const W::Packet& packetValue,const N::FieldFrame& fieldValue,const std::function<bool(D::Key)>& bindValue,D::topology::FrozenDomain& domain){
        const auto w=g.witness(0,offerValue,*closure,*admission,packetValue,roster,1,fieldValue,coverage,bindValue);CHECK(w);
        const auto encoded=TW::encode(offerValue,Mode);CHECK(encoded);
        TW::Dependencies graphIndex(Mode);
        CHECK(graphIndex.admit(*encoded,roster,*closure,rowValue,&*w)==TW::Admission::Accepted);
        const auto preparedGraph=TW::NativeFrontStep::prepare(offerValue,rowValue,*closure,*admission,packetValue,roster,1,p1,fieldValue,coverage,nullptr,bindValue);
        CHECK(preparedGraph);
        const ClipSample clip{scope,offerValue.sequence,offerValue.asset,offerValue.assetRevision,1,0,offerValue.start,0.,1.,1.,0.,ClipPhase::Playing};
        const auto acceptedGraph=preparedGraph->accept(beginAction(preparedGraph->plan(),preparedGraph->definition(),clip,preparedGraph->view(),*preparedGraph));
        CHECK(acceptedGraph);
        const auto decoded=W::hydrateAction(packetValue.geometry,packetValue.seed.members.front(),offerValue.start,
            W::actionStamp(acceptedGraph->state),[&](const W::GeometryStamp& geometry,const D::topology::Member& member,uint64_t tick,const W::ActionStamp& action){
                return graphIndex.resolve(geometry,member,tick,action);
            });
        CHECK(decoded&&D::sameAction(*decoded,acceptedGraph->state));
        CHECK(domain.step(offerValue.start,{{p1,0,0,false,*acceptedGraph},{p2,0,0,false}}));
        CHECK(domain.receipt().members.front().action&&domain.receipt().members.front().action->ticket.active);
        const CapsuleProfile capsule{offerValue.profile,30,86,.01};
        const W::Packet current{packetValue.geometry,domain.receipt(),{}};
        const auto currentField=N::seedField({b,N::stampOf(b),current.seed.frame},b,current.seed,p1,scope,capsule,coverage,
            [](const F::Material& x){return uint64_t(x.traversal);},bindValue);
        CHECK(g.freshness(0,*closure,*admission,current,roster,1,currentField)==GraphFreshness::NeedsRecheck);
        CHECK(!g.witness(0,offerValue,*closure,*admission,current,roster,1,currentField,coverage,bindValue));
    };
    consumeGraph(*graph,offer,def,graphPacket,graphField,graphBinding,*graphDomain);
    consumeGraph(*graphFree,graphFreeOffer,graphFreeDef,movedGraphPacket,graphFreeField,graphFreeBinding,*graphFreeDomain);

    const auto bytes=TW::encode(offer,Mode);CHECK(bytes);
    TW::Dependencies legacy;
    TW::Dependencies index(Mode);
    CHECK(legacy.receiptMode()==W::TraversalReceipt::Version1&&index.receiptMode()==Mode);
    CHECK(legacy.admit(*bytes,roster,*closure,def)==TW::Admission::Rejected);
    CHECK(index.admit(*bytes,roster,*closure,def)==TW::Admission::Rejected);
    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);CHECK(witness);
    // Build the fixture's accepted action through the real immutable index.
    CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto member=p->seed.members.front();
    W::ActionStamp stamp{offer.sequence,offer.start,offer.expires,offer.definition,offer.definitionRevision,offer.asset,offer.assetRevision,offer.profile,1,0,0.,1.,0.,Phase::Approach,0,ClipPhase::Playing,true,false};
    const auto hydrated=W::hydrateAction(p->geometry,member,offer.start,stamp,
        [&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(g,m,tick,action);});
    CHECK(hydrated);
    const auto center=frame.capsuleCenter;
    const FeatureCoverage localCoverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
    std::vector<double> viewUs,motorUs;
    const auto mat=[](const F::Material& x){return x.solid?uint64_t(x.traversal):0;};
    for(int trial=0;trial<100;++trial){
        auto start=std::chrono::steady_clock::now();
        auto f=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,localCoverage,mat);
        auto v=N::movingFrame(f,p->seed,p1,localCoverage,*inventory,true,binding);
        auto end=std::chrono::steady_clock::now();CHECK(v);
        viewUs.push_back(std::chrono::duration<double,std::micro>(end-start).count());
        start=std::chrono::steady_clock::now();
        auto ff=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,localCoverage,mat);
        auto measuredStep=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,ff,localCoverage,nullptr,binding);
        end=std::chrono::steady_clock::now();CHECK(measuredStep);
        motorUs.push_back(std::chrono::duration<double,std::micro>(end-start).count());
    }
    std::sort(viewUs.begin(),viewUs.end());std::sort(motorUs.begin(),motorUs.end());
    std::cout<<"NP10_COST profile="<<side<<" dense="<<dense<<" segments="<<p->seed.segments.size()
        <<" bodies="<<p->seed.bodies.size()<<" shape_comparisons="<<moving->terrainIndexComparisons
        <<" view_p95_us="<<viewUs[94]<<" full_prepare_p95_us="<<motorUs[94]<<"\n";
    const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,binding);
    CHECK(prepared);
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p2,frame,coverage,nullptr,binding));
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,&*hydrated,binding));
    auto wrongFrame=frame;wrongFrame.capsuleCenter.x+=1.;
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,wrongFrame,coverage,nullptr,binding));
    const auto begin=beginAction(prepared->plan(),prepared->definition(),hydrated->clip,prepared->view(),*prepared);
    const auto accepted=prepared->accept(begin);CHECK(accepted);
    auto motor=*accepted;
    const auto tp=W::transport::Profile::Scaled;
    const auto resolver=[&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(g,m,tick,action);};
    C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
    const auto contract=std::make_shared<const C::ObjectAdmission>(*admission);
    C::ClientDomain ap(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,Mode,Mode,resolver,contract);
    C::ClientDomain peer(2,{},W::Profile::Legacy,W::Profile::Legacy,tp,Mode,Mode,resolver,contract);
    const auto initialBytes=W::encode(*p,W::Profile::Legacy,tp,Mode);CHECK(initialBytes);
    CHECK(ap.receive(*initialBytes,roster,installed)==C::Receive::Reseeded);
    const auto peerInitial=runtime.capture(ledger,2,Mode);CHECK(peerInitial);
    const auto peerBytes=W::encode(*peerInitial,W::Profile::Legacy,tp,Mode);CHECK(peerBytes);
    CHECK(peer.receive(*peerBytes,roster,installed)==C::Receive::Reseeded);
    const auto apBinding=[&](D::Key k){return ap.supportBinding(k,roster,installed);};
    auto prepareAP=[&](const ActionState* old){
        const auto* seed=ap.gameplay(roster,installed);
        if(!seed)return std::optional<TW::NativeFrontStep>{};
        const auto field=N::seedField({b,N::stampOf(b),seed->frame},b,*seed,p1,scope,cap,coverage,
            [](const F::Material& x){return uint64_t(x.traversal);},apBinding);
        return TW::NativeFrontStep::prepare(offer,def,*closure,*admission,{p->geometry,*seed,{}},roster,1,p1,field,coverage,old,apBinding);
    };
    const auto apFrame=prepareAP(nullptr);CHECK(apFrame);
    const auto apMotor=apFrame->accept(beginAction(apFrame->plan(),apFrame->definition(),hydrated->clip,apFrame->view(),*apFrame));
    CHECK(apMotor&&*apMotor==motor);
    CHECK(ap.advance({p1,0,0,false,*apMotor},roster,installed));
    CHECK(ap.receipt()&&ap.receipt()->members.front().action&&ap.receipt()->members.front().action->ticket.active);

    CHECK(D::validAcceptedTraversal(motor,p1,offer.start));
    auto badDrive=begin;badDrive.drive.command.anchor.x+=1.;
    CHECK(!prepared->accept(badDrive));
    auto badView=prepared->view();++badView.tick;
    CHECK(prepared->resolve(t.ref,badView).status!=Availability::Valid);
    // The test directly injects an accepted domain fixture input, not UE/AST gameplay.
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,motor})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    auto started=runtime.step(clock.nextNative(),events);
    CHECK(started.stepped&&!started.committed&&world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
    const auto old=*world.traversalAction(p1);
    CHECK(D::sameAction(old,*ap.receipt()->members.front().action));
    for(auto k:{p1,t.body}){
        const auto predicted=std::find_if(ap.receipt()->bodies.begin(),ap.receipt()->bodies.end(),[&](const auto& x){return x.key==k;});
        CHECK(predicted!=ap.receipt()->bodies.end());
        const auto actual=world.pose(k);
        CHECK(std::hypot(actual.p.x-predicted->pose.p.x,actual.p.z-predicted->pose.p.z)<.1);
    }

    auto captureVisual=[&](){
        for(auto& m:ledger.members){
            const auto used=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& u){return u.input.pawn==m.capsule;});
            if(used==clock.lastUsed().end())return std::optional<W::Packet>{};
            m.last=used->input;m.lastCommand=used->missing?0:clock.tick();
        }
        return runtime.capture(ledger,1,Mode);
    };
    const auto visualPacket=captureVisual();CHECK(visualPacket);
    const auto peerActive=runtime.capture(ledger,2,Mode);CHECK(peerActive);
    const auto peerActiveBytes=W::encode(*peerActive,W::Profile::Legacy,tp,Mode);CHECK(peerActiveBytes);
    CHECK(peer.receive(*peerActiveBytes,roster,installed)==C::Receive::Reseeded);
    CHECK(!peer.advance({p2,0,0,false},roster,installed));
    CHECK(peer.ready()&&peer.receipt()->frame==offer.start);
    // Speculate a continuation from exact local history; a missing active
    // motor must never be treated as ordinary locomotion.
    CHECK(!ap.advance({p1,0,0,false},roster,installed));
    auto speculate=[&](){
        const auto old=*ap.receipt()->members.front().action;
        const auto step=prepareAP(&old);
        if(!step)return false;
        auto clip=old.clip;++clip.simTick;clip.position+=1./60.;
        const auto frame=step->accept(advanceAction(old,step->view(),Phase::Approach,false,clip,*step,
            [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;}));
        return frame&&ap.advance({p1,0,0,false,*frame},roster,installed);
    };
    CHECK(speculate());
    const auto predicted=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);CHECK(predicted);
    std::cout<<"NP10_HISTORY profile="<<side<<" dense="<<dense<<" speculative_frames="<<ap.frames()<<" bytes="<<ap.historyBytes()<<"\n";
    CHECK(ap.restoreLocal(offer.start,p->geometry,roster,installed));
    CHECK(speculate());
    const auto replay=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);CHECK(replay&&*replay==*predicted);
    const auto initialAuthority=W::encode(*visualPacket,W::Profile::Legacy,tp,Mode);CHECK(initialAuthority);
    const auto correction=ap.receive(*initialAuthority,roster,installed);
    CHECK(correction==C::Receive::Restored||correction==C::Receive::Reseeded);
    CHECK(ap.receipt()->frame==offer.start);
    CHECK(D::sameAction(*ap.receipt()->members.front().action,old));

    const auto activeField=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    const auto continuation=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*visualPacket,roster,1,p1,activeField,coverage,&old,binding);
    CHECK(continuation);
    auto staleOld=old;staleOld.clip.position+=.01;
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*visualPacket,roster,1,p1,activeField,coverage,&staleOld,binding));
    CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*visualPacket,roster,1,p1,activeField,coverage,nullptr,binding));
    auto nextClip=old.clip;++nextClip.simTick;nextClip.position+=1./60.;
    const auto nextStep=advanceAction(old,continuation->view(),Phase::Approach,false,nextClip,*continuation,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;});
    const auto nextAccepted=continuation->accept(nextStep);CHECK(nextAccepted);

    const auto anchor=TW::nativeFrontVisualAnchor(offer,def,old,*closure,*admission,*visualPacket,roster,1,binding);
    CHECK(anchor);
    const auto point=b2Body_GetWorldPoint(world.nativeBody(t.body),D::meters({float(t.localAnchor.x),float(t.localAnchor.z)}));
    CHECK(std::hypot(anchor->x-point.x*100.,anchor->z-point.y*100.)<.001);
    auto wrongOffer=offer;++wrongOffer.sequence;
    CHECK(!TW::nativeFrontVisualAnchor(wrongOffer,def,old,*closure,*admission,*visualPacket,roster,1,binding));
    auto wrongAction=old;++wrongAction.clip.simTick;
    CHECK(!TW::nativeFrontVisualAnchor(offer,def,wrongAction,*closure,*admission,*visualPacket,roster,1,binding));
    CHECK(!TW::nativeFrontVisualAnchor(offer,def,old,*closure,*admission,*visualPacket,roster,2,binding));
    CHECK(!TW::nativeFrontVisualAnchor(offer,def,old,*closure,*admission,*visualPacket,roster,1,
        [&](D::Key k){return k!=t.body&&binding(k);}));
    auto wrongLocal=offer;wrongLocal.nativeFront->localAnchor.x+=1.;
    CHECK(!TW::nativeFrontVisualAnchor(wrongLocal,def,old,*closure,*admission,*visualPacket,roster,1,binding));
    auto terminal=old;terminal.ticket.active=false;
    CHECK(!TW::nativeFrontVisualAnchor(offer,def,terminal,*closure,*admission,*visualPacket,roster,1,binding));
    // Same sequence, same frame, different independently admitted pose:
    // visual correction must recompute from the receipt, not a cached anchor.
    auto corrected=*visualPacket;
    auto body=std::find_if(corrected.seed.bodies.begin(),corrected.seed.bodies.end(),[&](const auto& x){return x.key==t.body;});
    CHECK(body!=corrected.seed.bodies.end());body->pose.p.x+=3.f;body->pose.angle+=.01f;
    const auto correctedAnchor=TW::nativeFrontVisualAnchor(offer,def,old,*closure,*admission,corrected,roster,1,binding);
    CHECK(correctedAnchor&&std::hypot(correctedAnchor->x-anchor->x,correctedAnchor->z-anchor->z)>.1);
    CHECK(correctedAnchor->nz!=anchor->nz);

    // Real authority input differs from speculation. Correct from the
    // actual solver receipt, then continue from its exact hydrated history.
    CHECK(speculate());
    auto actualClip=old.clip;++actualClip.simTick;actualClip.position+=1./60.;
    const auto changedInput=continuation->accept(advanceAction(old,continuation->view(),Phase::Approach,false,actualClip,*continuation,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={180,0};return true;}));
    CHECK(changedInput&&clock.submit(clock.nextNative(),{p1,0,0,false,*changedInput})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    auto authoritativeStep=runtime.step(clock.nextNative(),events);
    CHECK(authoritativeStep.stepped&&!authoritativeStep.committed);
    const auto authorityPacket=captureVisual();CHECK(authorityPacket);
    const auto authorityBytes=W::encode(*authorityPacket,W::Profile::Legacy,tp,Mode);CHECK(authorityBytes);
    CHECK(*authorityBytes!=*predicted);
    CHECK(ap.receive(*authorityBytes,roster,installed)==C::Receive::Reseeded);
    CHECK(ap.receipt()->frame==authorityPacket->seed.frame);
    CHECK(ap.receipt()->members.front().action&&ap.receipt()->members.front().action->ticket.active);
    const auto exactCorrection=W::encode({p->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,Mode);
    CHECK(exactCorrection&&*exactCorrection==*authorityBytes);
    const auto actualOld=*world.traversalAction(p1);
    const auto field2=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    const auto authorityFrame=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*authorityPacket,roster,1,p1,field2,coverage,&actualOld,binding);
    const auto clientFrame=prepareAP(&*ap.receipt()->members.front().action);
    CHECK(authorityFrame&&clientFrame);
    auto afterClip=actualOld.clip;++afterClip.simTick;afterClip.position+=1./60.;
    auto zeroRoot=[](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;};
    const auto authorityNext=authorityFrame->accept(advanceAction(actualOld,authorityFrame->view(),Phase::Approach,false,afterClip,*authorityFrame,zeroRoot));
    const auto clientNext=clientFrame->accept(advanceAction(actualOld,clientFrame->view(),Phase::Approach,false,afterClip,*clientFrame,zeroRoot));
    CHECK(authorityNext&&clientNext&&*authorityNext==*clientNext);
    CHECK(ap.advance({p1,0,0,false,*clientNext},roster,installed));
    // Exact removal of an actual floor cell, away from both capsules and boxes.
    const auto address=A::addressFromLocalCm(b->finalRoot->config(),b->id.content.origin,5.,25.);
    CHECK(address);const auto chunk=b->finalRoot->chunks().find(address->chunk);CHECK(chunk!=b->finalRoot->chunks().end());
    const auto material=chunk->second->at(address->x,address->z);
    CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
    J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,chunk->second->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
    // Queue the old activation's accepted active motor at cutover and the
    // old activation's fresh pending start for the other member one tick later.
    auto next=*authorityNext;
    CHECK(D::validAcceptedTraversal(next,p1,clock.tick()+1));
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,next})==D::SubmitResult::Accepted);
    auto pendingMotor=motor;
    pendingMotor.state.ticket.plan.scope.pawn=2;pendingMotor.state.ticket.plan.startTick=clock.tick()+2;
    pendingMotor.state.ticket.lastTick=clock.tick()+2;
    pendingMotor.state.clip.scope=pendingMotor.state.ticket.plan.scope;pendingMotor.state.clip.simTick=clock.tick()+2;
    pendingMotor.drive->command.scope=pendingMotor.state.ticket.plan.scope;
    pendingMotor.drive->command.tick=clock.tick()+2;
    CHECK(D::validAcceptedTraversal(pendingMotor,p2,clock.tick()+2));
    CHECK(clock.submit(clock.nextNative()+1,{p2,0,0,false,pendingMotor})==D::SubmitResult::Accepted);
    auto changed=runtime.step(clock.nextNative(),events);
    CHECK(changed.stepped&&changed.committed&&runtime.healthy()&&runtime.bundle()->bound->id.content.nextTx==2);
    CHECK(!world.traversalAction(p1));
    CHECK(world.bindingValid(t.body));
    
    CHECK(runtime.pump()==J::Code::Ok);
    auto following=runtime.step(clock.nextNative(),events);
    CHECK(following.stepped&&runtime.healthy()&&!world.traversalAction(p2));
    CHECK(std::none_of(clock.lastUsed().begin(),clock.lastUsed().end(),[](const auto& u){return bool(u.input.traversal);}));
    CHECK(!index.canonicalStart(N::stampOf(runtime.bundle()->bound),member,offer.start));
    const auto nextBound=runtime.bundle()->bound;
    const auto nextClosure=C::GeometryClosure::deriveVerified(nextBound,*active);CHECK(nextClosure);
    ledger.terrain=*runtime.nativeCommittedKeys();
    const auto nextPacket=captureVisual();CHECK(nextPacket);
    const auto newBytes=W::encode(*nextPacket,W::Profile::Legacy,tp,Mode);CHECK(newBytes);
    const auto waiting=ap.receive(*newBytes,roster,installed);
    CHECK(waiting==C::Receive::WaitingGeometry&&!ap.ready());
    C::InstalledField installed2{nextClosure,nextBound->finalRoot,nextBound,C::FieldInstall::Delta};
    CHECK(ap.receive(*newBytes,roster,installed2)==C::Receive::Reseeded);
    CHECK(ap.ready()&&ap.receipt()->frame==nextPacket->seed.frame&&!ap.receipt()->members.front().action);
    const auto nextField=N::hostField({nextBound,N::stampOf(nextBound),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(nextField.field);
    const auto graphFreshness=graph->freshness(0,*nextClosure,*admission,*nextPacket,roster,1,nextField);
    CHECK(graphFreshness==GraphFreshness::Dirty);
    CHECK(!graph->witness(0,offer,*nextClosure,*admission,*nextPacket,roster,1,nextField,coverage,binding));
    std::cout<<"NP10_GRAPH profile="<<side<<" dense="<<dense<<" directed Braced/Free, corrected pose, tx2 dirty PASS\n";
    std::cout<<"NP10_HISTORY profile="<<side<<" dense="<<dense<<" after_cutover_frames="<<ap.frames()<<" bytes="<<ap.historyBytes()<<"\n";
    CHECK(!ap.restoreLocal(offer.start,p->geometry,roster,installed2));
    CHECK(ap.advance({p1,0,0,false},roster,installed2));

    std::cout<<"NP10 native active and queued dependency retired on actual tx2 profile="<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused cutover checks\n";
}
