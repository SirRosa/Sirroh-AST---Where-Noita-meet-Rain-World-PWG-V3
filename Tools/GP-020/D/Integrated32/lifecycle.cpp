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
    auto sealHash=s.hash();std::vector<Event> closedEvents;
    gate("reset rejects non-boundary without mutation",!s.seal(64,closedEvents)&&s.healthy()&&!s.closed()&&s.hash()==sealHash);
    gate("reset seals completed generation without integrating",s.seal(65,closedEvents)&&s.closed()&&!s.healthy()&&s.tick()==65&&s.hash()==sealHash&&s.confirmedTick()==65);
    Input old{};std::vector<Event> rejectedEvents;bool confirmRejected=false;
    try{s.confirm(65);}catch(const std::invalid_argument&){confirmRejected=true;}
    gate("sealed generation cannot advance, replay, retire, confirm or re-seal",
        !s.advance({11,66,s.rev(),{{a,200,0,true}}, {}})&&!s.correct(65,{a,0,0,false})&&!s.recordedInput(65,a,old)&&!s.retire(65,{a},rejectedEvents)&&!s.seal(65,rejectedEvents)&&confirmRejected);
    World fresh(12);Key freshFloor{12,1},freshPawn{12,2};
    if(!fresh.box(freshFloor,{0,-50},{5000,50},0)||!fresh.capsule(freshPawn,{-400,140},30,80,80)||!fresh.setPawn(freshPawn))return 4;
    Session next(fresh,12,{freshPawn});
    gate("fresh generation rejects old epoch and recycled numeric identity",
        !next.advance({11,1,next.rev(),{{a,200,0,true}}, {}})&&!next.advance({12,1,next.rev(),{{a,200,0,true}}, {}})&&next.tick()==0&&!fresh.valid(a)&&fresh.valid(freshPawn));
    gate("fresh valid input advances only new generation",
        next.advance({12,1,next.rev(),{{freshPawn,200,0,true}}, {}})&&next.tick()==1&&s.tick()==65);
    return fails?1:0;
}
