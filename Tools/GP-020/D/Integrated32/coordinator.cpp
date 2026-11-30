#include "Coordinator32.h"
#include <iostream>
#include <memory>
using namespace d32;
struct Fixture {
    Key floor{31,1},a{31,2},b{31,3},prop{31,4};World world{31};
    std::unique_ptr<Session> session;std::unique_ptr<Coordinator> clock;
    Fixture(){
        if(!world.box(floor,{0,-50},{5000,50},0)||!world.capsule(a,{-400,140},30,80,80)||!world.capsule(b,{400,140},30,80,80)||!world.circle(prop,{0,45},45,50)||!world.setPawn(a)||!world.setPawn(b))throw std::runtime_error("fixture");
        session=std::make_unique<Session>(world,31,std::vector<Key>{a,b});
        clock=std::make_unique<Coordinator>(*session,31,900);
    }
};
int main(){
    int fail=0;auto gate=[&](const char* n,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<n<<'\n';fail+=!ok;};
    Fixture x,y;auto& c=*x.clock;auto& d=*y.clock;std::vector<Event> ev,ev2;
    Input a{x.a,200,0,true},b{x.b,-200,0,true};
    auto h=x.session->hash();
    gate("fixed NP origin, no clock jump or premature step",c.nextNative()==900&&c.tick()==0&&!c.advance(901,ev)&&x.session->hash()==h);
    gate("late future and wrong epoch commands rejected",c.submit(899,a)==SubmitResult::Late&&c.submit(903,a)==SubmitResult::Future&&c.submit(900,{{30,2},0,0,false})==SubmitResult::Unknown&&c.submit(900,{x.a,1001,0,true})==SubmitResult::Invalid);
    gate("duplicate idempotent and conflict nonmutating",c.submit(900,a)==SubmitResult::Accepted&&c.submit(900,a)==SubmitResult::Duplicate&&c.submit(900,{x.a,10,0,true})==SubmitResult::Conflict&&x.session->hash()==h);
    bool ok=c.submit(900,b)==SubmitResult::Accepted&&d.submit(900,b)==SubmitResult::Accepted&&d.submit(900,a)==SubmitResult::Accepted&&c.advance(900,ev)&&d.advance(900,ev2);
    gate("reversed callback order same single world commit",ok&&x.session->hash()==y.session->hash()&&c.tick()==1&&!c.advance(900,ev));
    ok=true;for(int f=901;f<950;++f){ok&=c.submit(f,a)==SubmitResult::Accepted&&c.submit(f,b)==SubmitResult::Accepted&&d.submit(f,b)==SubmitResult::Accepted&&d.submit(f,a)==SubmitResult::Accepted&&c.advance(f,ev)&&d.advance(f,ev2)&&x.session->hash()==y.session->hash();}
    gate("50 consecutive domain ticks invariant to callback order",ok&&c.tick()==50);
    gate("future command staged without early application",c.submit(951,b)==SubmitResult::Accepted&&c.submit(950,a)==SubmitResult::Accepted&&c.advance(950,ev)&&c.lastUsed()[0].nativeFrame==950&&c.lastUsed()[1].missing&&c.lastUsed()[1].input.jump==0&&c.missing()==1);
    gate("missing all does not stall, bounded future consumed once",c.advance(951,ev)&&c.lastUsed()[0].missing&&!c.lastUsed()[1].missing&&c.advance(952,ev)&&c.lastUsed()[0].missing&&c.lastUsed()[1].missing&&c.tick()==53&&c.missing()==4);
    gate("logout boundary purges even already queued commands",c.submit(953,b)==SubmitResult::Accepted&&c.submit(954,b)==SubmitResult::Accepted&&c.queueRetire(x.b)&&c.queueRetire(x.b)&&c.submit(953,b)==SubmitResult::Unknown&&c.advance(953,ev)&&!x.world.valid(x.b)&&x.world.valid(x.a)&&c.lastUsed().size()==1&&x.session->confirmedTick()==53);
    auto before=x.session->hash(),rev=x.session->rev();
    PawnAdmission bad{x.b,{1200,140},{},30,80,80},overlap{{31,5},x.world.pose(x.a).p,{},30,80,80},join{{31,5},{1200,140},{},30,80,80};
    gate("late join rejects recycled and penetrating descriptor without mutation",!c.join(bad,ev)&&!c.join(overlap,ev)&&x.session->hash()==before&&x.session->rev()==rev);
    gate("late join rebinds actual capsule without stepping",c.join(join,ev)&&x.world.valid(join.key)&&x.world.bindingValid(join.key)&&c.tick()==54&&x.session->confirmedTick()==54&&x.session->rev()>rev&&!x.world.restore(53));
    gate("new identity accepted, old rejected, missing survivor still advances",c.submit(954,{join.key,-200,0,true})==SubmitResult::Accepted&&c.submit(954,b)==SubmitResult::Unknown&&c.advance(954,ev)&&c.tick()==55&&c.lastUsed().size()==2&&c.lastUsed()[0].missing);
    before=x.session->hash();
    gate("reset discards queued intents and closes old epoch without step",c.submit(955,a)==SubmitResult::Accepted&&c.seal(ev)&&!c.healthy()&&c.tick()==55&&x.session->hash()==before&&c.submit(955,a)==SubmitResult::Closed&&!c.advance(955,ev)&&!c.join(join,ev)&&!c.seal(ev));
    return fail?1:0;
}
