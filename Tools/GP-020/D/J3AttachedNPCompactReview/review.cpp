// CP81: one actual authority world; local expectation has no solver.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "NPCompact32.h"
#include <random>
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    check("pure local prepared field uses canonical worker no solver",local&&local->base->transaction()==0&&
        local->unboundPreview->transaction()==1&&terrain::digest::validateContent(*local));
    auto a=c::authoredAttachedFixture(local,spec,roster);
    check("actual canonical overhead feature and full-contact authored fixture",a&&a->descriptor.anchor.x==spec.mountX&&
         a->descriptor.anchor.z==595&&a->unbound.binding.anchorFeature==Key{}&&!a->unbound.bodies[1].noContacts);
    auto expected=c::deriveInitialAttached(a->unbound,local,roster);
    c::TransferId ch{17,1,9,257,1,0,0};
    auto agreement=expected?c::attachedAgreement(ch,*expected,roster,local):std::nullopt;
    check("local independently derives exact key and agreement before authority construction",expected&&agreement&&expected->binding.anchorFeature.id);
    auto bad=spec;bad.overhead=3;
    check("floor and overhead clearance invalid before allocation",!c::previewAttachedFixture(cfg,reg,1,9,bad));
    bad=spec;bad.mountX=0;
    check("non-authored mount position invalid before allocation",!c::previewAttachedFixture(cfg,reg,1,9,bad));
    auto wrong=roster;wrong[1].capsule=k(3);
    check("unreviewed initial native body identity refused",!c::authoredAttachedFixture(local,spec,wrong));
    bad=spec;bad.overhead=61;
    check("missing local actual overhead contour rejected",!c::authoredAttachedFixture(local,bad,roster));
    // A real staging-world overlap refuses before adding H; no mutation.
    {
        World w(9,4,8*1024*1024,61);
        check("overlap staging fixture",w.capsule(k(1),{spec.mountX,265},30,80,80)&&w.capsule(k(2),{400,160},30,80,80));
        const auto high=w.highWater();auto hash=w.stateHash();
        check("actual capsule footprint overlap before adding any H body",!c::stageAuthoredAttached(w,*a,roster)&&
              w.highWater()==high&&w.stateHash()==hash);
    }
    Fixture authority;
    Key actualKey{};
    auto stage=[&](World& w,const j::Root& staging){
        // Verify actual staging resident cells against independent local
        // preview; no authority key learned from client or receipt.
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*a,roster);
    };
    auto reserve=[&](Fixture& x){
        if(!x.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached))return false;
        actualKey=x.runtime->reservedAttached()->binding.anchorFeature;
        return true;
    };
    check("actual single authority world stages and commits authored fixture",authority.init(500,stage,reserve,true));
    const auto host=authority.runtime->bundle()->bound;
    auto authorityAuthored=c::authoredAttachedFixture(host->source,spec,roster);
    auto authorityExpected=authorityAuthored?c::deriveInitialAttached(authorityAuthored->unbound,host->source,roster):std::nullopt;
    auto hostAgreement=authorityExpected?c::attachedAgreement(ch,*authorityExpected,roster,host->source):std::nullopt;
    check("actual canonical owner preparation matches transient pure local expectation",host->source!=local&&
         host->id.content==local->id&&actualKey==expected->binding.anchorFeature&&hostAgreement==agreement);
    authority.mock->holdVisibility=false;
    for(int i=0;i<4;++i)authority.runtime->pump();
    check("same existing authority finalizes display barrier",authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev));
    auto packet=authority.runtime->captureSelected(authority.registry(),257,roster);
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    check("local expectation admits actual authority without any scout solver",packet&&bytes&&contract.decode(*bytes,roster)&&
          packet->assembly->anchorFeature==actualKey);
    check("actual and independent full canonical initial content pinned",expected->fixedContent&&
         authority.runtime->selectedAttached()->fixedContent==expected->fixedContent&&*expected->fixedContent==packet->geometry.digest);
    auto altered=*packet;altered.geometry.digest[0]^=1;
    auto forged=wire::encode(altered,P::Attached);
    check("valid attached wire with forged unrelated canonical field digest refused",forged&&wire::decode(*forged,P::Attached)&&
        !contract.decode(*forged,roster));
    c::PartHeader header{{17,1,9,257,1,1,packet->geometry.transaction},128,0,1,{}};
    check("wrong digest rejected before first part serial acceptance",contract.acceptsFirst(header,*bytes,roster)&&
        !contract.acceptsFirst(header,*forged,roster));
    auto other=*expected;other.fixedContent=altered.geometry.digest;
    check("independent agreement refuses inconsistent fixed content pin",!c::attachedAgreement(ch,other,roster,local));
    c::CutoverReceipt cutover(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    check("actual cutover receipt rejects forged digest and still admits exact part",!cutover.part(header,*forged,roster)&&
        cutover.part(header,*bytes,roster));
    namespace z=c::npcompact;
    size_t maxRaw=0,maxPacked=0,minSaved=SIZE_MAX;
    for(int i=0;i<180;++i){
        if(i)check("same common clock advances real owner for receipt packing",authority.runtime->step(authority.clock->nextNative(),authority.ev).stepped);
        auto p=authority.runtime->captureSelected(authority.registry(),257,roster);
        check("actual complete attached authority receipt",bool(p));
        auto raw=wire::encode(*p,P::Attached);
        auto compact=raw?z::pack(*raw):std::nullopt;
        auto round=compact?z::unpack(*compact,raw->size()):std::nullopt;
        c::NPStamp stamp{int32_t(p->seed.epoch),int32_t(p->seed.frame),int32_t(p->seed.revision),
                         int32_t(p->seed.geometryRevision),int32_t(p->seed.nativeOrigin),2,true};
        check("byte-identical full NP receipt restored, exact profile and outer stamp still checked",
            raw&&compact&&round&&*raw==*round&&contract.decodeNP(*round,c::AttachedNP,stamp,roster));
        maxRaw=std::max(maxRaw,raw->size());maxPacked=std::max(maxPacked,compact->size());
        check("measured authored fixture packing saves bytes without quantization",compact->size()<raw->size());
        minSaved=std::min(minSaved,raw->size()-compact->size());
    }
    std::cout<<"CP87_ACTUAL_RECEIPT_BYTES samples=180 max_raw="<<maxRaw<<" max_packed="<<maxPacked<<" min_saved="<<minSaved
             <<" outer_np_header_not_included=1\n";
    auto compact=z::pack(*bytes);
    check("truncated payload denied",!z::unpack(std::span<const uint8_t>(*compact).first(compact->size()-1),bytes->size()));
    auto extra=*compact;extra.push_back(128);check("trailing expansion denied",!z::unpack(extra,bytes->size()));
    check("raw underflow/overcap rejected before allocation",!z::unpack(*compact,wire::HeaderBytes-1)&&
          !z::unpack(*compact,z::rawCap()+1)&&!z::pack(wire::Bytes(z::rawCap()+1,0)));
    check("wrong exact raw length denied",!z::unpack(*compact,bytes->size()-1)&&!z::unpack(*compact,bytes->size()+1));
    wire::Bytes zeros(wire::HeaderBytes,0),noncanonical;
    for(size_t n=0;n<zeros.size();++n)noncanonical.push_back(128);
    check("alternate noncanonical form rejected",!z::unpack(noncanonical,zeros.size()));
    auto forgedPacked=z::pack(*forged);auto forgedRaw=z::unpack(*forgedPacked,forged->size());
    check("valid byte packing cannot authorize wrong full canonical digest",forgedRaw&&*forgedRaw==*forged&&!contract.decode(*forgedRaw,roster));
    // Fuzz arbitrary bounded byte streams. This proves lossless framing,
    // not that arbitrary bytes are a valid authority packet.
    std::mt19937 rng(82387);
    for(size_t n=wire::HeaderBytes;n<=z::rawCap();n+=17){
        for(int mode=0;mode<4;++mode){
            wire::Bytes v(n);
            for(size_t j=0;j<n;++j)v[j]=mode==0?uint8_t(rng()):mode==1?0:mode==2?uint8_t((j%3)?0:rng()):uint8_t(1+(rng()%255));
            auto c=z::pack(v);auto u=c?z::unpack(*c,v.size()):std::nullopt;
            if(!c||!u||*u!=v||c->size()>z::encodedCap())throw std::runtime_error("bounded packing roundtrip");
        }
    }
    check("all bounded deterministic byte fuzz roundtrips",true);
    wire::Bytes maximum(z::rawCap(),255);auto pmax=z::pack(maximum);
    check("worst-case incompressible exact max packet fits explicit bound and reconstructs",
        pmax&&pmax->size()==z::encodedCap()&&z::unpack(*pmax,maximum.size())==std::optional<wire::Bytes>(maximum));
    std::cout<<"CP87_COMPACT_REVIEW_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP87_COMPACT_REVIEW_ABORT "<<e.what()<<"\n";return 1;}}
