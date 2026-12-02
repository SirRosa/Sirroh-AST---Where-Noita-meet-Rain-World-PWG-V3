// CP108: actual alternate canonical field, initial packing and compact
// receipt admission using exact native-shaped approach target poses.
// Portable only; no claims about real AST input or native movement.
#include "physical_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3RepairPacking32.h"
#include "J3NPCompact32.h"
#include "J3FixedProfile32.h"
#include "J3TransferWindow32.h"
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    check("shared authored default changes overhead only",spec.overhead==48&&spec.mountX==-640&&spec.floorBottom==2&&spec.floorThickness==1);
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=local?c::authoredAttachedFixture(local,spec,roster):std::nullopt;
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("independent alternate canonical field and actual mount",expected&&expected->fixedContent&&expected->surface.z==480);
    c::AttachedFixtureSpec old=spec;old.overhead=60;
    auto oldLocal=c::previewAttachedFixture(cfg,reg,1,9,old);
    auto oldA=oldLocal?c::authoredAttachedFixture(oldLocal,old,roster):std::nullopt;
    auto oldExpected=oldA?c::deriveInitialAttached(oldA->unbound,oldLocal,roster):std::nullopt;
    c::TransferId ch{17,1,9,257,1,0,0};
    auto oldAgreement=oldExpected?c::attachedAgreement(ch,*oldExpected,roster,oldLocal):std::nullopt;
    auto newAgreement=c::attachedAgreement(ch,*expected,roster,local);
    check("mixed physical fixture agreement rejects both directions",oldAgreement&&newAgreement&&oldAgreement->contract!=newAgreement->contract&&
          !c::exactAttachedReady(*oldAgreement,*newAgreement,ch)&&!c::exactAttachedReady(*newAgreement,*oldAgreement,ch));
    // Exact failed CP107 arrangement is refused by the actual staging API
    // without touching the old canonical lease or staging any assembly.
    c::AttachedFixtureSpec mid=spec;mid.mountX=-340;
    auto midLocal=c::previewAttachedFixture(cfg,reg,1,9,mid);
    auto midA=midLocal?c::authoredAttachedFixture(midLocal,mid,roster):std::nullopt;
    check("centered mount itself derives independently",bool(midA));
    World blocked(9,4,8*1024*1024,61);
    check("actual B037 start capsules constructed in disposable world",blocked.capsule(k(1),{-440,126},30,86,80)&&
        blocked.capsule(k(2),{-240,126},30,86,80)&&blocked.setPawn(k(1))&&blocked.setPawn(k(2)));
    auto footprint=hybrid::attachedFootprints(midA->descriptor);
    check("actual payload footprint overlaps both current starts",footprint&&
        (*footprint)[1].bounds.lo.x==-440&&(*footprint)[1].bounds.hi.x==-240&&
        (*footprint)[1].bounds.lo.z<212&&(*footprint)[1].bounds.hi.z>40);
    check("actual stage guard refuses centered mount before any new body or tick",!c::stageAuthoredAttached(blocked,*midA,roster)&&
        blocked.highWater()==2&&blocked.tick()==0&&!blocked.valid(k(10)));
    // No rerun of already accepted H movement. Changed risk is row48
    // agreement + actual owner commit + packed initial transfer + exact NP5.
    Fixture h;
    auto stage=[&](World& w,const j::Root& staging){
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*a,roster);
    };
    auto reserve=[&](Fixture& x){return x.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached);};
    check("exact H target positions admit actual unstepped single owner",h.init(500,stage,reserve,true)&&h.clock->attachedPending());
    bool noEarly=true;
    for(uint64_t f=2;f<=52;++f){
        auto n=h.clock->nextNative();
        for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input");
        if(!h.step(1))throw std::runtime_error("actual common step");
        h.runtime->pump();noEarly&=!h.runtime->captureSelected(h.registry(),257,roster);
    }
    check("pending actual alternate owner no early receipt",noEarly&&h.w.tick()==52);
    h.mock->holdVisibility=false;for(int i=0;i<4;++i)h.runtime->pump();
    check("actual alternate owner finalizes after delayed display",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev));
    auto bound=h.runtime->bundle()->bound;
    auto packet=h.runtime->captureSelected(h.registry(),257,roster);
    auto hostAgreement=c::attachedAgreement(ch,*h.runtime->selectedAttached(),roster,bound->source);
    check("actual host and independently derived client agree on alternate fixture",hostAgreement&&newAgreement&&
        c::exactAttachedReady(*hostAgreement,*newAgreement,ch));
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto raw=Codec::encode(bound,Kind::Snapshot);
    auto packed=raw?c::packRepairField(*raw,c::fieldPackingAllowed(true,1,true)):std::nullopt;
    auto expanded=packed?c::unpackRepairField(*packed,true):std::nullopt;
    check("real alternate field reduces in existing envelope and expands exactly",raw&&packed&&expanded==raw&&packed->size()<raw->size()&&
         c::hasFieldMagic(*packed,c::RepairMagic));
    f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=Codec::decode(*expanded,identity,{},true);
    check("actual independent alternate canonical codec matches exact digest",verified.value&&verified.value->bound()!=bound&&
        verified.value->bound()->id==bound->id&&bound->id.content==local->id&&packet&&packet->geometry.digest==local->id.digest);
    auto bytes=wire::encode(*packet,P::Attached);
    auto np=bytes?c::npcompact::pack(*bytes):std::nullopt;
    auto decoded=np?c::npcompact::unpack(*np,bytes->size()):std::nullopt;
    check("actual alternate NP5 compact receipt exact",bytes&&np&&decoded==bytes);
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    auto replica=std::make_unique<c::ClientReplica>(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,
         contract.attached(),P::Attached,P::Attached);
    check("actual independent client installs and aligns alternate receipt",
        replica->stage(verified.value,*decoded,roster)==j::Code::Pending&&
        replica->pump(roster)==j::Code::Pending&&replica->pump(roster)==j::Code::Ok&&
        replica->alignAuthority(*decoded,roster)&&replica->interactive()&&replica->confirmedFrame()==52);
    auto oldReplica=std::make_unique<c::ClientReplica>(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,
        std::make_shared<const c::AttachedAdmission>(*oldExpected),P::Attached,P::Attached);
    check("old fixture cannot install new actual content or open prediction",oldReplica->stage(verified.value,*decoded,roster)!=j::Code::Pending&&
          !oldReplica->interactive());
    check("actual bounded client predicts only next ordinary frame",replica->advance({k(2),0,0,false},roster)&&
        replica->gameplay(roster)&&replica->gameplay(roster)->frame==53&&h.w.tick()==52);
    replica->closeMembership();
    check("closed client cannot advance",!replica->advance({k(2),0,0,false},roster));
    std::cout<<"CP108_PHYSICAL_FIELD raw="<<raw->size()<<" packed="<<packed->size()
        <<" parts="<<(packed->size()+c::PartMax-1)/c::PartMax<<" np_raw="<<bytes->size()<<" np_packed="<<np->size()<<std::endl;
    std::cout<<"CP108_PHYSICAL_FIXTURE_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"CP108_ABORT "<<e.what()<<std::endl;return 1;}}
