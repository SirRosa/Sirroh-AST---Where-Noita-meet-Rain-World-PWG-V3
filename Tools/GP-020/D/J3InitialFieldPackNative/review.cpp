// CP102: exact attached candidate and mixed agreement controls. Portable only.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "CP102PriorAgreement.h"
#include "J3RepairPacking32.h"
#include "J3TransferWindow32.h"
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    check("existing exact authored attached field",local&&a);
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
    check("actual single common owner commits attached canonical field",h.init(500,stage,reserve,true));
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("existing neutral finalize",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev));
    auto bound=h.runtime->bundle()->bound;
    auto packet=h.runtime->captureSelected(h.registry(),257,roster);
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto raw=Codec::encode(bound,Kind::Snapshot);
    check("actual canonical initial snapshot and existing authority packet",raw&&packet&&bound->id.content.nextTx==1&&
        bound->id.content==local->id&&packet->geometry.digest==bound->id.content.digest);
    const auto hash=h.w.stateHash();const auto tick=h.w.tick();const auto root=h.owner->diagnosticRoot();
    auto old=c::packRepairField(*raw,c::fieldPackingAllowed(true,1,false));
    auto packed=c::packRepairField(*raw,c::fieldPackingAllowed(true,1,true));
    check("existing initial path remains byte-identical",old&&*old==*raw);
    check("existing repair-only codec can reduce same actual snapshot in isolated review",
          packed&&packed->size()<raw->size()&&c::hasFieldMagic(*packed,c::RepairMagic));
    auto expanded=c::unpackRepairField(*packed,c::fieldPackingAllowed(true,1,true));
    check("actual exact lossless expansion",expanded&&*expanded==*raw);
    check("legacy tx1 packed envelope refused",!c::unpackRepairField(*packed,c::fieldPackingAllowed(true,1,false)));
    for(bool attached:{false,true}){
        check("both profiles retain repair snapshot",c::fieldPackingAllowed(true,2,attached));
        check("zero transaction and all delta packing denied",!c::fieldPackingAllowed(true,0,attached)&&
              !c::fieldPackingAllowed(false,1,attached)&&!c::fieldPackingAllowed(false,2,attached));
        auto deltaPath=c::packRepairField(*raw,c::fieldPackingAllowed(false,2,attached));
        check("delta packing disabled and raw passthrough preserved",deltaPath&&*deltaPath==*raw&&
            !c::unpackRepairField(*packed,c::fieldPackingAllowed(false,2,attached)));
    }
    auto expected=c::deriveInitialAttached(a->unbound,local,roster);
    c::TransferId ch{17,1,9,257,1,0,0};
    auto prior=expected?c::priorAttachedAgreement(ch,*expected,roster,local):std::nullopt;
    auto current=expected?c::attachedAgreement(ch,*expected,roster,local):std::nullopt;
    check("actual previous and current agreement bind different field capability",prior&&current&&
          prior->valid()&&current->valid()&&prior->protocol==current->protocol&&prior->contract!=current->contract);
    check("exact agreement rejects both mixed directions before ready",!c::exactAttachedReady(*prior,*current,ch)&&
          !c::exactAttachedReady(*current,*prior,ch));
    check("each homogeneous agreement retains exact owner ready",c::exactAttachedReady(*current,*current,ch)&&
          c::exactAttachedReady(*prior,*prior,ch));
    f::a2::j3wire::Identity id{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=Codec::decode(*expanded,id,{},true);
    check("independent canonical codec validates exact content and digest",verified.value&&
          verified.value->bound()->id==bound->id&&verified.value->bound()!=bound);
    auto bad=*packed;bad[4]=0;bad[5]=0;bad[6]=0;bad[7]=0;
    check("invalid expansion size rejected before reconstruction",!c::unpackRepairField(bad,true));
    // Existing bounded framing/assembly and transfer window, no change to
    // PartMax, FieldMax, timeout, credits or authentication.
    const c::TransferId transfer{17,1,9,257,1,1,1};
    auto reassemble=[&](const std::vector<uint8_t>& v)->std::optional<std::vector<uint8_t>>{
        c::FieldAssembler receiver(transfer);c::TransferWindow window;
        const uint16_t count=uint16_t((v.size()+c::PartMax-1)/c::PartMax);
        if(!window.begin(transfer.serial,count))return {};
        const auto now=std::chrono::steady_clock::now();
        if(!c::emitField(transfer,v,[&](const c::PartHeader& h,std::span<const uint8_t> b){
            auto next=window.next();if(!next||*next!=h.index)return false;
            auto status=receiver.accept(h,b,now);
            if(status!=(h.index+1==h.count?c::PartStatus::Complete:c::PartStatus::Pending))return false;
            auto ack=window.ack(transfer.serial,h.index);
            return ack==(h.index+1==h.count?c::AckProgress::Complete:c::AckProgress::Progress);
        })||!window.complete())return {};
        return receiver.take();
    };
    auto r=reassemble(*raw);auto q=reassemble(*packed);
    check("actual original and review payloads pass same bounded framing",r&&q&&*r==*raw&&*q==*packed);
    check("same existing assembly returns exact canonical bytes after review unpack",c::unpackRepairField(*q,true)==raw);
    check("no authority, world tick, or field root mutation from review",h.w.stateHash()==hash&&h.w.tick()==tick&&h.owner->diagnosticRoot()==root);
    std::cout<<"CP102_FIELD_BUDGET raw="<<raw->size()<<" packed="<<packed->size()
        <<" raw_parts="<<(raw->size()+c::PartMax-1)/c::PartMax<<" packed_parts="<<(packed->size()+c::PartMax-1)/c::PartMax
        <<" saved_payload_bytes="<<raw->size()-packed->size()<<" legacy_initial_gate_preserved=1 mixed_agreement_refused=1"<<std::endl;
    std::cout<<"CP102_PACK_CANDIDATE_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"CP102_ABORT "<<e.what()<<std::endl;return 1;}}
