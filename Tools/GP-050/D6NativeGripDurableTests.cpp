// GP050 D6: actual durable native hold cutover; synthetic clip, portable renderer.
#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/GP050/IntentQueue.h"
#include "WorldField/ScaledFixtureA.h"
#pragma warning(push)
#pragma warning(disable:4244)
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <filesystem>
#include "WorldField/J3FieldWireA.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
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
#include "Physics2D/GP020Terrain/J3GripCutover32.h"
#include "Physics2D/GP020Terrain/J3ProjectedCutover32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
namespace Q=A::f5;namespace G=pwg::gp050;
static bool pathPolicy(const Q::fs::path& p){
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
int main(int argc,char** argv){
 using namespace std::chrono;
 CHECK(argc==2);auto parent=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(parent)&&Q::fs::create_directory(parent));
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
        // Same physical clearance-relevant wall cell for both resolutions.
        // Old floor at z=25 was outside the 256/5 footprint while the
        // falling body still had 20cm clearance from its future floor.
        const auto near=A::addressFromLocalCm(cfg,{{0,0},1,2},-755.,125.);CHECK(near);
        const auto source=chunks.find(near->chunk);CHECK(source!=chunks.end());
        std::vector<F::MaterialId> local(size_t(side)*side);
        for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)
            local[size_t(z)*side+x]=source->second->at(x,z);
        local[size_t(near->z)*side+near->x]=7;
        auto nearChunk=F::Chunk::create({near->chunk,9,1},side,std::move(local),*reg);CHECK(nearChunk);
        chunks[near->chunk]=std::move(nearChunk);
    }
    auto dir=parent/(std::to_string(side)+(dense?"-near":"-far"));CHECK(Q::fs::create_directory(dir));
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();auto* fieldOwner=owner.get();
    A::j3wire::Identity id{cfg,reg,9,9,{{0,0},1,2},*active,true};CHECK(id.valid());
    Q::AsyncCommitGate durable(dir,pathPolicy,id,initial,12);
    CHECK(durable.startNew(PWGv3Persistence::Access::ServerInternal,initial)==Q::Status::Ok);
    D::World world(9);D::Key p1{9,1},p2{9,2};
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(world.capsule(p1,{-595,190},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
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
        A::scaledfixture::FixtureLimits(*active),*active,&durable);
    auto until=steady_clock::now()+seconds(60);
    auto pump=[&](){CHECK(steady_clock::now()<until);auto c=runtime.pump();CHECK(runtime.healthy()&&(c==J::Code::Ok||c==J::Code::Pending||c==J::Code::NotReady));};
    CHECK(runtime.begin(9,9,id.origin));while(!runtime.initialReady()){pump();std::this_thread::sleep_for(milliseconds(1));}
    CHECK(runtime.attach(clock));std::vector<D::Event> events;
    while(!runtime.interactive()){pump();if(runtime.initialStepReady()){auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}std::this_thread::sleep_for(milliseconds(1));}
    CHECK(runtime.bundle());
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
    a.length=10.;a.velocitySpace=RootVelocitySpace::World;
    a.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};a.supportRoles.fill(Role::Front);
    a.gripOffsets[0]={60,-60};a.gripOffsets[1]={60,-60};
    a.limits[0]={600.,235440.,20.,12.};a.limits[1]=a.limits[0];
    const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
    CHECK(N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,1)==std::optional<int>(0));
    CHECK(!N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,-1));

    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);
    const auto bytes=TW::encode(offer,Mode);CHECK(witness&&bytes);
    TW::Dependencies index(Mode);CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,binding);CHECK(prepared);
    ClipSample clip{scope,offer.sequence,offer.asset,offer.assetRevision,1,0,offer.start,0.,10.,1.,0.,ClipPhase::Playing};
    const auto motor=prepared->accept(beginAction(prepared->plan(),prepared->definition(),clip,prepared->view(),*prepared));CHECK(motor);
    auto capture=[&](bool retained=false){
        for(auto& m:ledger.members){
            const auto used=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& u){return u.input.pawn==m.capsule;});
            if(used==clock.lastUsed().end())return std::optional<W::Packet>{};
            m.last=used->input;m.lastCommand=used->missing?0:clock.tick();
        }
        ledger.terrain=*runtime.nativeCommittedKeys();
        if(retained){
            auto state=world.traversalAction(p1);CHECK(state);
            return runtime.captureRetainedNativeGrip(p1,*state,ledger,1);
        }
        return runtime.capture(ledger,1,Mode);
    };
    auto submit=[&](const D::AcceptedTraversalFrame& m){
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,m})==D::SubmitResult::Accepted);
        CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    };
    submit(*motor);CHECK(runtime.step(clock.nextNative(),events).stepped);
    auto continued=[&](const W::Packet& packet, const C::TerrainActionDependency& current,const C::GeometryClosure& geom,Phase phase){
        const auto old=world.traversalAction(p1);CHECK(old);
        const auto lease=geom.bound();
        const auto field=runtime.interactive()?N::hostField({lease,N::stampOf(lease),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);}):
            N::seedField({lease,N::stampOf(lease),world.tick()},lease,packet.seed,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);},binding);
        const auto f=TW::NativeFrontStep::prepare(current,def,geom,*admission,packet,roster,1,p1,field,coverage,&*old,binding);CHECK(f);
        auto next=old->clip;++next.simTick;next.position+=1./60.;
        const auto result=advanceAction(*old,f->view(),phase,false,next,*f,
            [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;});
        const auto accepted=f->accept(result);CHECK(accepted);return *accepted;
    };
    const auto approach=capture();CHECK(approach);
    const auto attachedMotor=continued(*approach,offer,*closure,Phase::Attached);
    const auto c0=world.pose(p1).p;const auto& ac=attachedMotor.drive->command;
    const auto rel=nativeRelativeOffset(ac.anchor,ac.gripOffset);
    std::cout<<"FIXTURE_ATTACH profile="<<side<<" dense="<<dense<<" center="<<c0.x<<","<<c0.z<<" anchor="<<ac.anchor.x<<","<<ac.anchor.z<<" error="<<std::hypot(ac.anchor.x+rel.x-c0.x,ac.anchor.z+rel.z-c0.z)<<" limit="<<ac.limits.maxGripErrorCm<<std::endl;
    submit(attachedMotor);CHECK(runtime.step(clock.nextNative(),events).stepped);

    auto held=world.traversalAction(p1);CHECK(held&&held->ticket.active&&held->ticket.phase==Phase::Attached);
    CHECK(!runtime.retainedNativeGripBundle(p1,*held)); // no CAS proof
    G::RequestIdentity<> adapter(17,9,"session-9",9);G::IntentQueue<> queue;
    G::ValidatedIntent intent;intent.key={2,"connection-2",1,1,"session-9",9};
    intent.world=17;intent.fieldEpoch=9;intent.baseTx=1;intent.acceptedTick=clock.tick();
    CHECK(adapter.bind(G::scopeOf(intent.key)));
    const double x=dense?-755.:5.,z=dense?125.:25.,cm=double(cfg.cellCmNumerator);
    auto addr=A::addressFromLocalCm(cfg,id.origin,x,z);CHECK(addr);intent.target.cell=*addr;
    intent.target.offsetXmm=uint16_t((x-std::floor(x/cm)*cm)*10.);
    intent.target.offsetZmm=uint16_t((z-std::floor(z/cm)*cm)*10.);
    auto request=adapter.admitValidated(intent,intent.key);CHECK(request.execute&&queue.push(intent,request));
    auto prep=queue.prepare(b->finalRoot,*active);CHECK(prep.code==G::RasterCode::Ready&&prep.request&&!prep.request->cells.empty());
    const auto req=request.outcome.j1;CHECK(adapter.beginDurable(G::keyOf(intent.key),req));
    auto meta=adapter.durableMetadata(G::keyOf(intent.key),req);CHECK(meta&&durable.setRequestMetadata(*meta));
    CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
    size_t called=0;
    std::optional<W::Packet> completed;
    D::terrain::NativeGripPolicy policy=[&](D::Key key,const ActionState& state,const J::BoundLease& prospective)->std::optional<D::terrain::NativeGripProof>{
        CHECK(key==p1&&held&&D::sameAction(state,*held)&&completed);++called;
        const auto target=C::GeometryClosure::deriveVerified(prospective,*active);CHECK(target);
        auto forged=offer;forged.nativeFront->localAnchor.x+=1.;
        CHECK(!TW::NativeGripCutoverProof::prove(forged,def,*closure,*target,*admission,*completed,roster,1,key,binding));
        return TW::NativeGripCutoverProof::prove(offer,def,*closure,*target,*admission,*completed,roster,1,key,binding);
    };
    D::terrain::JointStep changed;
    do{
        pump();held=world.traversalAction(p1);CHECK(held&&held->ticket.active&&held->ticket.phase==Phase::Attached);
        completed=capture();CHECK(completed);
        submit(continued(*completed,offer,*closure,Phase::Attached));
        changed=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,{},policy);
        CHECK(changed.stepped&&runtime.healthy());
        if(!changed.committed)std::this_thread::sleep_for(milliseconds(50));
    }while(!changed.committed);
    CHECK(called==1&&completed&&changed.grips.empty()&&!runtime.bundle()&&!runtime.interactive()&&durable.publicationPending());
    if(dense){
        CHECK(changed.nativeGrips.empty()&&!world.traversalAction(p1));
        CHECK(!runtime.retainedNativeGripBundle(p1,*held));
        while(!runtime.interactive()){pump();if(!runtime.interactive()){CHECK(runtime.step(clock.nextNative(),events).stepped);std::this_thread::sleep_for(milliseconds(1));}}
        auto bound=runtime.bundle()->bound;CHECK(bound->id.content.nextTx==2);
        CHECK(adapter.publish(G::keyOf(intent.key),req,fieldOwner->submit(*prep.request),bound,durable,0));
        std::cout<<"NP10 DURABLE NEAR RELEASE profile="<<side<<" PASS\n";
        continue;
    }
    CHECK(changed.nativeGrips.size()==1);
    auto action=world.traversalAction(p1);CHECK(action&&action->ticket.active);
    const auto& proof=changed.nativeGrips.front();
    auto retained=runtime.retainedNativeGripBundle(p1,*action);CHECK(retained&&retained->bound->id.content.nextTx==2&&proof.next().nativeFront->activation==retained->bound->id);
    const auto nextBound=retained->bound;const auto nextClosure=C::GeometryClosure::deriveVerified(nextBound,*active);CHECK(nextClosure);
    CHECK(!runtime.retainedNativeGripBundle(p2,*action));
    auto forged=*action;forged.ticket.plan.sequence+=1;
    CHECK(!runtime.retainedNativeGripBundle(p1,forged));
    CHECK(!runtime.captureRetainedNativeGrip(p1,*action,ledger,2));
    CHECK(!runtime.captureRetainedNativeGrip(p2,*action,ledger,1));
    CHECK(!runtime.capture(ledger,1,Mode));
    auto cut=capture(true);CHECK(cut&&cut->seed.frame==nextBound->id.activationTick);
    CHECK(cut->geometry.transaction==2&&cut->seed.members.front().action&&D::sameAction(*cut->seed.members.front().action,*action));
    constexpr auto tp=W::transport::Profile::Scaled;constexpr auto profile=W::Profile::Legacy;
    auto oldBytes=W::encode(*completed,profile,tp,Mode),newBytes=W::encode(*cut,profile,tp,Mode);CHECK(oldBytes&&newBytes);
    namespace GC=C::gripcutover;
    auto envelope=GC::encodeNative({*oldBytes,*newBytes},profile,tp,Mode);CHECK(envelope);
    auto decoded=GC::decodeNative(*envelope,profile,tp,Mode);CHECK(decoded);
    const auto raw=A::J3FieldCodec::encode(nextBound,A::j3wire::Kind::Delta,*active,true);CHECK(raw);
    auto localField=A::J3FieldCodec::decode(*raw,id,b->finalRoot,false);CHECK(localField.status==A::j3wire::Status::Ok&&localField.value);
    auto localClosure=C::GeometryClosure::deriveVerified(localField.value->bound(),*active);CHECK(localClosure);
    auto staged=GC::stageNative(*decoded,index,*closure,*localClosure,*completed,*admission,roster,1);CHECK(staged);
    auto resolver=[&](const auto& g,const auto& m,uint64_t tick,const auto& stamp){return staged->resolve(g,m,tick,stamp);};
    auto nextOffer=staged->canonicalTerrain(localClosure->stamp(),cut->seed.members.front(),cut->seed.frame,W::actionStamp(*action));
    CHECK(nextOffer&&nextOffer->nativeFront->activation==nextBound->id);
    auto hydrate=W::decode(*newBytes,profile,tp,Mode,resolver);CHECK(hydrate);
    auto frozen=D::topology::FrozenDomain::fromAuthority(hydrate->seed);CHECK(frozen);
    auto nextInput=continued(*cut,*nextOffer,*nextClosure,Phase::Attached);
    auto apBind=[&](D::Key key){return frozen->binding(key);};
    const auto apField=N::seedField({localClosure->bound(),N::stampOf(localClosure->bound()),cut->seed.frame},localClosure->bound(),frozen->receipt(),p1,scope,cap,coverage,
        [](const F::Material& m){return uint64_t(m.traversal);},apBind);
    auto apFrame=TW::NativeFrontStep::prepare(*nextOffer,def,*localClosure,*admission,*hydrate,roster,1,p1,apField,coverage,&*action,apBind);CHECK(apFrame);
    auto nextClip=action->clip;++nextClip.simTick;nextClip.position+=1./60.;
    auto replay=apFrame->accept(advanceAction(*action,apFrame->view(),Phase::Attached,false,nextClip,*apFrame,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& vel){vel={0,0};return true;}));
    CHECK(replay&&*replay==nextInput);
    submit(nextInput);CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(world.traversalAction(p1)&&runtime.retainedNativeGripBundle(p1,*world.traversalAction(p1))==retained);
    CHECK(frozen->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    auto again=D::topology::FrozenDomain::fromAuthority(hydrate->seed);CHECK(again);
    CHECK(again->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    CHECK(W::encode({cut->geometry,frozen->receipt(),{}},profile,tp,Mode)==W::encode({cut->geometry,again->receipt(),{}},profile,tp,Mode));
    while(!runtime.interactive()){
        pump();if(runtime.interactive())break;
        auto pkt=capture(true);CHECK(pkt);
        submit(continued(*pkt,*nextOffer,*nextClosure,Phase::Attached));
        CHECK(runtime.step(clock.nextNative(),events).stepped&&runtime.healthy());std::this_thread::sleep_for(milliseconds(1));
    }
    CHECK(runtime.bundle()->bound==nextBound&&world.traversalAction(p1));
    CHECK(adapter.publish(G::keyOf(intent.key),req,fieldOwner->submit(*prep.request),nextBound,durable,0));
    auto dup=adapter.admitValidated(intent,intent.key);CHECK(!dup.execute&&dup.outcome.status==G::RequestStatus::Success&&dup.outcome.activation==nextBound->id);
    std::cout<<"NP10 DURABLE RETAIN profile="<<side<<" cells="<<prep.request->cells.size()<<" tx=2 pending_gate=closed replay=exact PASS\n";
 }
 std::cout<<"PASS "<<checks<<" durable native grip checks\n";
}
