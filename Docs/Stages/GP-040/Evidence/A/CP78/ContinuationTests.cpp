#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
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
 uint64_t count=0;bool* reject=nullptr;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{if(reject&&*reject)return {J::Code::Invalid,{}};return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool far:{false,true})for(int mode:{1}){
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
    namespace C=D::terrain::j3;namespace W=D::wire;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto ref=closure->targetRef(t.descriptor);CHECK(ref&&D::sameRef(*ref,t.ref));
    namespace G=C::gripcutover;
    using Codec=A::J3FieldCodec;
    const auto capture=[&](const auto& bound,const auto& keys){
        D::topology::Registry registry;
        registry.geometryRevision=bound->id.content.geometryRevision;registry.originId=bound->id.content.origin.revision;
        registry.terrain=keys;registry.bodies={p1,p2};
        D::topology::Member m1,m2;m1.player=1;m1.generation=1;m1.capsule=p1;m1.last={p1,0,0,false};m1.lastCommand=world.tick();
        m2.player=2;m2.generation=1;m2.capsule=p2;m2.last={p2,0,0,false};m2.lastCommand=world.tick();
        registry.members={m1,m2};
        return runtime.capture(registry,1,W::TraversalReceipt::Version1);
    };
    auto initialPacket=capture(b,bundle->keys);CHECK(initialPacket);
    auto initialWire=W::encode(*initialPacket,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(initialWire);
    const auto initialField=Codec::encode(b,A::j3wire::Kind::Snapshot,*active);CHECK(initialField);
    A::j3wire::Identity identity{cfg,reg,1,9,origin,*active};
    // Use authoritative field epoch rather than infer from domain epoch.
    identity.fieldEpoch=b->id.content.request.fieldEpoch;
    auto firstDecoded=Codec::decode(*initialField,identity,{},true);CHECK(firstDecoded.status==A::j3wire::Status::Ok&&firstDecoded.value);
    C::Roster clientRoster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    auto index=std::make_shared<G::IndexOwner>();
    const W::ActionResolver liveResolve=[index](const auto& g,const auto& m,uint64_t tick,const auto& a){return index->current->resolve(g,m,tick,a);};
    bool rejectRender=false;
    auto backend=std::make_unique<Backend>();backend->reject=&rejectRender;
    C::ClientReplica replica(1,std::make_unique<A::J1RenderOwner>(std::move(backend),*active),true,true,{},W::Profile::Legacy,W::Profile::Legacy,*active,
        W::TraversalReceipt::Version1,W::TraversalReceipt::Version1,liveResolve,[&](){return index;}(),
        [&](const C::TerrainActionDependency& d,const C::Participant& m)->std::optional<LedgeProfile>{
            return d.definition==188&&m.capsule==p1?std::optional<LedgeProfile>(p):std::nullopt;
        });
    CHECK(replica.stage(firstDecoded.value,*initialWire,clientRoster)==J::Code::Pending);
    for(int i=0;i<8&&!replica.presentationReady();++i){auto code=replica.pump(clientRoster);CHECK(code==J::Code::Pending||code==J::Code::Ok);}
    CHECK(replica.presentationReady()&&!replica.npAuthorized());
    CHECK(replica.alignAuthority(*initialWire,clientRoster)&&replica.interactive());

    // Authored test parameters only. Actual terrain/Box2D/J3 receipts.
    // These are NOT AST chooser/montage or production animation evidence.
    ActionDefinition def;def.id=188;def.revision=11;def.asset=94;def.assetRevision=3;
    def.profile=6;def.length=3;def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
    def.supportRoles.fill(Role::Front);def.limits[0]=def.limits[1]={600,235440,500,12};
    def.gripOffsets[1]=t.hangCenter-Vec2{t.anchor.x,t.anchor.z};
    Plan plan;plan.scope=v.scope;plan.sequence=17;plan.startTick=world.tick()+1;plan.expiresTick=plan.startTick+300;
    plan.profile=def.profile;plan.targets[0]=t.ref;plan.required={1,1,0,0};plan.grips={0,1,0,0};
    const auto support=runtime.support(t.descriptor.feature,bundle);CHECK(support);
    auto make=[&](uint64_t tick,Phase phase){
        D::AcceptedTraversalFrame f;
        f.state.ticket={plan,phase,tick,plan.grips[unsigned(phase)],true};f.state.definition=def;
        f.state.clip={v.scope,17,94,3,1,0,tick,.2,3,1,0,ClipPhase::Playing};
        DriveCommand cmd;cmd.scope=v.scope;cmd.action=17;cmd.tick=tick;cmd.receipt=v.receipt;cmd.profile=6;
        cmd.mode=def.modes[unsigned(phase)];cmd.supportRole=Role::Front;cmd.support=t.ref;cmd.anchor=t.anchor;
        cmd.gripOffset=def.gripOffsets[unsigned(phase)];cmd.limits=def.limits[unsigned(phase)];
        f.drive=D::NativeTraversalDrive{cmd,*support,{float(t.anchor.x),float(t.anchor.z)}};
        return f;
    };
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(world.tick()+1,Phase::Approach)})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(world.tick()+1,Phase::Attached)})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active&&world.traversalAction(p1)->ticket.held==1);
    const auto held=world.traversalAction(p1);CHECK(held);
    const auto before=world.tick();
    const auto priorPacket=capture(b,bundle->keys);CHECK(priorPacket);
    const auto priorWire=W::encode(*priorPacket,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(priorWire);
    const auto oldOther=world.pose(p2).p;
    C::TerrainActionDependency dep{v.scope,plan.sequence,plan.startTick,plan.expiresTick,
        def.id,def.revision,def.asset,def.assetRevision,def.profile};
    dep.targets[0]=t.descriptor;dep.initial=C::TerrainStartClip{1,.2,1};
    auto depBytes=C::traversalwire::encode(dep);CHECK(depBytes);
    CHECK(index->current->admit(*depBytes,clientRoster,*replica.traversalClosure(),{def,plan.required,plan.grips})==C::traversalwire::Admission::Accepted);
    CHECK(replica.alignAuthority(*priorWire,clientRoster)&&replica.confirmedFrame()==before);

    const auto pos=world.pose(p1).p;const Vec2 savedCenter{pos.x,pos.z};
    auto oldView=v;oldView.tick=before;
    auto oldField=BoundFieldTraversal::build(oldView,b,b,before,coverage,materials);CHECK(oldField);
    CHECK(oldField->retainsStaticGrip(*held,t.descriptor));
    auto invalid=*held;invalid.suspended=true;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.held=0;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.lastTick--;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.plan.targets[0].parameter=.5;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.plan.targets[0].bundle++;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.phase=Phase::Approach;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.ticket.active=false;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    invalid=*held;invalid.clip.simTick--;
    CHECK(!oldField->retainsStaticGrip(invalid,t.descriptor));
    auto badTarget=t.descriptor;badTarget.activation.content.job++;
    CHECK(!oldField->retainsStaticGrip(*held,badTarget));
    auto req=J::Request{b->id.content.request,1,before,b->id.content.nextTx,{}};
    req.key.id=1;
    const auto runLength=std::abs(t.descriptor.run.a.x-t.descriptor.run.b.x)*double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    std::cout<<"profile="<<side<<" far="<<far<<" runLength="<<runLength<<" oldCenter="<<pos.x<<","<<pos.z<<std::endl;
    CHECK(runLength>80);
    const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    // The true opposite end of the exact old top run, not another chunk.
    auto address=F::a2::addressFromLocalCm(cfg,b->id.content.origin,
        far?t.anchor.x-runLength+.1:t.anchor.x-.1,t.anchor.z-.1);
    CHECK(address);auto chunk=b->finalRoot->chunks().at(address->chunk);auto material=chunk->at(address->x,address->z);
    CHECK(material&&reg->find(material)->solid);
    req.cells.push_back({*address,chunk->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);
    CHECK(task.joinable());task.join();CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.readyForCommit());
    if(mode!=2){
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(world.tick()+1,Phase::Attached)})==D::SubmitResult::Accepted);
    }
    int policyCalls=0;
    D::terrain::StaticGripProfile policy;
    if(mode!=0)policy=[&](D::Key k,const ActionState& a)->std::optional<LedgeProfile>{
        ++policyCalls;
        CHECK(k==p1&&a.ticket.plan.sequence==17);
        return p;
    };
    auto cut=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,policy);
    CHECK(cut.committed&&cut.stepped&&runtime.healthy()&&world.tick()==before+1);
    CHECK(!runtime.interactive());
    auto newBundle=runtime.bundle();CHECK(newBundle&&newBundle!=bundle);
    auto nb=newBundle->bound;CHECK(nb->id.content.nextTx==2);
    auto nv=oldView;nv.tick=before+1;nv.receipt=nb->id.content.job;
    auto nf=BoundFieldTraversal::build(nv,nb,nb,nv.tick,coverage,materials);CHECK(nf);
    CHECK(!nf->localRef(t.descriptor)&&oldField->localRef(t.descriptor));
    CHECK(!nf->retainsStaticGrip(*held,t.descriptor));
    CHECK(oldField->retainsStaticGrip(*held,t.descriptor));
    auto proof=oldField->proveStaticGrip(*nf,*held,p,savedCenter);
    CHECK(bool(proof)==far);
    if(proof){
        CHECK(proof->sequence==17&&proof->scope==held->ticket.plan.scope&&proof->tick==before+1);
        CHECK(proof->before.activation==b->id&&proof->after.activation==nb->id);
        CHECK(proof->before.feature.owner==proof->after.feature.owner);
        CHECK(proof->before.run.a==proof->after.run.a&&proof->before.run.b!=proof->after.run.b);
        CHECK(proof->anchor.x==t.anchor.x&&proof->anchor.z==t.anchor.z);
        CHECK(nf->localRef(proof->after)&&D::sameRef(*nf->localRef(proof->after),proof->next));
        CHECK(!runtime.support(proof->after.feature,newBundle));
        namespace TW=C::traversalwire;
        C::TerrainActionDependency oldDep{v.scope,plan.sequence,plan.startTick,plan.expiresTick,
            def.id,def.revision,def.asset,def.assetRevision,def.profile};
        oldDep.targets[0]=proof->before;
        oldDep.initial=C::TerrainStartClip{1,.2,1};
        auto newDep=oldDep;newDep.targets[0]=proof->after;
        TW::StaticGripTransfer transfer{oldDep,newDep};
        auto bytes=TW::encodeTransfer(transfer);CHECK(bytes&&bytes->size()<=TW::TransferMax);
        auto parsed=TW::decodeTransfer(*bytes);CHECK(parsed&&TW::encodeTransfer(*parsed)==bytes);
        CHECK(TW::encode(oldDep)&&!TW::encode(newDep)&&!TW::decode(*bytes));
        CHECK(parsed->previous.targets[0]->activation==b->id&&parsed->next.targets[0]->activation==nb->id);
        CHECK(parsed->next.start==plan.startTick&&parsed->next.sequence==plan.sequence);
        auto badBytes=*bytes;badBytes.pop_back();CHECK(!TW::decodeTransfer(badBytes));
        badBytes=*bytes;badBytes.push_back(0);CHECK(!TW::decodeTransfer(badBytes));
        badBytes=*bytes;badBytes[4]=2;CHECK(!TW::decodeTransfer(badBytes));
        badBytes=*bytes;badBytes[5]=0;badBytes[6]=0;CHECK(!TW::decodeTransfer(badBytes));
        auto badTransfer=transfer;badTransfer.next.sequence++;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.start++;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.initial->position+=.1;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.scope.pawnEpoch++;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.targets[1]=proof->after;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.targets[0]->parameter=ParameterOne/2;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.targets[0]->activation.content.origin.revision++;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.targets[0]->activation.content.geometryRevision++;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.next.targets[0]=proof->before;CHECK(!TW::encodeTransfer(badTransfer));
        badTransfer=transfer;badTransfer.previous.expires=badTransfer.next.expires=before+1;CHECK(!TW::encodeTransfer(badTransfer));
        CHECK(!TW::decode(std::span<const uint8_t>(*bytes).subspan(TW::TransferHeader,TW::TransferValueMax)));
        auto nc=C::GeometryClosure::deriveVerified(nb,*active);CHECK(nc);
        C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
        D::topology::Member member;member.player=1;member.generation=1;member.capsule=p1;
        TW::Dependencies deps;
        auto initialDep=TW::encode(oldDep);CHECK(initialDep);
        CHECK(deps.admit(*initialDep,roster,*closure,{def,plan.required,plan.grips})==TW::Admission::Accepted);
        auto stamp=W::actionStamp(*held);
        CHECK(deps.resolve(closure->stamp(),member,before,stamp));
        CHECK(!deps.resolve(nc->stamp(),member,before+1,stamp));
        auto staged=deps.stageStaticGrip(*parsed,roster,*closure,*nc,*oldField,*nf,member,*held,p,savedCenter);
        CHECK(staged&&staged->size()==2&&deps.size()==1);
        CHECK(!deps.resolve(nc->stamp(),member,before+1,stamp));
        auto rebound=staged->resolve(nc->stamp(),member,before+1,stamp);
        CHECK(rebound&&D::sameRef(rebound->plan.targets[0],proof->next));
        CHECK(staged->resolve(closure->stamp(),member,before,stamp));
        CHECK(!staged->resolve(nc->stamp(),member,before,stamp));
        auto canonical=staged->canonicalTerrain(nc->stamp(),member,before+1,stamp);
        CHECK(canonical&&canonical->start==plan.startTick&&canonical->sequence==plan.sequence);
        CHECK(!staged->stageStaticGrip(*parsed,roster,*closure,*nc,*oldField,*nf,member,*held,p,savedCenter));
        auto wrongMember=member;wrongMember.generation++;
        CHECK(!deps.stageStaticGrip(*parsed,roster,*closure,*nc,*oldField,*nf,wrongMember,*held,p,savedCenter));
        auto wrongHeld=*held;wrongHeld.ticket.lastTick--;
        CHECK(!deps.stageStaticGrip(*parsed,roster,*closure,*nc,*oldField,*nf,member,wrongHeld,p,savedCenter));
        auto empty=TW::Dependencies{};
        CHECK(!empty.stageStaticGrip(*parsed,roster,*closure,*nc,*oldField,*nf,member,*held,p,savedCenter));
        CHECK(deps.size()==1);
        if(mode==1){
            auto current=world.traversalAction(p1);CHECK(current);
            D::topology::Registry registry;
            registry.geometryRevision=nb->id.content.geometryRevision;registry.originId=nb->id.content.origin.revision;
            registry.terrain=newBundle->keys;registry.bodies={p1,p2};
            D::topology::Member m1,m2;m1.player=1;m1.generation=1;m1.capsule=p1;m1.last={p1,0,0,false};m1.lastCommand=world.tick();
            m2.player=2;m2.generation=1;m2.capsule=p2;m2.last={p2,0,0,false};m2.lastCommand=world.tick();
            registry.members={m1,m2};
            auto packet=runtime.capture(registry,1,W::TraversalReceipt::Version1);CHECK(packet);
            auto topology=W::encode(*packet,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(topology);
            G::Envelope env{*topology,{{*parsed,stamp,{float(savedCenter.x),float(savedCenter.z)},oldOther}}};
            auto packed=G::encode(env,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(packed);
            auto decoded=G::decode(*packed,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);
            CHECK(decoded&&decoded->topology==*topology&&decoded->grips.size()==1);
            CHECK(!W::decode(decoded->topology,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1));
            const W::ActionResolver resolve=[&](const auto& g,const auto& m,uint64_t tick,const auto& a){return staged->resolve(g,m,tick,a);};
            auto corrected=W::decode(decoded->topology,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1,resolve);
            CHECK(corrected&&corrected->seed.members[0].action&&D::sameAction(*corrected->seed.members[0].action,*current));
            CHECK(!G::decode(*packed,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Disabled));
            auto malformed=*packed;malformed.push_back(0);
            CHECK(!G::decode(malformed,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1));
            malformed=*packed;malformed.pop_back();
            CHECK(!G::decode(malformed,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1));
            auto wrong=env;wrong.grips.push_back(wrong.grips[0]);
            CHECK(!G::encode(wrong,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1));
            wrong=env;wrong.grips[0].previous.sequence++;
            CHECK(!G::encode(wrong,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1));
            // A terminal action on the activation frame (native motor
            // grip loss) must resolve the new descriptor, not claim a hold.
            auto terminalPacket=*packet;
            auto& terminal=*terminalPacket.seed.members[0].action;
            terminal.ticket.active=false;terminal.ticket.held=0;
            terminal.clip.phase=ClipPhase::Finished;
            auto terminalBytes=W::encode(terminalPacket,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(terminalBytes);
            auto terminalEnv=env;terminalEnv.topology=*terminalBytes;
            auto terminalCutover=G::encode(terminalEnv,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(terminalCutover);
            auto terminalHydrated=W::decode(*terminalBytes,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1,resolve);
            CHECK(terminalHydrated&&terminalHydrated->seed.members[0].action&&!terminalHydrated->seed.members[0].action->ticket.active);
            G::PinnedCutover pin;
            CHECK(!pin.pin(b,*packet,env.grips,clientRoster,1,runtime.transportProfile()));
            CHECK(pin.pin(nb,*packet,env.grips,clientRoster,1,runtime.transportProfile()));
            CHECK(pin.pending()&&pin.frame()==before+1);
            CHECK(!pin.pin(nb,*packet,env.grips,clientRoster,1,runtime.transportProfile()));
            CHECK(pin.view(b,1).empty()&&pin.view(nb,2).empty());
            const auto pinnedView=pin.view(nb,1);
            CHECK(pinnedView.size()==packed->size()&&std::equal(pinnedView.begin(),pinnedView.end(),packed->begin()));
            CHECK(!pin.installed(1)&&pin.pending());
            const auto retry=pin.view(nb,1);
            CHECK(retry.size()==pinnedView.size()&&std::equal(pinnedView.begin(),pinnedView.end(),retry.begin()));
            CHECK(pin.installed(2)&&!pin.pending()&&pin.view(nb,1).empty());
            C::FixedProfile fixed({17,identity.fieldEpoch,9,1,1,0,0},{},W::Profile::Legacy,W::Profile::Legacy,
                 runtime.transportProfile(),W::TraversalReceipt::Version1,W::TraversalReceipt::Version1,liveResolve);
            const auto& seed=packet->seed;
            C::NPStamp np{int32_t(seed.epoch),int32_t(seed.frame),int32_t(seed.revision),int32_t(seed.geometryRevision),
                int32_t(seed.nativeOrigin),int32_t(p1.id),true};
            CHECK(!fixed.decodeNP(*topology,fixed.protocol(),np,clientRoster));
            CHECK(fixed.awaitsGripDependency(*topology,fixed.protocol(),np,clientRoster,b,before));
            CHECK(!fixed.awaitsGripDependency(*topology,fixed.protocol(),np,clientRoster,nb,before+1));
            auto fake=np;fake.authority=false;CHECK(!fixed.awaitsGripDependency(*topology,fixed.protocol(),fake,clientRoster,b,before));
            fake=np;fake.own=2;CHECK(!fixed.awaitsGripDependency(*topology,fixed.protocol(),fake,clientRoster,b,before));
            CHECK(!fixed.awaitsGripDependency(*topology,fixed.protocol(),np,clientRoster,b,before+1));
            CHECK(!fixed.awaitsGripDependency(*topology,C::ScaledNP,np,clientRoster,b,before));
            CHECK(!fixed.awaitsGripDependency(malformed,fixed.protocol(),np,clientRoster,b,before));
            // Exact transfer framing, local canonical field decode and actual
            // replica CAS. No active index mutation before CAS or on reject.
            C::TransferId ch{17,identity.fieldEpoch,9,1,1,0,0};
            C::PartHeader header{{17,identity.fieldEpoch,9,1,1,2,2},1,0,1,{},runtime.transportProfile()};
            C::CutoverReceipt receiver(ch,{},W::Profile::Legacy,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);
            CHECK(receiver.part(header,*packed,clientRoster));
            CHECK(receiver.part(header,*packed,clientRoster));
            auto wrongHeader=header;wrongHeader.id.player=2;CHECK(!receiver.part(wrongHeader,*packed,clientRoster));
            auto delta=Codec::encode(nb,A::j3wire::Kind::Delta,*active);CHECK(delta);
            const auto priorIndex=index->current;
            auto nextDecoded=Codec::decode(*delta,identity,replica.committedRoot(),false);CHECK(nextDecoded.value);
            auto invalidEnvelope=env;invalidEnvelope.grips[0].center.x+=1;
            auto invalidBytes=G::encode(invalidEnvelope,W::Profile::Legacy,runtime.transportProfile(),W::TraversalReceipt::Version1);CHECK(invalidBytes);
            CHECK(replica.stage(nextDecoded.value,*invalidBytes,clientRoster)!=J::Code::Pending);
            CHECK(index->current==priorIndex&&priorIndex->size()==1&&replica.committedBound()->id==b->id);
            rejectRender=true;
            CHECK(replica.stage(nextDecoded.value,receiver.forTransfer(header.id),clientRoster)!=J::Code::Pending);
            CHECK(index->current==priorIndex&&replica.committedBound()->id==b->id);
            rejectRender=false;
            CHECK(replica.stage(nextDecoded.value,receiver.forTransfer(header.id),clientRoster)==J::Code::Pending);
            CHECK(index->current==priorIndex&&!replica.interactive()&&replica.committedBound()->id==b->id);
            for(int i=0;i<8&&!replica.presentationReady();++i){auto code=replica.pump(clientRoster);CHECK(code==J::Code::Pending||code==J::Code::Ok);}
            CHECK(replica.presentationReady()&&!replica.npAuthorized()&&index->current!=priorIndex&&index->current->size()==2);
            CHECK(replica.committedBound()->id==nb->id);
            CHECK(index->current->resolve(closure->stamp(),member,before,stamp));
            CHECK(index->current->resolve(nc->stamp(),member,before+1,stamp));
            CHECK(replica.alignAuthority(*topology,clientRoster)&&replica.interactive());
            const auto state=replica.gameplay(clientRoster);CHECK(state&&state->members[0].action&&D::sameAction(*state->members[0].action,*current));
            CHECK(replica.confirmExact(*topology,clientRoster));
            std::cout<<"CP76 replica CAS/NP PASS profile="<<side<<" bytes="<<packed->size()<<std::endl;
            std::cout<<"CP75 cutover envelope bytes="<<packed->size()<<std::endl;
        }

        std::cout<<"cutover-only transfer bytes="<<bytes->size()<<std::endl;

        CHECK(proof->previous.bundle!=proof->next.bundle&&proof->materialReads>0);
        CHECK(proof->visited<=512&&proof->edgeVisits<=65536);
        auto bad=*held;bad.ticket.plan.targets[0].parameter=.5;
        CHECK(!oldField->proveStaticGrip(*nf,bad,p,savedCenter));
        bad=*held;bad.ticket.lastTick--;CHECK(!oldField->proveStaticGrip(*nf,bad,p,savedCenter));
        bad=*held;bad.suspended=true;CHECK(!oldField->proveStaticGrip(*nf,bad,p,savedCenter));
        bad=*held;bad.ticket.held=0;CHECK(!oldField->proveStaticGrip(*nf,bad,p,savedCenter));
        bad=*held;bad.definition.gripOffsets[1].x+=cell;CHECK(!oldField->proveStaticGrip(*nf,bad,p,savedCenter));
        auto wrong=p;wrong.outwardSide=-1;CHECK(!oldField->proveStaticGrip(*nf,*held,wrong,savedCenter));
        CHECK(!oldField->proveStaticGrip(*nf,*held,p,savedCenter,1,4096,65536));
        CHECK(!oldField->proveStaticGrip(*nf,*held,p,savedCenter,512,1,65536));
        CHECK(!oldField->proveStaticGrip(*nf,*held,p,savedCenter,512,4096,1));
        CHECK(!oldField->proveStaticGrip(*oldField,*held,p,savedCenter));
        CHECK(!nf->proveStaticGrip(*oldField,*held,p,savedCenter));
        std::cout<<"proof oldRun="<<proof->before.run.a.x<<","<<proof->before.run.b.x
            <<" newRun="<<proof->after.run.a.x<<","<<proof->after.run.b.x
            <<" cells="<<proof->materialReads<<" edges="<<proof->edgeVisits<<std::endl;
    }
    const bool expect=far&&mode==1;
    CHECK(cut.grips.size()==size_t(expect));
    if(mode==1)CHECK(policyCalls==1);
    else CHECK(policyCalls==0);
    if(expect){
        auto action=world.traversalAction(p1);CHECK(action&&action->ticket.active&&action->ticket.held==1);
        CHECK(action->ticket.plan.sequence==held->ticket.plan.sequence&&action->ticket.plan.startTick==held->ticket.plan.startTick);
        CHECK(action->clip.asset==held->clip.asset&&action->clip.assetRevision==held->clip.assetRevision);
        CHECK(D::sameRef(action->ticket.plan.targets[0],proof->next));
        CHECK(D::sameRef(cut.grips.front().proof.next,proof->next)&&cut.grips.front().pawn==p1);
        // The real committed native bundle is hidden until renderer pump.
        // Its general support query stays closed; only the migrated exact
        // old sequence may submit a new accepted held interval.
        CHECK(!runtime.interactive()&&!runtime.support(proof->after.feature,newBundle));
        const auto reboundSupport=runtime.retainedGripSupport(p1,*action,proof->after);CHECK(reboundSupport);
        CHECK(!runtime.retainedGripSupport(p1,*held,t.descriptor));
        auto wrongDesc=proof->after;wrongDesc.parameter=ParameterOne/2;
        CHECK(!runtime.retainedGripSupport(p1,*action,wrongDesc));
        auto wrongState=*action;wrongState.ticket.plan.sequence++;
        CHECK(!runtime.retainedGripSupport(p1,wrongState,proof->after));
        CHECK(!runtime.retainedGripSupport(p2,*action,proof->after));
        auto accepted=make(world.tick()+1,Phase::Attached);
        accepted.state.ticket.plan=action->ticket.plan;
        accepted.drive->support=*reboundSupport;
        accepted.drive->command.support=proof->next;accepted.drive->command.receipt=nb->id.content.job;
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,accepted})==D::SubmitResult::Accepted);
        CHECK(clock.submit(clock.nextNative(),{p2,600,0,true})==D::SubmitResult::Accepted);
        const auto hiddenStep=runtime.step(clock.nextNative(),events);
        CHECK(hiddenStep.stepped&&!hiddenStep.committed&&!hiddenStep.interactive);
        const auto afterHeld=world.traversalAction(p1);
        CHECK(afterHeld&&afterHeld->ticket.active&&afterHeld->ticket.plan.sequence==17);
        const auto& used=clock.lastUsed();
        CHECK(used.size()==2&&!used[0].missing&&used[0].input.traversal&&used[1].missing&&!used[1].input.active);
        CHECK(runtime.retainedGripSupport(p1,*afterHeld,proof->after));
        // Explicit terminal release accepted through the same narrow gate.
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,D::abortTraversal(*afterHeld,world.tick()+1)})==D::SubmitResult::Accepted);
        CHECK(runtime.step(clock.nextNative(),events).stepped);
        auto ended=world.traversalAction(p1);CHECK(ended&&!ended->ticket.active);
        CHECK(!clock.lastUsed()[0].missing&&!runtime.retainedGripSupport(p1,*ended,proof->after));
        const auto visibility=runtime.pump(); CHECK((visibility==J::Code::Ok||visibility==J::Code::Pending)&&runtime.healthy()&&runtime.interactive());
        std::cout<<"CP78 hidden exact grip, neutral other input and release PASS profile="<<side<<std::endl;

    }else {CHECK(!world.traversalAction(p1));CHECK(runtime.pump()==J::Code::Ok&&runtime.interactive());}
    std::cout<<"CP74 profile "<<side<<" far="<<far<<" mode="<<mode<<" proof="<<bool(proof)<<" retained="<<expect<<" PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP78 hidden exact grip and terminal receipt checks"<<std::endl;
}
