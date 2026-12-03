// DEC-022: four new observations on the same exact attached R07 lease.
// No legacy scenario, destruction, CP112/CP114 suite replay or native claim.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "Query.h"
namespace tr=pwg::field::traversal;
using S=tr::Status;using G=tr::GateDecision;
using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
using P=wire::Profile;
#include "CConsumerAdapter.h"
#include "CP114IndependentOracle.h"

static void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void observe(const char* label,bool pass){
    ++total;fail+=!pass;
    std::cout<<"DEC022_CASE "<<label<<" "<<(pass?"PASS":"FAIL")<<std::endl;
}
int main(){try{
    // Exact CP114 authored fixture, owner reserve and neutral finalize.
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto authored=c::authoredAttachedFixture(local,spec,roster);
    auto expected=authored?c::deriveInitialAttached(authored->unbound,local,roster):std::nullopt;
    require(expected&&expected->fixedContent,"setup independently derived fixed attached contract");
    Fixture h;
    auto stage=[&](World& w,const j::Root& staging){
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*authored,roster);
    };
    auto reserve=[&](Fixture& x){return x.runtime->reserveAttached(authored->unbound,roster,P::Attached,P::Attached);};
    require(h.init(500,stage,reserve,true),"setup actual R07 common attached owner");
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    require(h.runtime->finalizeAttached(h.registry(),257,roster,h.ev),"setup existing neutral finalize");
    const auto host=h.runtime->bundle()->bound;
    const auto packet=h.runtime->captureSelected(h.registry(),257,roster);
    const auto raw=Codec::encode(host,Kind::Snapshot);
    const auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    require(raw&&bytes&&packet->assembly&&packet->geometry.transaction==1&&host->id.content.nextTx==1&&
        packet->assembly->anchorFeature==expected->binding.anchorFeature&&host->id.content==local->id,
        "setup exact fixed tx1 and anchor");
    auto contract=std::make_shared<const c::AttachedAdmission>(*expected);
    f::a2::j3wire::Identity id{host->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=Codec::decode(*raw,id,{},true);
    require(verified.value&&verified.value->bound()!=host,"setup independent decoded field");
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,contract,P::Attached,P::Attached);
    require(replica.stage(verified.value,*bytes,roster)==j::Code::Pending&&
        replica.pump(roster)==j::Code::Pending,"setup actual local CAS");
    const auto lease=replica.committedBound();
    require(lease&&lease!=host&&lease->finalRoot!=host->finalRoot&&
        lease->id==host->id&&lease->finalRoot==replica.committedRoot()&&
        replica.matchesCommittedAuthority(*packet,roster),"setup exact independent local lease");
    const auto closure=c::GeometryClosure::deriveVerified(lease);
    require(closure&&closure->matches(*packet)&&
        closure->anchorMatches(expected->feature,expected->binding.anchorFeature,expected->surface,*packet),
        "setup existing attached anchor admission");
    // Accepted standing geometry profile only: floor top, not underside
    // anchor, not actual 30/80 attached capsule or an AST action profile.
    const auto tick=replica.confirmedFrame();
    const auto q=candidate(lease,tick,11);
    require(q.status==S::GeometryOnly&&q.batch&&q.batch->candidates().size()==1,"setup exact floor query");
    const auto& batch=*q.batch;const auto& feature=batch.candidates()[0].key;
    const auto* run=lease->finalRoot->resolve(batch.candidates()[0].feature);
    require(run&&run->direction==2&&feature!=expected->feature,"setup full standing descriptor distinct from anchor");
    const auto start=context(lease,tr::Mode::Grounded,tick);
    const auto action=context(lease,tr::Mode::InAction,tick);
    auto live=[&](const j::Root& root,const j::FeatureKey& k,const f::Run& d){return gate(replica,lease,root,k,d);};
    auto validate=[&](bool starting,auto&& g){
        return tr::validateGameplay(batch,0,lease->finalRoot,starting?start:action,starting,g);
    };

    // Four observations only; setup failures are not counted as observations.
    const bool waitingDisplay=!replica.presentationReady()&&!replica.interactive()&&
        validate(true,live)==S::GatePending&&validate(false,live)==S::GatePending;
    require(replica.pump(roster)==j::Code::Ok,"setup PortableMock presentation");
    const bool waitingNP=replica.presentationReady()&&!replica.npAuthorized()&&!replica.interactive()&&
        replica.committedBound()==lease&&validate(true,live)==S::GatePending&&validate(false,live)==S::GatePending;
    observe("01_PENDING_PRESENTATION_OR_NP",waitingDisplay&&waitingNP);
    auto foreign=[&](const j::Root& root,const j::FeatureKey& k,const f::Run& d){return gate(replica,host,root,k,d);};
    observe("02_FOREIGN_LEASE_WHILE_PENDING",replica.presentationReady()&&!replica.npAuthorized()&&
        validate(true,foreign)==S::OwnerRejected&&validate(false,foreign)==S::OwnerRejected&&
        !replica.support(host,feature,*run,roster));

    require(replica.alignAuthority(*bytes,roster)&&replica.interactive()&&
        replica.committedBound()==lease&&replica.committedRoot()==lease->finalRoot,
        "setup coherent exact portable alignment");
    const auto key=oracle(lease,feature,*run,*packet);
    const auto actual=replica.support(lease,feature,*run,roster);
    const auto* seed=replica.gameplay(roster);
    auto witness=topology::FrozenDomain::fromAuthority(packet->seed);
    const bool unique=key&&actual==key&&witness&&witness->binding(*key)&&
        closure->exactSegment(feature,*run,*packet)==key&&seed&&key->epoch==seed->epoch&&
        std::count_if(seed->segments.begin(),seed->segments.end(),[&](const auto& s){
            return s.key==*key&&shapeEq(lease,feature.owner,*run,s);})==1;
    observe("03_EXACT_DESCRIPTOR_GEOMETRY_ONLY",unique&&
        validate(true,live)==S::GeometryOnly&&validate(false,live)==S::GeometryOnly);
    auto wrong=*run;wrong.ghostBefore.x++;
    auto invalid=[&](const j::Root& root,const j::FeatureKey& k,const f::Run& d){
        // Controlled bad descriptor at the real resolver boundary; Query batch
        // remains canonical and its immutable feature is not edited.
        require(runEq(d,*run),"unexpected Query descriptor");
        return gate(replica,lease,root,k,wrong);
    };
    observe("04_WRONG_GHOST_OWNER_REJECTED",replica.interactive()&&
        !replica.support(lease,feature,wrong,roster)&&
        !closure->exactSegment(feature,wrong,*packet)&&
        validate(true,invalid)==S::OwnerRejected&&validate(false,invalid)==S::OwnerRejected);
    std::cout<<"DEC022_RESULT "<<(total-fail)<<"/4 "<<(total==4&&!fail?"PASS":"FAIL")
        <<"; generated attached R07 tx1; PortableMock; no AST/UE/MP\n";
    return total==4&&!fail?0:1;
}catch(const std::exception& e){std::cerr<<"DEC022_SETUP_OR_PROBE_ABORT "<<e.what()<<"\n";return 1;}}
