#include "Session32.h"
#include <iostream>
using namespace d32;
int main(){
    int fails=0;auto gate=[&](const char* n,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<n<<'\n';fails+=!ok;};
    World w(11);Key floor{11,1},a{11,2},b{11,3},prop{11,4};
    if(!w.box(floor,{0,-50},{5000,50},0)||!w.capsule(a,{-400,140},30,80,80)||!w.capsule(b,{400,140},30,80,80)||!w.circle(prop,{900,45},45,50)||!w.setPawn(a)||!w.setPawn(b))return 2;
    Session s(w,11,{a,b});for(uint64_t i=1;i<=30;++i)if(!s.advance({11,i,s.rev(),{{a,200,0,true},{b,-200,0,true}}, {}}))return 3;
    auto h=s.hash(),r=s.rev();std::vector<Event> ev;
    gate("reject wrong frame, epoch, nonpawn, duplicate, all",!s.retire(29,{b},ev)&&!s.retire(30,{{10,3}},ev)&&!s.retire(30,{prop},ev)&&!s.retire(30,{b,b},ev)&&!s.retire(30,{a,b},ev)&&s.hash()==h&&s.rev()==r);
    auto pa=w.pose(a),po=w.pose(prop);bool retired=s.retire(30,{b},ev);
    gate("retire only departed pawn without stepping",retired&&!w.valid(b)&&w.valid(a)&&w.valid(prop)&&s.tick()==30&&s.rev()>r&&w.pose(a).p.x==pa.p.x&&w.pose(a).p.z==pa.p.z&&w.pose(prop).p.x==po.p.x);
    gate("no cross-membership rewind or retired input",s.confirmedTick()==30&&w.oldestFrame()==30&&!w.restore(29)&&!s.correct(30,{a,0,0,false})&&!s.advance({11,31,s.rev(),{{a,200,0,true},{b,0,0,false}}, {}}));
    bool ok=true;for(uint64_t i=31;i<=65;++i)ok&=s.advance({11,i,s.rev(),{{a,200,0,true}}, {}});
    auto after=s.hash();std::vector<uint64_t> hashes;bool replay=s.correct(31,{a,200,0,true},&hashes);
    gate("survivor continues and deterministic replay from new boundary",ok&&replay&&hashes.size()==35&&s.hash()==after&&w.bindingValid(a)&&w.bindingValid(prop));
    gate("no id resurrection",!s.advance({11,66,s.rev(),{{a,0,0,false}},{{Command::DynamicCircle,b,45,{0,0},{},true,{},50,1}}}));
    // The negative topology command above deliberately poisons its session.
    // Reset must be exercised on a healthy, independently constructed generation.
    std::vector<Event> closedEvents;
    gate("failed session cannot be sealed",!s.healthy()&&!s.seal(65,closedEvents)&&!s.closed());
    World resetWorld(21);Key rf{21,1},ra{21,2},rb{21,3};
    if(!resetWorld.box(rf,{0,-50},{5000,50},0)||!resetWorld.capsule(ra,{-400,140},30,80,80)||!resetWorld.capsule(rb,{400,140},30,80,80)||!resetWorld.setPawn(ra)||!resetWorld.setPawn(rb))return 4;
    Session resetSession(resetWorld,21,{ra,rb});
    for(uint64_t i=1;i<=30;++i)if(!resetSession.advance({21,i,resetSession.rev(),{{ra,200,0,true},{rb,-200,0,true}}, {}}))return 5;
    const auto sealHash=resetSession.hash();
    gate("reset rejects non-boundary without mutation",!resetSession.seal(29,closedEvents)&&resetSession.healthy()&&!resetSession.closed()&&resetSession.hash()==sealHash);
    gate("reset seals completed generation without integrating",resetSession.seal(30,closedEvents)&&resetSession.closed()&&!resetSession.healthy()&&resetSession.tick()==30&&resetSession.hash()==sealHash&&resetSession.confirmedTick()==30);
    Input old{};std::vector<Event> rejectedEvents;bool confirmRejected=false;
    try{resetSession.confirm(30);}catch(const std::invalid_argument&){confirmRejected=true;}
    gate("sealed generation cannot advance, replay, retire, confirm or re-seal",
        !resetSession.advance({21,31,resetSession.rev(),{{ra,200,0,true},{rb,-200,0,true}}, {}})&&!resetSession.correct(30,{ra,0,0,false})&&!resetSession.recordedInput(30,ra,old)&&!resetSession.retire(30,{rb},rejectedEvents)&&!resetSession.seal(30,rejectedEvents)&&confirmRejected);
    World fresh(22);Key freshFloor{22,1},freshPawn{22,2};
    if(!fresh.box(freshFloor,{0,-50},{5000,50},0)||!fresh.capsule(freshPawn,{-400,140},30,80,80)||!fresh.setPawn(freshPawn))return 6;
    Session next(fresh,22,{freshPawn});
    gate("fresh generation rejects old epoch and recycled numeric identity",
        !next.advance({21,1,next.rev(),{{ra,200,0,true}}, {}})&&!next.advance({22,1,next.rev(),{{ra,200,0,true}}, {}})&&next.tick()==0&&!fresh.valid(ra)&&fresh.valid(freshPawn));
    gate("fresh valid input advances only new generation",
        next.advance({22,1,next.rev(),{{freshPawn,200,0,true}}, {}})&&next.tick()==1&&resetSession.tick()==30);
    return fails?1:0;
}
