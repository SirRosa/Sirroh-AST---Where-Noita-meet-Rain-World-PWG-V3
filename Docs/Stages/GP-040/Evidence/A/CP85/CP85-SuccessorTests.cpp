// CP85 portable contract regression. Synthetic opaque refs, not terrain or MP proof.
// Compile against an isolated candidate include tree, not the live baseline.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
using namespace pwg::traversal;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
int main(){
    int checks=0;
    for(uint64_t oldAsset:{1ULL,2ULL,94ULL,36ULL,38ULL}){
      for(uint64_t asset:{36ULL,38ULL})for(uint64_t side:{0ULL,1ULL}){
        ActionDefinition a; a.id=oldAsset*2+side;a.revision=11;a.asset=oldAsset;a.assetRevision=3;
        a.profile=6;a.length=3;a.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
        a.supportRoles.fill(Role::Front);a.limits[0]=a.limits[1]={600,235440,20,12};
        a.gripOffsets[1]={side?52.32:-52.32,-77.52};
        Plan oldPlan;oldPlan.scope={17,9,1,1};oldPlan.sequence=17;oldPlan.startTick=50;oldPlan.expiresTick=350;
        oldPlan.profile=6;oldPlan.targets[0]={Source::Terrain,1,2,3,4,.5};
        oldPlan.required={1,1,0,0};oldPlan.grips={0,1,0,0};
        if(nativeBracedHopAsset(oldAsset)){oldPlan.predecessor=16;oldPlan.required[0]=9;oldPlan.targets[3]={Source::Terrain,1,2,2,4,.5};}
        ActionState old;old.ticket={oldPlan,Phase::Attached,99,1,true};old.definition=a;
        ActionDefinition hop=a;hop.id=asset*2+side;hop.asset=asset;hop.revision=12;hop.assetRevision=4;
        Plan p=oldPlan;p.sequence=19;p.predecessor=17;p.startTick=100;p.expiresTick=400;
        p.targets[3]=oldPlan.targets[0];p.targets[0].feature=5;p.required={9,1,0,0};
        CHECK(d32::permitsBracedHopSuccessor(old,p,hop,100));
        auto q=p;q.predecessor=18;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.predecessor=0;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.targets[0]=q.targets[3];CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.targets[3].feature=99;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.targets[0].bundle=5;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.required[0]=1;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        q=p;q.scope.pawnEpoch++;CHECK(!d32::permitsBracedHopSuccessor(old,q,hop,100));
        CHECK(!d32::permitsBracedHopSuccessor(old,p,hop,101));
        auto b=hop;b.id^=1;CHECK(!d32::permitsBracedHopSuccessor(old,p,b,100));
        auto o=old;o.ticket.active=false;CHECK(!d32::permitsBracedHopSuccessor(o,p,hop,100));
        o=old;o.suspended=true;CHECK(!d32::permitsBracedHopSuccessor(o,p,hop,100));
        o=old;o.ticket.held=0;CHECK(!d32::permitsBracedHopSuccessor(o,p,hop,100));
        o=old;o.definition.asset=95;o.definition.id=95*2+side;CHECK(!d32::permitsBracedHopSuccessor(o,p,hop,100));
      }
    }
    std::cout<<"CP85 synthetic successor predicate checks="<<checks<<" PASS\n";
}
