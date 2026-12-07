#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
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
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-260,920},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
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
    LedgeProfile p{{6,1,150,10,.9,{0,1}},{6,30,86,.1},40,80,1};
    const auto pose=world.pose(p1).p;
    const Vec2 center{pose.x,pose.z},hand{-320,1020};
    auto q=view->ledges(p,hand,center);
    std::cout<<"profile="<<side<<" status="<<int(q.status)<<" targets="<<q.targets.size()<<" runs="<<q.visited<<" edges="<<q.edgeVisits<<std::endl;
    for(const auto& t:q.targets)std::cout<<"corner="<<t.anchor.x<<","<<t.anchor.z<<" hang="<<t.hangCenter.x<<","<<t.hangCenter.z<<std::endl;
    CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
    const auto t=q.targets.front();
    CHECK(t.anchor.x==-320&&t.anchor.z==1050&&t.anchor.nz==1);
    CHECK(t.hangCenter.x==-280&&t.hangCenter.z==970);
    CHECK(runtime.support(t.descriptor.feature,bundle).has_value()); // actual native binding
    CHECK(N::hostFieldSupport(*hf.field,t.descriptor,runtime)==runtime.support(t.descriptor.feature,bundle));
    CHECK(view->validateLedge(t.descriptor,p,hand,center).status==LedgeStatus::Ready);
    CHECK(view->resolve(t.descriptor).status==Availability::Valid);
    auto bad=t.descriptor;++bad.feature.halo[0].revision;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;++bad.run.ghostBefore.x;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;++bad.activation.content.geometryRevision;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;bad.parameter=ParameterOne+1;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;bad.parameter=ParameterOne/2;
    CHECK(view->validateLedge(bad,p,hand,center).status==LedgeStatus::NoTarget);
    auto wrong=v;++wrong.tick;
    CHECK(!BoundFieldTraversal::build(wrong,b,b,world.tick(),coverage,materials));
    auto foreign=std::make_shared<const J::BoundView>(*b);
    CHECK(!BoundFieldTraversal::build(v,b,foreign,world.tick(),coverage,materials));
    auto denied=BoundFieldTraversal::build(v,b,b,world.tick(),coverage,[](const F::Material&){return uint64_t(0);});
    CHECK(denied&&denied->ledges(p,hand,center).status==LedgeStatus::NoTarget);
    CHECK(view->ledges(p,hand,center,1).status==LedgeStatus::Incomplete);
    CHECK(view->ledges(p,hand,center,512,32,1).status==LedgeStatus::Incomplete);
    CHECK(view->ledges(p,{1200,1020},center).status==LedgeStatus::Unavailable);
    auto blocked=p;blocked.hangOutwardCm=5;
    CHECK(view->validateLedge(t.descriptor,blocked,hand,center).status==LedgeStatus::NoTarget);
    CHECK(encodeParameter(1)==ParameterOne&&encodeParameter(0)==0&&encodeParameter(.5)==ParameterOne/2);
    MovingFeature mf{{Source::Body,100,2,1,3,0},{-10,0},{10,0},{0,1},{5,20},{3,4},0,2,1};
    auto seg=movingSegment(mf);CHECK(seg&&seg->a.x==-5&&seg->a.vz==-16&&seg->b.vz==24);
    auto mv=movingFeatureView(v,b,{mf},true,coverage,{{Source::Body,100,2,3,true}});
    CHECK(mv&&mv->resolve(mf.identity,v).status==Availability::Valid);
    auto stale=mf.identity;++stale.generation;
    CHECK(mv->resolve(stale,v).status==Availability::Stale);
    CHECK(mv->resolve(mf.identity,wrong).status==Availability::Unavailable);
    mf.identity.source=Source::POI;
    CHECK(movingSegment(mf).has_value());
    CHECK(sweepMovingDisk(p.capsule,{0,0},{100,0},{0,200},{100,200},20,0)==Availability::Valid);
    CHECK(sweepMovingDisk(p.capsule,{0,0},{100,0},{50,0},{50,0},20,0)==Availability::Unavailable);
    CHECK(sweepMovingDisk(p.capsule,{0,0},{0,0},{0,200},{0,200},20,-1)==Availability::Invalid);

    namespace C=D::terrain::j3;namespace W=D::wire;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto ref=closure->targetRef(t.descriptor);CHECK(ref&&D::sameRef(*ref,t.ref));
    auto corrupted=t.descriptor;++corrupted.feature.halo[0].revision;
    CHECK(!closure->targetRef(corrupted));
    corrupted=t.descriptor;++corrupted.run.ghostBefore.x;CHECK(!closure->targetRef(corrupted));
    corrupted=t.descriptor;++corrupted.activation.nativeOutputFrame;CHECK(!closure->targetRef(corrupted));
    corrupted=t.descriptor;corrupted.parameter=ParameterOne+1;CHECK(!closure->targetRef(corrupted));
    // Authored test parameters only. Actual terrain/Box2D/J3 receipts.
    // These are NOT AST chooser/montage or production animation evidence.
    ActionDefinition def;def.id=20;def.revision=1;def.asset=12;def.assetRevision=3;
    def.profile=6;def.length=3;def.modes.fill(DriveMode::Grip);def.supportRoles.fill(Role::Support);
    def.limits.fill({800,180000,100,12});def.gripOffsets.fill(t.hangCenter-Vec2{t.anchor.x,t.anchor.z});
    std::array<uint8_t,PhaseCount> masks;masks.fill(bit(Role::Support));
    const auto start=world.tick()+1;
    C::TerrainActionDependency offered{v.scope,17,start,start+100,def.id,def.revision,def.asset,def.assetRevision,def.profile};
    offered.targets[unsigned(Role::Support)]=t.descriptor;
    namespace TW=C::traversalwire;
    auto packed=TW::encode(offered);CHECK(packed&&packed->size()==TW::HeaderBytes+TW::RoleBytes);
    auto decoded=TW::decode(*packed);CHECK(decoded&&TW::encode(*decoded)==packed);
    auto truncated=*packed;truncated.pop_back();CHECK(!TW::decode(truncated));
    auto trailing=*packed;trailing.push_back(0);CHECK(!TW::decode(trailing));
    auto wrongVersion=*packed;wrongVersion[4]=2;CHECK(!TW::decode(wrongVersion));
    auto wrongMask=*packed;wrongMask[TW::HeaderBytes-1]=0x80;CHECK(!TW::decode(wrongMask));
    auto damaged=offered;damaged.targets[unsigned(Role::Support)]->feature.halo[0].revision=0;CHECK(!TW::encode(damaged));
    damaged=offered;damaged.targets[unsigned(Role::Support)]->parameter=ParameterOne+1;CHECK(!TW::encode(damaged));
    damaged=offered;damaged.targets[unsigned(Role::Front)]=t.descriptor;
    ++damaged.targets[unsigned(Role::Front)]->activation.nativeOutputFrame;CHECK(!TW::encode(damaged));
    auto dep=C::bindTerrainAction(*decoded,def,masks,masks,*closure);CHECK(dep);
    C::Roster dependencyRoster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    TW::Dependencies dependencies;TW::Definition trusted{def,masks,masks};
    CHECK(dependencies.admit(*packed,dependencyRoster,*closure,trusted)==TW::Admission::Accepted);
    CHECK(dependencies.admit(*packed,dependencyRoster,*closure,trusted)==TW::Admission::Duplicate);
    auto forged=*decoded;forged.targets[unsigned(Role::Support)]->parameter=0;
    if(forged.targets[unsigned(Role::Support)]->parameter==decoded->targets[unsigned(Role::Support)]->parameter)
        forged.targets[unsigned(Role::Support)]->parameter=ParameterOne;
    auto forgedBytes=TW::encode(forged);CHECK(forgedBytes);
    CHECK(dependencies.admit(*forgedBytes,dependencyRoster,*closure,trusted)==TW::Admission::Rejected);
    auto wrongDefinition=trusted;wrongDefinition.action.length+=1;
    CHECK(dependencies.admit(*packed,dependencyRoster,*closure,wrongDefinition)==TW::Admission::Rejected);
    CHECK(dependencies.size()==1);

    auto wrongOffer=offered;++wrongOffer.definitionRevision;CHECK(!C::bindTerrainAction(wrongOffer,def,masks,masks,*closure));
    wrongOffer=offered;wrongOffer.targets[unsigned(Role::Support)]=corrupted;CHECK(!C::bindTerrainAction(wrongOffer,def,masks,masks,*closure));
    wrongOffer=offered;wrongOffer.targets[unsigned(Role::Front)]=t.descriptor;CHECK(!C::bindTerrainAction(wrongOffer,def,masks,masks,*closure));
    bool dependencyReady=true;
    W::ActionResolver resolve=[&](const W::GeometryStamp& stamp,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action)->std::optional<W::ActionDependency>{
        if(!dependencyReady||stamp!=closure->stamp()||m.player!=offered.scope.pawn||m.generation!=offered.scope.pawnEpoch||
           action.sequence!=offered.sequence||tick<offered.start||tick>offered.expires)return {};
        return dependencies.resolve(stamp,m,tick,action);
    };
    using TM=W::TraversalReceipt;
    const auto tp=runtime.transportProfile();
    C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
    auto registry=[&](){
        D::topology::Registry reg;reg.bodies={p1,p2};
        for(auto u:clock.lastUsed()){
            const auto player=u.input.pawn==p1?1u:2u;
            reg.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?0:clock.tick()});
        }
        return reg;
    };
    const auto initialPacket=runtime.capture(registry(),1,TM::Version1);CHECK(initialPacket);
    auto initialBytes=W::encode(*initialPacket,W::Profile::Legacy,tp,TM::Version1);CHECK(initialBytes);
    C::FixedProfile contract({17,1,9,1,1}, {}, W::Profile::Legacy,W::Profile::Legacy,tp,TM::Version1,TM::Version1,resolve);
    bool mismatched=false;try{C::FixedProfile wrongContract({17,1,9,1,1}, {}, W::Profile::Legacy,W::Profile::Legacy,tp,TM::Version1,TM::Disabled,resolve);}catch(const std::invalid_argument&){mismatched=true;}CHECK(mismatched);
    CHECK(contract.protocol()==C::TraversalScaledNP);
    C::ClientDomain client(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,TM::Version1,TM::Version1,resolve);
    CHECK(client.receive(*initialBytes,roster,installed)==C::Receive::Reseeded&&client.ready());
    auto frame=[&](uint64_t tick,bool activeAction){
        D::AcceptedTraversalFrame accepted;auto& state=accepted.state;
        state.ticket={dep->plan,Phase::Attached,tick,activeAction?bit(Role::Support):uint8_t(0),activeAction};
        state.definition=dep->definition;
        state.clip={v.scope,offered.sequence,def.asset,def.assetRevision,1,0,tick,double(tick-start)/60.,def.length,1,0,activeAction?ClipPhase::Playing:ClipPhase::Finished};
        if(activeAction){
            D::NativeTraversalDrive drive;drive.support=*runtime.support(t.descriptor.feature,bundle);
            drive.localAnchor={float(t.anchor.x),float(t.anchor.z)};
            drive.command={v.scope,offered.sequence,tick,v.receipt,def.profile,DriveMode::Grip,Role::Support,*ref,t.anchor,{},def.gripOffsets[0],def.limits[0]};
            accepted.drive=drive;
        }
        return D::Input{p1,0,0,false,accepted};
    };
    auto begin=frame(start,true);
    CHECK(clock.submit(clock.nextNative(),begin)==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped&&runtime.healthy());
    CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
    const auto packet=runtime.capture(registry(),1,TM::Version1);CHECK(packet);
    CHECK(!runtime.capture(registry(),1));
    auto bytes=W::encode(*packet,W::Profile::Legacy,tp,TM::Version1);CHECK(bytes);
    C::NPStamp stamp{int32_t(packet->seed.epoch),int32_t(packet->seed.frame),int32_t(packet->seed.revision),int32_t(packet->seed.geometryRevision),int32_t(packet->seed.nativeOrigin),int32_t(p1.id),true};
    CHECK(C::npSyntax(*bytes,contract.protocol(),stamp));
    CHECK(!C::npSyntax(*bytes,C::ScaledNP,stamp));
    auto invalidStamp=stamp;++invalidStamp.frame;CHECK(!C::npSyntax(*bytes,contract.protocol(),invalidStamp));
    dependencyReady=false;CHECK(!contract.decodeNP(*bytes,contract.protocol(),stamp,roster));
    CHECK(client.receive(*bytes,roster,installed)==C::Receive::Rejected);
    CHECK(!client.ready()&&!client.advance({p1,0,0,false},roster,installed));
    dependencyReady=true;
    CHECK(contract.decodeNP(*bytes,contract.protocol(),stamp,roster));
    CHECK(!client.advance(begin,roster,installed));
    const auto received=client.receive(*bytes,roster,installed);
    CHECK(received==C::Receive::Reused||received==C::Receive::Restored||received==C::Receive::Reseeded);
    CHECK(client.gameplay(roster,installed)&&client.gameplay(roster,installed)->members[0].action&&
        D::sameAction(*client.gameplay(roster,installed)->members[0].action,*world.traversalAction(p1)));
    // CP30 exact canonical lookup and native restored-frame anchor.
    const auto* current=client.gameplay(roster,installed);CHECK(current);
    const auto& member=current->members[0];
    const auto stampAction=W::actionStamp(*member.action);
    auto canonical=dependencies.canonicalTerrain(packet->geometry,member,current->frame,stampAction);
    CHECK(canonical&&TW::encode(*canonical)==packed);
    auto otherMember=member;++otherMember.generation;
    CHECK(!dependencies.canonicalTerrain(packet->geometry,otherMember,current->frame,stampAction));
    auto otherGeometry=packet->geometry;++otherGeometry.job;
    CHECK(!dependencies.canonicalTerrain(otherGeometry,member,current->frame,stampAction));
    auto otherAction=stampAction;++otherAction.assetRevision;
    CHECK(!dependencies.canonicalTerrain(packet->geometry,member,current->frame,otherAction));
    CHECK(!dependencies.canonicalTerrain(packet->geometry,member,current->frame-1,stampAction));
    const auto support=*runtime.support(t.descriptor.feature,bundle);
    const D::XZ point{float(t.anchor.x),float(t.anchor.z)};
    const auto local=client.terrainLocalAnchor(support,point,current->frame,packet->geometry,roster,installed);
    CHECK(local);
    const auto native=world.nativeBody(support);
    const auto expected=D::cm(b2Body_GetLocalPoint(native,D::meters(point)));
    CHECK(W::eq(*local,expected));
    CHECK(!client.terrainLocalAnchor(support,point,current->frame+1,packet->geometry,roster,installed));
    CHECK(!client.terrainLocalAnchor(support,point,current->frame,otherGeometry,roster,installed));
    CHECK(!client.terrainLocalAnchor(p1,point,current->frame,packet->geometry,roster,installed));
    auto wrongRoster=roster;++wrongRoster[0].generation;
    // Use a separate consumer for invalid roster: the real gate closes it.
    C::ClientDomain invalid(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,TM::Version1,TM::Version1,resolve);
    CHECK(invalid.receive(*bytes,roster,installed)==C::Receive::Reseeded);
    CHECK(!invalid.terrainLocalAnchor(support,point,current->frame,packet->geometry,wrongRoster,installed));
    // Advance, restore and re-evaluate the exact accepted continuation.
    const auto continued=frame(start+1,true);
    CHECK(client.advance(continued,roster,installed));
    const auto* next=client.gameplay(roster,installed);CHECK(next);
    const auto encoded=contract.prediction(*packet,*next,roster);CHECK(encoded);
    CHECK(!client.terrainLocalAnchor(support,point,start,packet->geometry,roster,installed));
    CHECK(client.alignExact(*bytes,roster,installed));
    CHECK(client.terrainLocalAnchor(support,point,start,packet->geometry,roster,installed));
    CHECK(client.advance(continued,roster,installed));
    next=client.gameplay(roster,installed);CHECK(next);
    CHECK(contract.prediction(*packet,*next,roster)==encoded);
    CHECK(client.alignExact(*bytes,roster,installed));
    std::cout<<"CP30 exact local anchor and canonical dependency restore/replay "<<side<<std::endl;
    // A second local consumer receives the same authority with its own
    // independently admitted recipient ID. Missing remote action commands
    // must not poison its native world or invent the remote motor.
    auto peerPacket=runtime.capture(registry(),2,TM::Version1);CHECK(peerPacket);
    auto peerBytes=W::encode(*peerPacket,W::Profile::Legacy,tp,TM::Version1);CHECK(peerBytes);
    C::ClientDomain peer(2,{},W::Profile::Legacy,W::Profile::Legacy,tp,TM::Version1,TM::Version1,resolve);
    CHECK(peer.receive(*peerBytes,roster,installed)==C::Receive::Reseeded);
    CHECK(!peer.advance({p2,0,0,false},roster,installed)&&peer.ready());
    auto release=frame(start+1,false);
    CHECK(clock.submit(clock.nextNative(),release)==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped&&runtime.healthy());
    CHECK(world.traversalAction(p1)&&!world.traversalAction(p1)->ticket.active);
    auto finalPacket=runtime.capture(registry(),1,TM::Version1);CHECK(finalPacket);
    auto finalBytes=W::encode(*finalPacket,W::Profile::Legacy,tp,TM::Version1);CHECK(finalBytes);
    CHECK(client.advance(release,roster,installed));
    const auto end=client.receive(*finalBytes,roster,installed);
    CHECK(end==C::Receive::Reused||end==C::Receive::Restored||end==C::Receive::Reseeded);
    CHECK(client.gameplay(roster,installed)&&client.gameplay(roster,installed)->members[0].action&&!client.gameplay(roster,installed)->members[0].action->ticket.active);

    CHECK(dependencies.retireBefore(offered.expires));
    CHECK(dependencies.size()==1);
    CHECK(dependencies.retireBefore(offered.expires+1));
    CHECK(dependencies.size()==0);
    CHECK(!dependencies.canonicalTerrain(packet->geometry,packet->seed.members[0],start,stampAction));
    CHECK(dependencies.admit(*packed,dependencyRoster,*closure,trusted)==TW::Admission::Rejected);
    CHECK(!dependencies.retireBefore(offered.expires));
    std::cout<<"PASS exact canonical dependency, native authority receipt, negotiated J3 client correction and release "<<side<<std::endl;
    // Lease selection is explicit; never substitute a current frame for a historical one.
    std::cout<<"PASS actual JointRuntime CAS + showcase edge + native feature key + capsule clearance "<<side<<"/"<<cfg.cellCmNumerator<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" checks; standalone actual Box2D / mock renderer; not UE/AST/MP acceptance"<<std::endl;
}
