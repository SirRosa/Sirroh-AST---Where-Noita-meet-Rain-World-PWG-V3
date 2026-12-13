// CP122 offline: actual canonical step-course geometry and live native
// two-pawn plan values; measure packet-local compression, not Unreal NP bits.
#include "WorldField/GP050/StepCourse.h"
#include "Physics2D/GP020Wire/TopologyWire32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
namespace F=pwg::field;
namespace S=pwg::gp050::stepcourse;
namespace W=d32::wire;
namespace J=d32::terrain::j3;
using namespace d32;
using namespace d32::topology;
using TP=pwg::j3transport::Profile;
static constexpr Key A{1,1},B{1,2};
static constexpr auto V=W::TraversalReceipt::Version3Steps;
static constexpr auto V2=W::TraversalReceipt::Version2Owners;
static Seed Build(TP tp){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
    cfg.side=128;cfg.cellCmNumerator=10;cfg.cellCmDenominator=1;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    assert(reg);
    auto chunks=F::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);assert(S::Prepare(cfg,*reg,chunks));
    auto store=F::FieldStore::create(cfg,reg,std::move(chunks));assert(store);
    auto c=F::a2::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
    assert(c.error==F::a2::j1prep::Error::None&&c.content&&c.content->runs==44);
    Seed s{};s.epoch=1;s.frame=0;s.revision=1;s.geometryRevision=1;s.originId=1;s.ownPlayer=11;s.nativeOrigin=0;s.transportProfile=tp;
    s.bodies={{A,Shape::Capsule,{30,86},80,0,true,false,{{-400,126},{}}},
              {B,Shape::Capsule,{30,86},80,0,true,false,{{400,126},{}}}};
    auto cv=[](const auto& p){return XZ{float(p.x*100.),float(p.z*100.)};};
    uint64_t id=2;
    for(const auto& owner:c.content->geometry)for(const auto& r:owner.runs)
        s.segments.push_back({{1,++id},cv(r.a),cv(r.b),true,cv(r.ghostBefore),cv(r.ghostAfter),0});
    s.high=id;s.members={{11,1,A,0,{A,0,0,false},0},{12,1,B,0,{B,0,0,false},0}};
    assert(valid(s));return s;
}
static void Run(TP tp){
    auto s=Build(tp);
    ContinuousDomainState init{s.epoch,s.frame,s.geometryRevision,{{A,{}},{B,{}}}};
    auto host=FrozenDomain::fromAuthority(s,&init);assert(host);
    size_t maxRaw=0,maxPacked=0,maxOverhead=0,maxBoth=0,n=0,activeSamples=0,both=0,np11=0;
    const J::Roster roster{{{11,1,A,30,86,80},{12,1,B,30,86,80}}};
    W::ActionResolver resolver=[](const W::GeometryStamp&,const Member&,uint64_t,const W::ActionStamp&)->std::optional<W::ActionDependency>{return {};};
    std::unique_ptr<J::FixedProfile> contract;
    std::optional<W::Packet> previous;
    if(tp==TP::Scaled){
        contract=std::make_unique<J::FixedProfile>(J::TransferId{1,1,1,11,1,1,1},nullptr,W::Profile::Legacy,W::Profile::Legacy,tp,V,V,resolver);
        assert(contract->protocol()==11);
        bool refused=false;
        try{J::FixedProfile mismatch({1,1,1,11,1,1,1},nullptr,W::Profile::Legacy,W::Profile::Legacy,tp,V,V2,resolver);}
        catch(const std::invalid_argument&){refused=true;}
        assert(refused);
        assert(J::npProtocol(W::Profile::Attached,tp,V)==0);
        assert(!J::npcompact::archiveCodec(2,J::npcompact::Mode::TraversalScaled));
    }
    for(int i=0;i<600;++i){
        float v=i<30?0.f:i<315?145.f:-145.f;
        assert(host->step(host->receipt().frame+1,{{A,-v,0,v!=0},{B,v,0,v!=0}}));
        auto side=host->experimentalStepsAt(host->receipt().frame);assert(side);
        W::Packet p{};p.geometry.world=1;p.geometry.fieldEpoch=1;p.geometry.transaction=1;p.geometry.job=1;p.geometry.digest[0]=42;
        p.seed=host->receipt();p.steps=*side;
        size_t active=0;for(auto& x:side->plans)active+=x.second.phase!=0;
        if(contract){
            auto raw=W::encode(p,W::Profile::Legacy,tp,V);assert(raw);
            J::NPStamp stamp{1,int32_t(p.seed.frame),1,1,0,1,true};
            assert(J::npSyntax(*raw,11,stamp)&&!J::npSyntax(*raw,9,stamp)&&!J::npSyntax(*raw,10,stamp));
            assert(contract->decodeNP(*raw,11,stamp,roster));
            assert(!contract->decodeNP(*raw,9,stamp,roster));
            auto bad=p;bad.steps.reset();assert(!contract->admits(bad,roster));
            bad=p;bad.steps->frame++;assert(!contract->admits(bad,roster));
            const auto mode=J::npcompact::Mode::TraversalStepsScaled;
            assert(J::npcompact::archiveCodec(2,mode));
            const auto packed=J::npcompact::packLocal(*raw,W::HeaderBytes,J::npcompact::rawCap(mode));assert(packed);
            assert(J::npcompact::unpackLocal(*packed,raw->size(),W::HeaderBytes,J::npcompact::rawCap(mode))==raw);
            if(previous){
                assert(!contract->prediction(*previous,p.seed,roster));
                assert(!contract->prediction(*previous,p.seed,roster,&*previous->steps));
                assert(contract->prediction(*previous,p.seed,roster,&*p.steps)==raw);
                ++np11;
            }
            previous=p;
        }
        if(!active&&i%15)continue;
        auto raw=W::encode(p,W::Profile::Legacy,tp,V);assert(raw);
        auto old=p;old.steps.reset();auto raw2=W::encode(old,W::Profile::Legacy,tp,V2);assert(raw2);
        assert(raw->size()==raw2->size()+2+active*W::StepStampBytes);
        auto cap=W::profileCap(W::Profile::Legacy,tp,V);
        auto packed=J::npcompact::packLocal(*raw,W::HeaderBytes,cap);assert(packed);
        assert(J::npcompact::unpackLocal(*packed,raw->size(),W::HeaderBytes,cap)==raw);
        auto oldPack=J::npcompact::packLocal(*raw2,W::HeaderBytes,W::profileCap(W::Profile::Legacy,tp,V2));assert(oldPack);
        auto d=W::decode(*raw,W::Profile::Legacy,tp,V);assert(d&&d->steps&&d->steps->plans==side->plans);
        maxRaw=std::max(maxRaw,raw->size());maxPacked=std::max(maxPacked,packed->size());
        maxOverhead=std::max(maxOverhead,packed->size()>oldPack->size()?packed->size()-oldPack->size():size_t(0));
        if(active)++activeSamples;if(active==2){++both;maxBoth=std::max(maxBoth,packed->size());}
        ++n;
    }
    assert(n&&activeSamples);
    if(contract){assert(np11==599);printf("NP11 negotiated exact sidecar prediction/negative cases PASS %zu transitions\\n",np11);}
    assert(J::npProtocol(W::Profile::Legacy,tp,V)==(tp==TP::Scaled?11:0));
    printf("GP050_WIRE_COURSE profile=%d segments=44 samples=%zu active=%zu both=%zu raw_max=%zu packed_max=%zu both_packed_max=%zu max_extra_packed=%zu np_budget=NOT_RUN\n",int(tp),n,activeSamples,both,maxRaw,maxPacked,maxBoth,maxOverhead);
}
int main(){Run(TP::Legacy);Run(TP::Scaled);puts("GP050_WIRE_COURSE PASS_SCOPED");}
