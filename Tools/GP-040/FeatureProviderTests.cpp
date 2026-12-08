// GP040 W40-4 independent provider contract regression. No UE/MP fixture.
#include "Traversal/FeatureProvider.h"
#include <iostream>
using namespace pwg::traversal;
static unsigned checks=0,failures=0;
#define CHECK(x) do{++checks;if(!(x)){++failures;std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<'\n';}}while(false)
int main(){
    for(uint64_t profile:{uint64_t(6),uint64_t(7)}){
        const View v{{17,9,1,1},12,profile,3,true};
        const auto lease=std::make_shared<const int>(1);
        const FeatureCoverage coverage{{-500,-500},{500,500}};
        const FeatureOwner complete{Source::Body,100,2,3,true};
        auto incomplete=complete;incomplete.complete=false;
        const Ref ref{Source::Body,100,2,1,3,0};
        const FeatureSegment one{ref,{-100,10,0,1,0,0},{-20,10,0,1,0,0},Availability::Valid,1};
        auto both=one;both.ref.feature=2;both.capabilities=3;
        both.a.x=0;both.b.x=80;
        auto third=both;third.ref.feature=3;third.capabilities=2;
        third.a.x=100;third.b.x=180;
        QueryProfile q{profile,3,250,10,.99,{0,1}};
        const auto snapshot=FeatureSnapshot::build(v,lease,{one,both,third},true,coverage,{complete});
        CHECK(snapshot);
        if(!snapshot)continue;
        auto all=snapshot->query(v,q,{0,0});
        CHECK(all.status==QueryStatus::GeometryOnly);
        CHECK(all.candidates.size()==1&&all.candidates[0].ref.feature==2);
        CHECK(snapshot->capabilities(ref,v)==uint64_t(1));
        q.capability=1;auto single=snapshot->query(v,q,{0,0});
        CHECK(single.status==QueryStatus::GeometryOnly&&single.candidates.size()==2);
        q.capability=4;auto absent=snapshot->query(v,q,{0,0});
        CHECK(absent.status==QueryStatus::GeometryOnly&&absent.candidates.empty());
        q.capability=3;auto exhausted=snapshot->query(v,q,{0,0},1);
        CHECK(exhausted.status==QueryStatus::Incomplete&&exhausted.candidates.empty());
        auto other=v;++other.tick;
        CHECK(snapshot->query(other,q,{0,0}).status==QueryStatus::Unavailable);
        CHECK(snapshot->query(v,q,{400,0}).status==QueryStatus::Unavailable);
        CHECK(!FeatureSnapshot::build(v,lease,{one},true,coverage,{incomplete}));
        CHECK(!FeatureSnapshot::build(v,lease,{},true,coverage,{incomplete}));
        const auto partial=FeatureSnapshot::build(v,lease,{one},false,coverage,{incomplete});
        CHECK(partial);
        if(partial){
            CHECK(partial->resolve(ref,v).status==Availability::Valid);
            CHECK(partial->query(v,q,{0,0}).status==QueryStatus::Unavailable);
            auto absentRef=ref;absentRef.feature=99;
            CHECK(partial->resolve(absentRef,v).status==Availability::Unavailable);
            CHECK(snapshot->resolve(absentRef,v).status==Availability::Removed);
        }
        auto stale=ref;++stale.generation;
        CHECK(snapshot->resolve(stale,v).status==Availability::Stale);
        auto missing=ref;missing.owner=999;
        CHECK(snapshot->resolve(missing,v).status==Availability::Unavailable);
        CHECK(!FeatureSnapshot::build(v,lease,{one,both},true,coverage,{}));
        CHECK(!FeatureSnapshot::build(v,lease,{one,one},true,coverage,{complete}));
        const auto empty=FeatureSnapshot::build(v,lease,{},true,coverage,{});
        CHECK(empty&&empty->query(v,q,{0,0}).status==QueryStatus::GeometryOnly);
    }
    std::cout<<"CHECKS "<<checks<<" FAILURES "<<failures<<'\n';
    return failures?1:0;
}
