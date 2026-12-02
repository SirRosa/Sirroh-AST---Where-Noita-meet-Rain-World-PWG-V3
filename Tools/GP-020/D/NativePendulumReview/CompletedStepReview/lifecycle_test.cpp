#include "CompletedStepLifecycle.h"
#include <iostream>
using namespace gp020::completed_step;
constexpr Binding B{7,11,12};
unsigned pass=0,fail=0;
void check(bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';ok?++pass:++fail;}
Update fixture(int frame=10,double start=.25) {
    Update u{};
    constexpr double dt=.01;
    for(std::size_t i=0;i<6;++i) {
        auto& e=u.events[i];e.phase=static_cast<Phase>(i);e.solver=B.solver;
        e.frame=frame+(i>=4?1:0);e.time=start+(i>=4?dt:0);
        e.outerDt=dt;e.settings={1e-6,.02,16,Threading::SingleThread,false};e.resim=false;
        if(i>=4){
            e.bodies[0]={B.rod,State::Dynamic,true,true,true,false,{10.,0.,0.},{0.,.3,0.}};
            e.bodies[1]={B.payload,State::Dynamic,true,true,true,false,{-5.,0.,0.},{0.,-.15,0.}};
        }
    }
    return u;
}
template<std::size_t N> bool feed(Segment<N>& s,const Update& u){for(auto& e:u.events)if(!s.observe(e))return false;return true;}
template<std::size_t N> bool detach(Segment<N>& s){return s.beginDetach()&&s.delegateRemoved(Delegate::PreBuffer,true)&&s.delegateRemoved(Delegate::PostAdvance,true)&&s.delegateRemoved(Delegate::Teardown,true)&&s.removalRequested();}
template<std::size_t N> bool ready(Segment<N>& s){return s.arm()&&s.initialized()&&feed(s,fixture());}
int main(){
    const auto u=fixture();
    {Segment<2> s(B,2);check(s.arm()&&s.observe(u.events[4])&&s.observe(u.events[5])&&s.initialized()&&feed(s,u)&&feed(s,fixture(11,.26))&&s.phase()==SegmentPhase::TargetReached,"warmup then exact two complete updates");check(s.observe(fixture(12,.27).events[0])&&detach(s)&&!s.trySeal(true)&&s.snapshot().empty(),"bounded window and queued removal cannot export");s.destroyed();check(!s.trySeal(false)&&s.trySeal(true)&&s.snapshot().size()==2,"actual destruction marker plus later boundary seals");}
    {Segment<2> s(B,2);check(ready(s)&&s.beginDetach()&&s.failed()&&s.snapshot().empty(),"early detach invalidates entire prefix");}
    {Segment<2> s(B,1);check(s.arm()&&!s.observe(u.events[0])&&s.failed(),"sim event before initialization denied");}
    {Segment<2> s(B,1);check(ready(s)&&s.beginDetach()&&s.delegateRemoved(Delegate::PreBuffer,true)&&s.delegateRemoved(Delegate::PostAdvance,true)&&s.removalRequested(),"missing teardown removal setup");s.destroyed();check(!s.trySeal(true)&&s.snapshot().empty(),"missing delegate acknowledgement denies seal");}
    {Segment<2> s(B,1);check(ready(s)&&s.beginDetach()&&!s.delegateRemoved(Delegate::PostAdvance,false)&&s.failed(),"failed delegate removal sticky");}
    {Segment<2> s(B,1);check(ready(s)&&s.beginDetach()&&s.delegateRemoved(Delegate::PreBuffer,true)&&!s.delegateRemoved(Delegate::PreBuffer,true)&&s.failed(),"duplicate removal denied");}
    {Segment<2> s(B,1);check(ready(s),"unsolicited destructor setup");s.destroyed();check(s.failed()&&s.snapshot().empty(),"unsolicited destruction invalidates");}
    {Segment<2> s(B,1);check(ready(s)&&detach(s)&&!s.observe(u.events[0])&&s.failed(),"callback after detach starts denied");}
    {Segment<2> s(B,1);check(ready(s)&&detach(s),"teardown setup");s.invalidate();s.destroyed();check(!s.trySeal(true)&&s.snapshot().empty(),"teardown cannot seal");}
    {Segment<2> s(B,1);check(ready(s)&&detach(s),"late callback setup");s.destroyed();check(s.trySeal(true)&&!s.observe(u.events[5])&&s.snapshot().empty(),"late callback revokes sealed view");}
    {Segment<2> s(B,1);check(s.arm()&&s.beginDetach(true)&&s.failed()&&s.removalRequested(),"abort before init permits cleanup only");s.destroyed();check(!s.trySeal(true),"aborted segment not exportable");}
    {Segment<2> s(B,3);check(!s.arm()&&s.failed(),"target above capacity rejected");}
    {Segment<2> s(B,1);check(s.arm()&&s.initialized()&&!s.initialized()&&s.failed(),"duplicate init rejected");}
    {Segment<2> s(B,1);check(s.arm()&&s.initialized()&&s.observe(u.events[0])&&!s.observe(u.events[2])&&s.failed(),"native phase gap sticky");}
    std::cout<<"LIFECYCLE_RESULT "<<pass<<"/"<<pass+fail<<" PASS\n";return fail?1:0;
}
