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
#include "Physics2D/GP020Terrain/J3GripCutover32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(){
 constexpr auto Mode=W::TraversalReceipt::Version2Owners;
 // Original 300-tick cases plus two deliberately SHORT synthetic lifetimes.
 // Also verify successive far edits under the same immutable grip identity.
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true})for(int expiryMode:{0,1,2,3}){
    if(dense&&expiryMode)continue; // isolate time/chain boundaries from near-edit abort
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
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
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
    if(expiryMode==1||expiryMode==2)offer.expires=offer.start+(expiryMode==1?2:4);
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

    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);
    const auto bytes=TW::encode(offer,Mode);CHECK(witness&&bytes);
    TW::Dependencies index(Mode);CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,binding);CHECK(prepared);
    ClipSample clip{scope,offer.sequence,offer.asset,offer.assetRevision,1,0,offer.start,0.,1.,1.,0.,ClipPhase::Playing};
    const auto motor=prepared->accept(beginAction(prepared->plan(),prepared->definition(),clip,prepared->view(),*prepared));CHECK(motor);
    auto capture=[&](){
        for(auto& m:ledger.members){
            const auto used=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& u){return u.input.pawn==m.capsule;});
            if(used==clock.lastUsed().end())return std::optional<W::Packet>{};
            m.last=used->input;m.lastCommand=used->missing?0:clock.tick();
        }
        ledger.terrain=*runtime.nativeCommittedKeys();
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
        const auto field=N::hostField({lease,N::stampOf(lease),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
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
    const auto completed=capture();CHECK(completed);
    const auto held=world.traversalAction(p1);CHECK(held&&held->ticket.active&&held->ticket.phase==Phase::Attached);
    D::AcceptedTraversalFrame nextMotor;
    if(expiryMode==1){
        CHECK(clock.tick()+1==offer.expires);
        const auto expiryField=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
        const char* reason=nullptr;
        CHECK(!TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*completed,roster,1,p1,expiryField,coverage,&*held,binding,&reason));
        CHECK(reason&&std::string(reason)=="receipt_tick");
        nextMotor=D::abortTraversal(*held,offer.expires);
        CHECK(D::validAcceptedTraversal(nextMotor,p1,offer.expires)&&!nextMotor.drive);
    }else nextMotor=continued(*completed,offer,*closure,Phase::Attached);
    // Compare far and local mutations in separate independently initialized fixture runs.
    const auto address=A::addressFromLocalCm(b->finalRoot->config(),b->id.content.origin,dense?-755.:5.,dense?125.:25.);
    CHECK(address);const auto chunk=b->finalRoot->chunks().find(address->chunk);CHECK(chunk!=b->finalRoot->chunks().end());
    const auto material=chunk->second->at(address->x,address->z);
    CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
    J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,chunk->second->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
    submit(nextMotor);
    bool called=false;
    D::terrain::NativeGripPolicy policy=[&](D::Key key,const ActionState& state,const J::BoundLease& prospective)->std::optional<D::terrain::NativeGripProof>{
        CHECK(key==p1&&D::sameAction(state,*held));called=true;
        const auto target=C::GeometryClosure::deriveVerified(prospective,*active);CHECK(target);
        auto forged=offer;forged.nativeFront->localAnchor.x+=1.;
        CHECK(!TW::NativeGripCutoverProof::prove(forged,def,*closure,*target,*admission,*completed,roster,1,key,binding));
        return TW::NativeGripCutoverProof::prove(offer,def,*closure,*target,*admission,*completed,roster,1,key,binding);
    };
    const auto changed=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,{},policy);
    CHECK(changed.stepped&&changed.committed&&runtime.healthy());
    CHECK(called==(expiryMode!=1));
    CHECK(runtime.pump()==J::Code::Ok);
    const auto nextBound=runtime.bundle()->bound;const auto nextClosure=C::GeometryClosure::deriveVerified(nextBound,*active);CHECK(nextClosure);
    const auto cut=capture();CHECK(cut&&cut->seed.frame==nextBound->id.activationTick);
    const auto oldBytes=W::encode(*completed,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    const auto newBytes=W::encode(*cut,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(oldBytes&&newBytes);
    if(expiryMode==1){
        CHECK(cut->seed.frame==offer.expires&&changed.nativeGrips.empty());
        CHECK(!TW::NativeGripCutoverProof::prove(offer,def,*closure,*nextClosure,*admission,*completed,roster,1,p1,binding));
        CHECK(!world.traversalAction(p1));
        const auto decodedExpiry=W::decode(*newBytes,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(decodedExpiry);
        CHECK(!decodedExpiry->seed.members.front().action);
        const auto frozenExpiry=D::topology::FrozenDomain::fromAuthority(decodedExpiry->seed);CHECK(frozenExpiry);
        CHECK(!frozenExpiry->receipt().members.front().action);
        std::cout<<"EXPIRES_AT_CAS profile="<<side<<" PASS\n";
        continue;
    }
    if(dense){
        CHECK(changed.nativeGrips.empty()&&!world.traversalAction(p1));
        std::cout<<"NEAR_ABORT profile="<<side<<" PASS\n";
        continue;
    }
    CHECK(changed.nativeGrips.size()==1);
    const auto action=world.traversalAction(p1);CHECK(action&&action->ticket.active&&action->ticket.plan.sequence==held->ticket.plan.sequence);
    const auto& proof=changed.nativeGrips.front();
    CHECK(proof.previous().expires==offer.expires&&proof.next().expires==offer.expires&&action->ticket.plan.expiresTick==offer.expires);
    CHECK(proof.next().nativeFront->activation==nextBound->id&&D::sameRef(proof.next().nativeFront->ref,offer.nativeFront->ref));
    namespace GC=C::gripcutover;
    const auto envelope=GC::encodeNative({*oldBytes,*newBytes},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(envelope);
    CHECK(!GC::decodeNative(*envelope,W::Profile::Legacy,W::transport::Profile::Scaled,W::TraversalReceipt::Version1));
    const auto decoded=GC::decodeNative(*envelope,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(decoded);
    const auto staged=GC::stageNative(*decoded,index,*closure,*nextClosure,*completed,*admission,roster,1);CHECK(staged);
    CHECK(!GC::stageNative(*decoded,index,*closure,*nextClosure,*completed,*admission,roster,2));
    auto bad=*decoded;bad.completed.pop_back();
    CHECK(!GC::stageNative(bad,index,*closure,*nextClosure,*completed,*admission,roster,1));
    CHECK(!index.resolve(nextClosure->stamp(),cut->seed.members.front(),cut->seed.frame,W::actionStamp(*action)));
    auto resolver=[&](const auto& g,const auto& m,uint64_t tick,const auto& aStamp){return staged->resolve(g,m,tick,aStamp);};
    auto nextOffer=staged->canonicalTerrain(nextClosure->stamp(),cut->seed.members.front(),cut->seed.frame,W::actionStamp(*action));
    CHECK(nextOffer&&nextOffer->nativeFront->activation==nextBound->id);
    const auto hydrated=W::decode(*newBytes,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolver);CHECK(hydrated);
    CHECK(hydrated->seed.members.front().action&&D::sameAction(*hydrated->seed.members.front().action,*action));
    auto frozen=D::topology::FrozenDomain::fromAuthority(hydrated->seed);CHECK(frozen);
    const auto nextInput=continued(*cut,*nextOffer,*nextClosure,Phase::Attached);
    const auto apBinding=[&](D::Key key){return frozen->binding(key);};
    const auto apField=N::seedField({nextBound,N::stampOf(nextBound),cut->seed.frame},nextBound,frozen->receipt(),p1,scope,cap,coverage,
        [](const F::Material& m){return uint64_t(m.traversal);},apBinding);
    const auto apFrame=TW::NativeFrontStep::prepare(*nextOffer,def,*nextClosure,*admission,*hydrated,roster,1,p1,apField,coverage,&*action,apBinding);CHECK(apFrame);
    auto apClip=action->clip;++apClip.simTick;apClip.position+=1./60.;
    const auto replay=apFrame->accept(advanceAction(*action,apFrame->view(),Phase::Attached,false,apClip,*apFrame,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;}));
    CHECK(replay&&*replay==nextInput);
    submit(nextInput);CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(frozen->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    const auto authority=capture();CHECK(authority);
    const auto aBytes=W::encode(*authority,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    const auto fBytes=W::encode({authority->geometry,frozen->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(aBytes&&fBytes);
    const auto& as=authority->seed;const auto& fs=frozen->receipt();
    CHECK(as.frame==fs.frame&&as.geometryRevision==fs.geometryRevision&&as.objectOwners==fs.objectOwners);
    for(size_t i=0;i<as.bodies.size();++i){
        const auto& u=as.bodies[i];const auto& v=fs.bodies[i];
        CHECK(u.key==v.key);
        CHECK(std::hypot(u.pose.p.x-v.pose.p.x,u.pose.p.z-v.pose.p.z)<=.01&&
              std::hypot(u.pose.v.x-v.pose.v.x,u.pose.v.z-v.pose.v.z)<=.02&&
              std::abs(u.pose.angle-v.pose.angle)<=.0001&&std::abs(u.pose.omega-v.pose.omega)<=.0001);
        std::cout<<"BODY_DIFF "<<u.key.id<<" pos="<<std::hypot(u.pose.p.x-v.pose.p.x,u.pose.p.z-v.pose.p.z)
            <<" vel="<<std::hypot(u.pose.v.x-v.pose.v.x,u.pose.v.z-v.pose.v.z)<<" angle="<<std::abs(u.pose.angle-v.pose.angle)
            <<" omega="<<std::abs(u.pose.omega-v.pose.omega)<<std::endl;
    }
    for(size_t i=0;i<as.members.size();++i){
        const auto& u=as.members[i];const auto& v=fs.members[i];
        std::cout<<"MEMBER_DIFF "<<u.player<<" cmd="<<u.lastCommand<<","<<v.lastCommand<<" action="<<bool(u.action)<<","<<bool(v.action)
            <<" equal="<<(u.action&&v.action&&D::sameAction(*u.action,*v.action))<<std::endl;
    }
    std::cout<<"WIRE sizes "<<aBytes->size()<<","<<fBytes->size()<<" firstdiff="<<std::distance(aBytes->begin(),std::mismatch(aBytes->begin(),aBytes->end(),fBytes->begin(),fBytes->end()).first)<<std::endl;
    CHECK(as.members.front().action&&fs.members.front().action&&D::sameAction(*as.members.front().action,*fs.members.front().action));
    // Exact replay on independently reconstructed accepted new geometry.
    // Warm authority physics need not be bit-identical to a cold NP world.
    auto repeat=D::topology::FrozenDomain::fromAuthority(hydrated->seed);CHECK(repeat);
    CHECK(repeat->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    const auto repeated=W::encode({authority->geometry,repeat->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(repeated&&*repeated==*fBytes);
    // Compare the actual warm-authority state, do not erase or hide drift.
    // Final correction must exactly rehydrate the authoritative receipt.
    const auto corrected=W::decode(*aBytes,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolver);CHECK(corrected);
    auto correction=D::topology::FrozenDomain::fromAuthority(corrected->seed);CHECK(correction);
    const auto correctedBytes=W::encode({authority->geometry,correction->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(correctedBytes&&*correctedBytes==*aBytes);
    if(expiryMode==3){
        // A second actual far mutation must use the continued dependency in
        // the current closure, not the original offer or a new sequence.
        const auto before3=world.traversalAction(p1);CHECK(before3&&before3->ticket.active);
        const auto input3=continued(*authority,*nextOffer,*nextClosure,Phase::Attached);
        auto address3=A::addressFromLocalCm(nextBound->finalRoot->config(),nextBound->id.content.origin,25.,25.);CHECK(address3);
        const auto chunk3=nextBound->finalRoot->chunks().find(address3->chunk);CHECK(chunk3!=nextBound->finalRoot->chunks().end());
        const auto material3=chunk3->second->at(address3->x,address3->z);
        CHECK(nextBound->finalRoot->registry().find(material3)&&nextBound->finalRoot->registry().find(material3)->solid);
        J::Request req3;req3.key=nextBound->id.content.request;req3.key.id=2;req3.authorityPlayer=1;
        req3.intentTick=clock.tick();req3.baseTransaction=2;req3.cells.push_back({*address3,chunk3->second->stamp(),material3});
        CHECK(runtime.submit(req3).code==J::Code::Pending);task.join();
        CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
        submit(input3);
        D::terrain::NativeGripPolicy policy3=[&](D::Key k,const ActionState& state,const J::BoundLease& prospective)->std::optional<D::terrain::NativeGripProof>{
            CHECK(k==p1&&D::sameAction(state,*before3));
            const auto target=C::GeometryClosure::deriveVerified(prospective,*active);CHECK(target);
            CHECK(!TW::NativeGripCutoverProof::prove(offer,def,*nextClosure,*target,*admission,*authority,roster,1,k,binding));
            return TW::NativeGripCutoverProof::prove(*nextOffer,def,*nextClosure,*target,*admission,*authority,roster,1,k,binding);
        };
        const auto third=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,{},policy3);
        CHECK(third.stepped&&third.committed&&third.nativeGrips.size()==1&&runtime.healthy());
        CHECK(runtime.pump()==J::Code::Ok);
        const auto bound3=runtime.bundle()->bound;const auto closure3=C::GeometryClosure::deriveVerified(bound3,*active);CHECK(closure3);
        CHECK(bound3->id.content.nextTx==3&&bound3->id.content.baseTx==2);
        const auto cut3=capture();CHECK(cut3&&cut3->seed.frame==bound3->id.activationTick);
        const auto held3=world.traversalAction(p1);CHECK(held3&&held3->ticket.active&&held3->ticket.plan.sequence==offer.sequence&&held3->ticket.plan.expiresTick==offer.expires);
        CHECK(!proof.retains(*held3,bound3,cut3->seed.frame)&&third.nativeGrips.front().retains(*held3,bound3,cut3->seed.frame));
        const auto bytes3=W::encode(*cut3,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(bytes3);
        const auto env3=GC::encodeNative({*aBytes,*bytes3},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(env3);
        const auto decoded3=GC::decodeNative(*env3,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(decoded3);
        CHECK(!GC::stageNative(*decoded3,index,*nextClosure,*closure3,*authority,*admission,roster,1));
        const auto staged3=GC::stageNative(*decoded3,*staged,*nextClosure,*closure3,*authority,*admission,roster,1);CHECK(staged3);
        auto resolve3=[&](const auto& g,const auto& m,uint64_t t,const auto& stamp){return staged3->resolve(g,m,t,stamp);};
        const auto next3=staged3->canonicalTerrain(closure3->stamp(),cut3->seed.members.front(),cut3->seed.frame,W::actionStamp(*held3));
        CHECK(next3&&next3->nativeFront->activation==bound3->id&&D::sameRef(next3->nativeFront->ref,offer.nativeFront->ref)&&next3->expires==offer.expires);
        const auto h3=W::decode(*bytes3,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolve3);CHECK(h3);
        CHECK(h3->seed.members.front().action&&D::sameAction(*h3->seed.members.front().action,*held3));
        auto ap3=D::topology::FrozenDomain::fromAuthority(h3->seed);CHECK(ap3);
        const auto step3=continued(*cut3,*next3,*closure3,Phase::Attached);
        const auto bind3=[&](D::Key k){return ap3->binding(k);};
        const auto field3=N::seedField({bound3,N::stampOf(bound3),cut3->seed.frame},bound3,ap3->receipt(),p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);},bind3);
        const auto f3=TW::NativeFrontStep::prepare(*next3,def,*closure3,*admission,*h3,roster,1,p1,field3,coverage,&*held3,bind3);CHECK(f3);
        auto clip3=held3->clip;++clip3.simTick;clip3.position+=1./60.;
        const auto replay3=f3->accept(advanceAction(*held3,f3->view(),Phase::Attached,false,clip3,*f3,[](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;}));
        CHECK(replay3&&*replay3==step3);
        submit(step3);CHECK(runtime.step(clock.nextNative(),events).stepped);
        CHECK(ap3->step(cut3->seed.frame+1,{{p1,0,0,false,*replay3},{p2,0,0,false}}));
        const auto final3=capture();CHECK(final3&&final3->seed.members.front().action&&ap3->receipt().members.front().action);
        CHECK(D::sameAction(*final3->seed.members.front().action,*ap3->receipt().members.front().action));
        const auto finalBytes3=W::encode(*final3,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(finalBytes3);
        const auto corrected3=W::decode(*finalBytes3,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolve3);CHECK(corrected3);
        auto correctedDomain3=D::topology::FrozenDomain::fromAuthority(corrected3->seed);CHECK(correctedDomain3);
        CHECK(W::encode({final3->geometry,correctedDomain3->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode)==finalBytes3);
        const auto terminal3=D::abortTraversal(*final3->seed.members.front().action,final3->seed.frame+1);
        CHECK(!terminal3.drive&&D::validAcceptedTraversal(terminal3,p1,final3->seed.frame+1));
        submit(terminal3);CHECK(runtime.step(clock.nextNative(),events).stepped);
        CHECK(correctedDomain3->step(final3->seed.frame+1,{{p1,0,0,false,terminal3},{p2,0,0,false}}));
        const auto last3=world.traversalAction(p1);CHECK(last3&&!last3->ticket.active&&correctedDomain3->receipt().members.front().action&&D::sameAction(*last3,*correctedDomain3->receipt().members.front().action));
        std::cout<<"CHAINED_TX2_TX3_GRIP profile="<<side<<" PASS\n";
        continue;
    }
    // Real accepted release on the migrated action. Duplicate delivery
    // must not apply another motor, detach impulse or advance the clock.
    const auto live=world.traversalAction(p1);CHECK(live&&live->ticket.active);
    const auto releaseTick=authority->seed.frame+1;
    if(expiryMode==2){
        CHECK(releaseTick==offer.expires&&live->ticket.plan.expiresTick==offer.expires);
        CHECK(proof.retains(*live,nextBound,releaseTick-1));
        auto expired=*live;expired.ticket.lastTick=releaseTick;expired.clip.simTick=releaseTick;
        CHECK(!D::validActionState(expired,p1,releaseTick)&&!proof.retains(expired,nextBound,releaseTick));
        const auto expiryField=N::hostField({nextBound,N::stampOf(nextBound),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
        const char* reason=nullptr;
        CHECK(!TW::NativeFrontStep::prepare(*nextOffer,def,*nextClosure,*admission,*authority,roster,1,p1,expiryField,coverage,&*live,binding,&reason));
        CHECK(reason&&std::string(reason)=="receipt_tick");
    }
    const auto released=D::abortTraversal(*live,releaseTick);
    CHECK(!released.state.ticket.active&&!released.drive&&D::validAcceptedTraversal(released,p1,releaseTick));
    const D::Input release{p1,0,0,false,released};
    CHECK(clock.submit(clock.nextNative(),release)==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),release)==D::SubmitResult::Duplicate);
    CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(correction->step(releaseTick,{release,{p2,0,0,false}}));
    const auto hostReleased=capture();CHECK(hostReleased&&hostReleased->seed.frame==releaseTick);
    const auto& apReleased=correction->receipt();
    const auto hAction=world.traversalAction(p1);CHECK(hAction&&!hAction->ticket.active);
    CHECK(apReleased.members.front().action&&D::sameAction(*apReleased.members.front().action,*hAction));
    const auto releaseBytes=W::encode({hostReleased->geometry,apReleased,{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(releaseBytes);
    CHECK(!correction->step(releaseTick,{release,{p2,0,0,false}}));
    const auto duplicateBytes=W::encode({hostReleased->geometry,correction->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(duplicateBytes&&*duplicateBytes==*releaseBytes);
    CHECK(clock.submit(clock.nextNative()-1,release)==D::SubmitResult::Late);
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(correction->step(releaseTick+1,{{p1,0,0,false},{p2,0,0,false}}));
    CHECK(!world.traversalAction(p1)&&!correction->receipt().members.front().action);
    std::cout<<"MIGRATED_RELEASE_ONCE profile="<<side<<" PASS\\n";

    if(expiryMode==2)std::cout<<"EXPIRES_AFTER_MIGRATION profile="<<side<<" PASS\n";
    else std::cout<<"FAR_CONTINUATION_REPLAY profile="<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused native cutover checks\n";
}
