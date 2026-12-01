// CP73 actual same-world authority composition and explicit pair mapping.
// B010 native effective pair decisions UNKNOWN; synthetic test policy only.
#include "RigBoundary32.h"
#include "ReviewedPairs32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
#include "measured_edges.inc"
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static bool same(b2Filter a,b2Filter b){return a.categoryBits==b.categoryBits&&a.maskBits==b.maskBits&&a.groupIndex==b.groupIndex;}
static void allPairs(){
    std::vector<Key> bodies;std::vector<ReviewedPair> rows;std::vector<ReviewedJoint> joints;
    for(unsigned i=1;i<=23;++i)bodies.push_back(k(i));
    for(auto& e:edges)joints.push_back({k(e[0]),k(e[1]),false});
    for(unsigned i=1;i<=23;++i)for(unsigned j=i+1;j<=23;++j)rows.push_back({k(i),k(j),PairPolicy::Unknown});
    const uint64_t lease=((uint64_t(1)<<23)-1)<<40; // fixture only, exercises high bits
    const std::vector<ExternalSolid> ext{{k(100),b2DefaultFilter()}};
    check("actual authored 23/22 tree with unknown 253 pair decisions cannot emit filters",
          rows.size()==253&&joints.size()==22&&!compileReviewedPairs(bodies,rows,joints,ext,lease));
    // Synthetic policy for exact matrix compiler tests, not derived from
    // geometry or an assertion of admissible full-rig physics.
    for(auto& row:rows){bool connected=false;for(auto& j:joints)connected|=(j.a==row.a&&j.b==row.b)||(j.b==row.a&&j.a==row.b);
        row.decision=connected?PairPolicy::Suppress:PairPolicy::Contact;}
    auto plan=compileReviewedPairs(bodies,rows,joints,ext,lease);
    bool exact=bool(plan);size_t contacts=0,suppressed=0;
    if(plan)for(auto& row:rows){
        bool c=maskContact((*plan)[row.a.id-1].filter,(*plan)[row.b.id-1].filter);
        exact&=c==(row.decision==PairPolicy::Contact);contacts+=c;suppressed+=!c;}
    check("synthetic 253 decisions exactly encoded using high 64-bit categories",exact&&contacts==231&&suppressed==22);
    bool foreign=bool(plan);if(plan)for(auto& b:*plan)foreign&=maskContact(b.filter,ext[0].current);
    check("all 23 reciprocal external solid mask pairs preserved",foreign);
    auto bad=rows;bad.pop_back();check("missing pair denied",!compileReviewedPairs(bodies,bad,joints,ext,lease));
    bad=rows;bad[1]=bad[0];check("duplicate pair denied",!compileReviewedPairs(bodies,bad,joints,ext,lease));
    bad=rows;for(auto& row:bad)if((row.a==joints[0].a&&row.b==joints[0].b)||(row.b==joints[0].a&&row.a==joints[0].b))row.decision=PairPolicy::Contact;
    check("enabled mask cannot override suppressing native joint",!compileReviewedPairs(bodies,bad,joints,ext,lease));
    auto x=ext;x[0].current.categoryBits=uint64_t(1)<<40;check("foreign category alias denied",!compileReviewedPairs(bodies,rows,joints,x,lease));
    x=ext;x[0].current.maskBits&=~(uint64_t(1)<<62);check("nonreciprocal foreign solid denied, not rewritten",!compileReviewedPairs(bodies,rows,joints,x,lease));
    x=ext;x[0].current.groupIndex=-1;check("unsupported group override denied",!compileReviewedPairs(bodies,rows,joints,x,lease));
    check("incomplete category lease denied",!compileReviewedPairs(bodies,rows,joints,ext,lease>>1&~(uint64_t(1)<<39)));
}
static b2ShapeId shape(World& w,Key k){b2ShapeId s=b2_nullShapeId;auto id=w.nativeBody(k);if(b2Body_GetShapes(id,&s,1)!=1)return b2_nullShapeId;return s;}
static void nativeFilter(){
    // Explicit synthetic THREE-part fixture, cold filter setup only.
    // No contact suppression from B010 overlap or actual rig assembly.
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{600,80.3f},30,80,80)||!w.setPawn(k(2))||
       !w.circle(k(3),{0,180},10,4)||!w.circle(k(4),{12,180},10,4)||!w.circle(k(5),{-12,180},10,4)){
        check("native filter fixture",false);return;}
    std::vector<ExternalSolid> ext{{k(1),b2Shape_GetFilter(shape(w,k(1)))},{k(2),b2Shape_GetFilter(shape(w,k(2)))}};
    // Joint topology for compiler consistency only; these test pieces
    // are intentionally not joined in the actual contact experiment.
    std::vector<ReviewedPair> rows{{k(3),k(4),PairPolicy::Suppress},{k(3),k(5),PairPolicy::Contact},{k(4),k(5),PairPolicy::Suppress}};
    std::vector<ReviewedJoint> tree{{k(3),k(4),false},{k(3),k(5),true}};
    auto p=compileReviewedPairs({k(3),k(4),k(5)},rows,tree,ext,uint64_t(7)<<60);
    check("native fixture complete filter plan",bool(p));if(!p)return;
    for(auto& a:*p)b2Shape_SetFilter(shape(w,a.key),a.filter); // cold, before Session snapshot
    bool read=true;for(auto& a:*p)read&=same(b2Shape_GetFilter(shape(w,a.key)),a.filter);
    check("actual native 64-bit mask readback and unchanged external filters",read&&same(b2Shape_GetFilter(shape(w,k(1))),ext[0].current)&&same(b2Shape_GetFilter(shape(w,k(2))),ext[1].current));
    Session s(w,9,{k(2)});Coordinator clock(s,9,500);std::vector<Event> ev;
    size_t forbidden=0,enabled=0,floor=0;std::array<size_t,3> ground{};bool stepped=true;
    for(int i=0;i<75;++i){
        auto n=clock.nextNative();if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev)){stepped=false;break;}
        forbidden+=w.pair(k(3),k(4)).points+w.pair(k(4),k(5)).points;enabled+=w.pair(k(3),k(5)).points;
        for(unsigned j=0;j<3;++j)ground[j]+=w.pair(k(j+3),k(1)).points;
    }
    for(auto x:ground)floor+=x;
    check("actual enabled pair contacts and explicit suppressed pairs do not",stepped&&enabled>0&&forbidden==0);
    check("actual all three bodies retain floor contact through common clock",w.tick()==75&&std::all_of(ground.begin(),ground.end(),[](auto v){return v>0;}));
    const auto h=w.stateHash();std::vector<uint64_t> hashes;const bool replay=s.correct(66,{k(2),0,0,false},&hashes);
    read=true;for(auto& a:*p)read&=same(b2Shape_GetFilter(shape(w,a.key)),a.filter);
    check("actual replay preserves native filter masks and exact same-input hash",replay&&hashes.size()==10&&w.stateHash()==h&&read);
    std::cout<<"PAIR_NATIVE enabled_points="<<enabled<<" suppressed_points="<<forbidden<<" floor_points="<<floor<<" ticks="<<w.tick()<<"\n";
}
static void occupiedDrive(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,180},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.capsule(k(4),{-600,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.setPawn(k(3))||!w.setPawn(k(4))){check("occupation fixture",false);return;}
    Session s(w,9,{k(2),k(3),k(4)});Coordinator clock(s,9,500);RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto cap=rig.member();if(!cap||!rig.enterRig(cap->stamp,true,ev,false,EntryProfile::StandingFixture)){check("CP73 exact occupation",false);return;}
    auto now=rig.member();if(!now){check("current occupied member",false);return;}
    auto action=[](const State& s,float a=.2f,float b=-.2f){return ActiveCommand{s.stamp,{{{a,140,12,100,2},{b,140,12,100,2}}}};};
    const TreeDriveBudget budget{95,1.25},bad{-1,1};
    ActiveSample sample;sample.reactionError=123;TreeDriveEvidence evidence;evidence.nativeAbsWorkJ=123;
    auto h=w.stateHash();auto tick=w.tick();auto high=w.highWater();auto rev=w.rev();auto hist=w.historyCount();auto old=ev;
    auto unchanged=[&](){return w.stateHash()==h&&w.tick()==tick&&w.highWater()==high&&w.rev()==rev&&w.historyCount()==hist&&ev==old&&s.structuralOccupied();};
    check("CP73 occupied budget rejection before impulse or output mutation",
          !rig.advanceActive(action(*now),true,ev,sample,nullptr,&bad,&evidence)&&sample.reactionError==123&&evidence.nativeAbsWorkJ==123&&unchanged());
    auto stale=action(*now);++stale.completed.pawnGeneration;
    check("wrong generation rejected by composed owner guard",!rig.advanceActive(stale,true,ev,sample,nullptr,&budget,&evidence)&&unchanged());
    check("direct clock and join/retirement remain denied while active",!clock.advance(clock.nextNative(),ev)&&
        !clock.join({k(high+1),{850,180},{},30,80,80},ev)&&!clock.queueRetire(k(3))&&unchanged());
    bool ok=true;double maxWork=0,maxNative=0,maxReaction=0;size_t floor=0;unsigned steps=0;
    for(unsigned i=0;i<42;++i){
        now=rig.member();if(!now){ok=false;break;}auto n=clock.nextNative();
        if(clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||clock.submit(n,{k(4),0,0,false})!=SubmitResult::Accepted){ok=false;break;}
        std::vector<PairSample> probes;for(auto k:now->links)probes.push_back({k,::k(1)});
        if(!rig.advanceActive(action(*now,i<12?.2f:0.f,i<12?-.2f:0.f),true,ev,sample,&probes,&budget,&evidence)){ok=false;break;}
        ++steps;double torque=0;for(auto x:sample.torques)torque+=std::abs(x);
        maxWork=std::max(maxWork,evidence.planWorkUpperJ);maxNative=std::max(maxNative,evidence.nativeAbsWorkJ);maxReaction=std::max(maxReaction,evidence.nativeReaction);
        ok&=clock.nextNative()==n+1&&clock.lastUsed().size()==2&&
            !clock.lastUsed()[0].missing&&!clock.lastUsed()[1].missing&&s.structuralOccupied()&&s.limitedRig()&&
            s.confirmedTick()==w.tick()&&w.historyCount()==1&&w.oldestFrame()==w.tick()&&
            torque<=95.00001&&evidence.planWorkUpperJ<=1.25&&evidence.nativeAbsWorkJ<=evidence.planWorkUpperJ+1e-4;
        for(auto& p:probes)floor+=p.contact.points;
    }
    check("CP73 owner-controlled 42 budgeted real ticks, two other capsule inputs, one barrier",ok&&steps==42&&maxWork>0&&maxNative>0&&maxReaction<.001);
    check("composed active fixture actual floor contacts",floor>0);
    now=rig.member();auto n=clock.nextNative();
    check("composed passive tick only through same owner",now&&rig.advancePassive(now->stamp,true,ev)&&clock.nextNative()==n+1&&s.confirmedTick()==w.tick()&&w.historyCount()==1);
    check("stale owner command cannot advance after passive tick",now&&!rig.advanceActive(action(*now),true,ev,sample,nullptr,&budget,&evidence)&&clock.nextNative()==n+1);
    std::cout<<"CP73_BUDGET_NATIVE steps="<<steps<<" work_max_J="<<maxWork<<" native_max_J="<<maxNative<<" reaction_max="<<maxReaction<<" floor_points="<<floor<<"\n";
}
int main(){allPairs();nativeFilter();occupiedDrive();std::cout<<"CP73_RIG_COMPOSITION_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
