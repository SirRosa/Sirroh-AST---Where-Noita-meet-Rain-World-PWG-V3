#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include <iostream>
using namespace d32;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
int main(){
    World w(9); const Key pawn{9,1},beam{9,2},floor{9,3},other{9,4};
    CHECK(w.capsule(pawn,{0,215},30,86,80));
    CHECK(w.box(beam,{0,122.5f},{50,2.5f},0,true,.25f));
    CHECK(w.box(floor,{0,-20},{1280,50},0,true,.7f));
    CHECK(w.capsule(other,{300,118},30,86,80));
    CHECK(w.setPawn(pawn)&&w.setPawn(other)&&w.capture());
    auto step=[&](float jump){
        Command a;a.type=Command::Drive;a.key=pawn;
        Command b;b.type=Command::Jump;b.key=pawn;b.value=jump;
        return w.step(w.tick()+1,{a,b})&&w.capture();
    };
    const XZ start{0,140},delta{0,-35};
    CHECK(!w.beamEntryRay(pawn,beam,start,delta)); // geometry exists but no contact yet
    for(int i=0;i<60;++i)CHECK(step(0));
    CHECK(w.ground(pawn).support==beam&&w.ground(other).support==floor);
    const auto hash=w.stateHash();const auto tick=w.tick();
    CHECK(w.beamEntryRay(pawn,beam,start,delta)); // exact owner/contact
    CHECK(!w.beamEntryRay(other,beam,start,delta)); // different real support
    CHECK(!w.beamEntryRay(pawn,floor,start,delta)); // mismatched owner
    CHECK(!w.beamEntryRay(pawn,{8,beam.id},start,delta)); // stale epoch
    CHECK(!w.beamEntryRay(pawn,beam,{55,140},delta)); // actual directional probe beyond beam
    CHECK(w.stateHash()==hash);
    CHECK(step(484.320f));
    for(int i=0;i<5&&w.ground(pawn).support==beam;++i)CHECK(step(0));
    CHECK(w.ground(pawn).support!=beam&&!w.beamEntryRay(pawn,beam,start,delta));
    CHECK(w.restore(tick)&&w.stateHash()==hash);
    CHECK(w.ground(pawn).support==beam&&w.beamEntryRay(pawn,beam,start,delta));
    std::cout<<"BEAM_OWNER_ENTRY_PASS support/stale/jump/restore"<<std::endl;
}
