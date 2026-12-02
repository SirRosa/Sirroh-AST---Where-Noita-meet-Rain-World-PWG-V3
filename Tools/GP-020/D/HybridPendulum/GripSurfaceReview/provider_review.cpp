// H-to-existing traversal feature interoperability on actual moving Box2D receipt.
// Same owner and exact H overlay; no AST provider or action authority.
#include "GripFeatureProjection32.h"
#include "AuthorityReceipt32.h"
#include <iostream>
using namespace d32;
using namespace d32::topology;
using namespace d32::hybrid;
namespace tr=pwg::traversal;
static Key k(uint64_t i){return {9,i};}
static void check(const char* label,bool pass){
    std::cout<<(pass?"PASS ":"FAIL ")<<label<<std::endl;
    if(!pass)throw std::runtime_error(label);
}
int main(){try{
    Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=3;d.feature=42;
    d.geometryRevision=2;d.anchor={0,450};
    World w(9,4,16*1024*1024,121);
    check("actual canonical two-pawn physical fixture",
        w.segment(k(1),{-5000,0},{5000,0})&&w.capsule(k(2),{-180,81},30,80,80)&&w.setPawn(k(2))&&
        w.capsule(k(3),{180,81},30,80,80)&&w.setPawn(k(3))&&stage(w,d,9));
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    Registry reg;reg.geometryRevision=d.geometryRevision;reg.originId=1;reg.terrain={k(1)};
    reg.bodies={k(2),k(3),k(10),k(11),k(12)};reg.joints={k(13),k(14)};
    reg.groups={{d.group,Assembly::HybridPendulum,{k(10),k(11),k(12)},{k(13),k(14)}}};
    reg.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,1,k(3),0,{k(3),0,0,false},0}};
    std::vector<Event> ev;
    std::array<std::shared_ptr<const tr::FeatureSnapshot>,2> prior{};
    std::array<tr::View,2> priorView{};
    unsigned tested=0;
    double maxPoint=0,maxVelocity=0;
    for(uint64_t frame=1;frame<=90&&tested<8;++frame){
        Input a{k(2),frame<=65?350.f:0.f,0,frame<=65},b{k(3),frame<=65?-350.f:0.f,0,frame<=65};
        auto n=clock.nextNative();
        if(clock.submit(n,a)!=SubmitResult::Accepted||clock.submit(n,b)!=SubmitResult::Accepted||!clock.advance(n,ev))
            throw std::runtime_error("real common input");
        reg.members[0].last=a;reg.members[0].lastCommand=frame;
        reg.members[1].last=b;reg.members[1].lastCommand=frame;
        if(std::abs(w.pose(k(12)).omega)<=.05f)continue;
        const auto native=w.nativeBody(k(12));
        const auto hash=w.stateHash();
        for(unsigned role=0;role<2;++role){
            const auto recipient=256ull+role;
            auto packet=AuthorityReceipt::capture(clock,reg,recipient);
            check("actual current role receipt",packet&&packet->frame==w.tick());
            const CommittedIdentity id{d.epoch,w.tick(),w.rev(),d.geometryRevision,1,d.group,d.generation,d.feature,recipient,clock.origin()};
            const GripActorWitness actor{d.epoch,recipient,1,k(2+role)};
            // Opaque test-owner allocations, NOT production IDs. Explicitly
            // different scope pawn ID and group/body/semantic feature IDs.
            const tr::View view{{17,d.epoch,700+role,19},w.tick(),77,1000+w.tick()*2+role,true};
            GripFeatureContext ctx{id,actor,view,{}};
            for(uint8_t i=0;i<2;++i)ctx.bindings[i]={{d.group,d.generation,d.feature,k(12),i},
                 {tr::Source::Body,901,31,500ull+i,902,0},uint64_t(1)<<i};
            auto records=projectGripFeatures(d,*packet,Assembly::HybridPendulum,ctx,id,actor,view);
            check("both actual grip points projected with independently bound opaque identity",records&&
                  (*records)[0].ref.feature!=(*records)[1].ref.feature);
            // Complete ONLY for this isolated two-record TEST scope; actual
            // production caller composes all provider records from its lease.
            auto lease=std::make_shared<const GripFeatureContext>(ctx);
            auto snapshot=tr::FeatureSnapshot::build(view,lease,std::vector<tr::FeatureSegment>(records->begin(),records->end()),true);
            check("existing published FeatureSnapshot accepts exact two point records",bool(snapshot));
            for(uint8_t i=0;i<2;++i){
                auto ref=ctx.bindings[i].ref;
                auto result=snapshot->resolve(ref,view);
                auto local=meters(gripLocal(d)[i]);
                auto pos=b2Body_GetWorldPoint(native,local);
                auto vel=cm(b2Body_GetWorldPointVelocity(native,pos));
                auto point=cm(pos);
                maxPoint=std::max(maxPoint,std::hypot(result.anchor.x-point.x,result.anchor.z-point.z));
                maxVelocity=std::max(maxVelocity,std::hypot(result.anchor.vx-vel.x,result.anchor.vz-vel.z));
                check("existing provider resolves actual point at exact receipt and capability is not clearance",
                    result.status==tr::Availability::Valid&&tr::sameView(result.tick,result.receipt,view)&&result.anchor.valid());
                tr::QueryProfile qp{view.profile,uint64_t(1)<<i,10,0,-1,{0,1}};
                const tr::Vec2 q{result.anchor.x,result.anchor.z};
                auto query=snapshot->query(view,qp,q);
                check("point-enabled profile returns only correct stable opaque corner",
                    query.status==tr::QueryStatus::GeometryOnly&&query.candidates.size()==1&&
                    tr::featureKey(query.candidates[0].ref)==tr::featureKey(ref));
                qp.gripMarginCm=1;
                auto margin=snapshot->query(view,qp,q);
                check("nonzero margin rejects point rather than inventing permitted edge",
                    margin.status==tr::QueryStatus::GeometryOnly&&margin.candidates.empty());
                auto foreign=ref;++foreign.feature;foreign.feature+=99;
                check("missing key remains unavailable, not removed",
                    snapshot->resolve(foreign,view).status==tr::Availability::Unavailable);
            }
            tr::IndexedProvider provider(snapshot,{});
            tr::Plan plan;plan.scope=view.scope;plan.sequence=1;plan.startTick=view.tick;plan.expiresTick=view.tick+20;
            plan.profile=view.profile;plan.targets[0]=ctx.bindings[0].ref;
            plan.required[0]=1;plan.grips[0]=1;
            const auto decision=tr::begin(plan,view,provider);
            check("existing action policy denies activation without actual corridor clearance",
                  decision.outcome==tr::Outcome::AwaitView&&!decision.next.active&&!decision.resolved);
            auto deny=[&](const char* label,auto change){
                auto bad=ctx;auto request=view;auto owner=id;auto who=actor;
                change(bad,request,owner,who);
                check(label,!projectGripFeatures(d,*packet,Assembly::HybridPendulum,bad,owner,who,request));
            };
            deny("retagged view receipt refused",[](auto&,auto& v,auto&,auto&){++v.receipt;});
            deny("stale frame refused",[](auto&,auto& v,auto&,auto&){--v.tick;});
            deny("foreign pawn scope refused",[](auto&,auto& v,auto&,auto&){++v.scope.pawn;});
            deny("foreign pawn epoch refused",[](auto&,auto& v,auto&,auto&){++v.scope.pawnEpoch;});
            deny("wrong profile refused",[](auto&,auto& v,auto&,auto&){++v.profile;});
            deny("wrong common origin refused",[](auto&,auto&,auto& x,auto&){++x.origin;});
            deny("wrong recipient actor refused",[](auto&,auto&,auto&,auto& x){++x.player;});
            deny("duplicate opaque corner refused",[](auto& x,auto&,auto&,auto&){x.bindings[1].ref=x.bindings[0].ref;});
            deny("wrong feature generation refused",[](auto& x,auto&,auto&,auto&){++x.bindings[0].key.generation;});
            deny("wrong source refused",[](auto& x,auto&,auto&,auto&){x.bindings[0].ref.source=tr::Source::Terrain;});
            deny("foreign bundle refused",[](auto& x,auto&,auto&,auto&){++x.bindings[0].ref.bundle;});
            if(prior[role]){
                check("old actual snapshot cannot resolve at new receipt",
                    prior[role]->resolve(ctx.bindings[0].ref,view).status==tr::Availability::Unavailable);
                check("new snapshot cannot resolve historical receipt",
                    snapshot->resolve(ctx.bindings[0].ref,priorView[role]).status==tr::Availability::Unavailable);
                check("old retained snapshot remains usable only with exact historical view",
                    prior[role]->resolve(ctx.bindings[0].ref,priorView[role]).status==tr::Availability::Valid);
            }
            prior[role]=snapshot;priorView[role]=view;++tested;
        }
        check("projection and existing geometry query never change common world",w.stateHash()==hash);
    }
    check("actual multiple moving frames, both roles, exact native point and velocity",
          tested==8&&maxPoint<=.01&&maxVelocity<=.01);
    std::cout<<"H_GRIP_PROVIDER_RESULT PASS views="<<tested<<" max_point_error_cm="<<maxPoint
             <<" max_velocity_error_cmps="<<maxVelocity<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<"H_GRIP_PROVIDER_ABORT "<<e.what()<<std::endl;return 1;}}
