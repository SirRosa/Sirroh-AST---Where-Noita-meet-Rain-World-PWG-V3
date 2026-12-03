// DEC-020 isolated new support resolver probe. Existing fixture setup only.
#include "fixture.h"
int main(){try{
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    Fixture source;
    check("setup authority",source.init()&&source.step(60));
    auto initial=source.runtime->bundle()->bound;
    auto p1=source.packet();check("setup packet",bool(p1));
    auto b1=wire::encode(*p1), snap=Codec::encode(initial,Kind::Snapshot);check("setup encode",b1&&snap);
    f::a2::j3wire::Identity identity{initial->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
        1,9,{{0,0},1,2}};
    auto decode=[&](const std::vector<uint8_t>& data,j::Root local,bool full){
        Codec::Decoded result;std::thread worker([&]{result=Codec::decode(data,identity,local,full);});worker.join();return result;
    };
    auto bindings=source.runtime->bundle()->features;
    check("setup features",!bindings.empty());
    auto selected=bindings.front();
    auto v1=decode(*snap,{},true);
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    check("no root",!replica.support({},selected.feature,selected.descriptor,roster));
    check("stage",v1.value&&replica.stage(v1.value,*b1,roster)==j::Code::Pending);
    check("CAS",replica.pump(roster)==j::Code::Pending);
    auto local1=replica.committedBound();
    check("before presentation",!replica.support(local1,selected.feature,selected.descriptor,roster));
    check("before NP",replica.pump(roster)==j::Code::Ok&&!replica.support(local1,selected.feature,selected.descriptor,roster));
    check("align",replica.alignAuthority(*b1,roster));
    for(const auto& b:bindings){
        auto key=replica.support(local1,b.feature,b.descriptor,roster);
        check("exact feature resolves to validated local binding",key&&*key==b.key);
    }
    auto wrong=selected.descriptor;wrong.b.x+=1;
    check("wrong descriptor",!replica.support(local1,selected.feature,wrong,roster));
    auto missing=selected.feature;missing.start.x+=1;
    check("missing key",!replica.support(local1,missing,selected.descriptor,roster));
    check("foreign lease",!replica.support(initial,selected.feature,selected.descriptor,roster));
    check("setup removal",source.remove(1));
    auto next=source.runtime->bundle()->bound;
    auto p2=source.packet();check("setup successor packet",bool(p2));
    auto b2=wire::encode(*p2), delta=Codec::encode(next,Kind::Delta);check("setup successor encode",b2&&delta);
    check("pending authority closes old lookup",replica.receive(*b2,roster)==c::Receive::WaitingGeometry&&
        !replica.support(local1,selected.feature,selected.descriptor,roster));
    auto v2=decode(*delta,replica.committedRoot(),false);
    check("stage successor",v2.value&&replica.stage(v2.value,*b2,roster)==j::Code::Pending);
    check("CAS successor",replica.pump(roster)==j::Code::Pending);
    auto local2=replica.committedBound();
    check("old lease after CAS",!replica.support(local1,selected.feature,selected.descriptor,roster));
    check("presentation successor",replica.pump(roster)==j::Code::Ok);
    check("align successor",replica.alignAuthority(*b2,roster));
    for(const auto& old:bindings)if(std::count(next->source->invalidated.begin(),next->source->invalidated.end(),old.feature))
        check("invalidated feature not rebound",!replica.support(local2,old.feature,old.descriptor,roster));
    for(const auto& b:source.runtime->bundle()->features){
        auto key=replica.support(local2,b.feature,b.descriptor,roster);
        check("successor exact support",key&&*key==b.key);
    }
    auto stale=roster;stale[1].generation++;
    check("wrong roster closes lookup",!replica.support(local2,source.runtime->bundle()->features.front().feature,source.runtime->bundle()->features.front().descriptor,stale));
    std::cout<<"CP112_RESOLVER "<<total<<"/"<<total<<" PASS; PortableMock; no AST/UE runtime\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
