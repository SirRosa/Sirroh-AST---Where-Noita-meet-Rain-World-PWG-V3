// Test-only, non-resource startup readiness policy. A failure is an explicit
// session failure, not a cursor jump or a successful hidden presentation.
#pragma once
#include <cmath>
#include <cstdint>
#include <limits>
#include <algorithm>
namespace d32::sp {
enum class Phase {Idle,Holding,Released,Failed};
enum class Fault {None,InvalidClock,Deadline,UnexpectedCursorOrConfig,AbsoluteFrameLimit,LaterObservedOverrun};
struct Result {Phase phase=Phase::Idle;Fault fault=Fault::None;};
class Policy {
    static constexpr double DeadlineSeconds=60.0; // isolated harness, not production SLA
    static constexpr int64_t Ring=64;
    // Keep margin for the sentinel startup expression in this exact UE version.
    static constexpr int64_t LatestSafe=std::numeric_limits<int32_t>::max()/16-4096;
    double armed=0,last=0;
    Result result;
    Result fail(Fault f){result={Phase::Failed,f};return result;}
public:
    Result arm(double now){
        if(result.phase!=Phase::Idle)return result;
        if(!std::isfinite(now)||now<0)return fail(Fault::InvalidClock);
        armed=last=now;result.phase=Phase::Holding;return result;
    }
    Result inspect(double now,int64_t latest,int64_t cursor,bool sentinel){
        if(result.phase==Phase::Failed||result.phase==Phase::Idle)return result;
        if(!std::isfinite(now)||now<last)return fail(Fault::InvalidClock);
        last=now;
        if(result.phase==Phase::Holding){
            if(now-armed>=DeadlineSeconds)return fail(Fault::Deadline);
            if(cursor!=-1||!sentinel)return fail(Fault::UnexpectedCursorOrConfig);
            if(latest>LatestSafe)return fail(Fault::AbsoluteFrameLimit);
        }else if(cursor>=0&&latest>=0&&latest-cursor>=Ring)
            return fail(Fault::LaterObservedOverrun);
        return result;
    }
    Result release(bool restored,bool cursorPristine){
        if(result.phase!=Phase::Holding)return result;
        if(!restored||!cursorPristine)return fail(Fault::UnexpectedCursorOrConfig);
        result.phase=Phase::Released;return result;
    }
    Result state()const{return result;}
};
}
