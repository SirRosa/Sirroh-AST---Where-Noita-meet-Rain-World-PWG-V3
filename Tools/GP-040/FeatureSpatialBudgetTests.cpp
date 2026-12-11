// GP040 independent provider spatial-budget regression.
#include "Traversal/FeatureProvider.h"
#include <iostream>
using namespace pwg::traversal;
static unsigned checks=0,failures=0;
#define CHECK(x) do{++checks;if(!(x)){++failures;std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<'\n';}}while(false)
int main(){
    const auto lease=std::make_shared<const int>(1);
    for(uint64_t profile:{uint64_t(6),uint64_t(7)}){
        const View v{{17,9,1,1},12,profile,3,true};
        const FeatureCoverage coverage{{-20000,-20000},{20000,20000}};
        const FeatureOwner owner{Source::Body,100,2,3,true};
        std::vector<FeatureSegment> records;
        auto add=[&](uint64_t id,double x1,double z1,double x2,double z2,uint64_t caps=3){
            records.push_back({{Source::Body,100,2,id,3,0},{x1,z1,0,1,0,0},{x2,z2,0,1,0,0},Availability::Valid,caps});
        };
        // One long segment overlaps the query even though its minX is far left.
        // Equal-distance tie is resolved by full key, not spatial-tree order.
        add(1,-10000,0,10000,0);
        add(2,-40,20,40,20);
        for(unsigned i=0;i<120;++i){
            const auto x=double(i)*10;
            add(10+i,-10000+x,0,-9995+x,0);
            add(130+i,8000+x,0,8005+x,0);
        }
        // Overlaps X but lies far outside the Z window.
        add(250,-30,10000,30,10000);
        const auto snapshot=FeatureSnapshot::build(v,lease,records,true,coverage,{owner});
        CHECK(snapshot);
        if(!snapshot)continue;
        QueryProfile q{profile,3,100,0,.99,{0,1}};
        const auto result=snapshot->query(v,q,{0,0},2,2);
        CHECK(result.status==QueryStatus::GeometryOnly);
        CHECK(result.visited==2);
        CHECK(result.indexVisited<64);
        CHECK(result.candidates.size()==2);
        if(result.candidates.size()==2){
            CHECK(result.candidates[0].ref.feature==1&&result.candidates[0].ref.parameter==.5);
            CHECK(result.candidates[1].ref.feature==2&&result.candidates[1].distanceSquared==400);
        }
        const auto workLimit=snapshot->query(v,q,{0,0},1,2);
        CHECK(workLimit.status==QueryStatus::Incomplete&&workLimit.candidates.empty());
        const auto resultLimit=snapshot->query(v,q,{0,0},2,1);
        CHECK(resultLimit.status==QueryStatus::Incomplete&&resultLimit.candidates.empty());
        const auto empty=snapshot->query(v,q,{0,-1000},1);
        CHECK(empty.status==QueryStatus::GeometryOnly&&empty.candidates.empty()&&empty.visited==0);
        q.reachCm=5;
        auto onEdge=snapshot->query(v,q,{10000,0},1);
        CHECK(onEdge.status==QueryStatus::GeometryOnly&&onEdge.candidates.size()==1&&onEdge.candidates[0].ref.feature==1);
        auto only=FeatureSnapshot::build(v,lease,{},true,coverage,{});
        CHECK(only&&only->query(v,q,{0,0},1).status==QueryStatus::GeometryOnly);
        // Worst case for X-sorted aggregate boxes: alternating far Z.
        // No individual leaf overlaps, but parent boxes do. Index work
        // must remain independently bounded, with fail-closed result.
        std::vector<FeatureSegment> pathological;
        for(uint64_t i=0;i<128;++i){
            const double z=i%2?10000.:-10000.;
            pathological.push_back({{Source::Body,100,2,i+1,3,0},{-10,z,0,1,0,0},{10,z,0,1,0,0},Availability::Valid,3});
        }
        auto broad=FeatureSnapshot::build(v,lease,std::move(pathological),true,coverage,{owner});
        CHECK(broad);
        q.reachCm=100;
        auto limited=broad->query(v,q,{0,0},1);
        CHECK(limited.status==QueryStatus::Incomplete&&limited.candidates.empty()&&limited.visited==0);
        CHECK(limited.indexVisited<=32);
        std::reverse(records.begin(),records.end());
        auto reversed=FeatureSnapshot::build(v,lease,std::move(records),true,coverage,{owner});
        q.reachCm=100;
        auto same=reversed->query(v,q,{0,0},2,2);
        CHECK(same.status==QueryStatus::GeometryOnly&&same.candidates.size()==2);
        if(same.candidates.size()==2)CHECK(same.candidates[0].ref.feature==1&&same.candidates[1].ref.feature==2);
        std::cout<<"profile="<<profile<<" totalRecords=243 localVisited="<<result.visited<<" indexVisited="<<result.indexVisited<<" localCandidates="<<result.candidates.size()<<'\n';
    }
    std::cout<<"CHECKS "<<checks<<" FAILURES "<<failures<<'\n';
    return failures?1:0;
}
