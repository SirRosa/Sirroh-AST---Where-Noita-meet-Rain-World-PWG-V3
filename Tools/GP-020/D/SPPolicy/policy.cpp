#include "SPStartupPolicy32.h"
#include <iostream>
using namespace d32::sp;
static int total=0,fail=0;
void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
int main(){
    Policy p;
    check("idle is not a failure",p.inspect(0,-1,-1,false).phase==Phase::Idle);
    check("explicit arm",p.arm(100).phase==Phase::Holding);
    check("long startup loading remains valid below deadline",p.inspect(159.9,5000,-1,true).phase==Phase::Holding);
    check("deadline explicit failure",p.inspect(160,5000,-1,true).fault==Fault::Deadline);
    check("cannot resurrect failed session",p.release(true,true).phase==Phase::Failed&&p.arm(161).phase==Phase::Failed);
    Policy q;q.arm(100);
    check("actual normal buffer restoration and pristine cursor required",q.release(false,true).fault==Fault::UnexpectedCursorOrConfig);
    Policy r;r.arm(100);
    check("cursor started before restore rejected",r.inspect(101,5000,4994,true).fault==Fault::UnexpectedCursorOrConfig);
    Policy s;s.arm(100);
    check("external config drift rejected",s.inspect(101,5000,-1,false).fault==Fault::UnexpectedCursorOrConfig);
    Policy t;t.arm(100);
    check("absolute frame risk refused",t.inspect(101,INT32_MAX/16,-1,true).fault==Fault::AbsoluteFrameLimit);
    Policy u;u.arm(100);
    check("healthy startup transitions",u.inspect(110,5000,-1,true).phase==Phase::Holding&&u.release(true,true).phase==Phase::Released);
    check("ordinary 100ms reference gap allowed",u.inspect(110.2,5010,5004,false).phase==Phase::Released);
    check("later observed ring overrun reports failure, not repair",u.inspect(112,5080,5016,false).fault==Fault::LaterObservedOverrun);
    Policy v;v.arm(100);
    check("monotonic clock rollback refused",v.inspect(99,-1,-1,true).fault==Fault::InvalidClock);
    std::cout<<"SP_POLICY_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
