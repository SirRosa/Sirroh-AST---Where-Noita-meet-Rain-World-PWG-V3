#pragma once
// Shared worker lifecycle. SCM adapter and inert tests use this exact code.
// The controller never terminates the worker: shutdown drains durable work.
#include <atomic>
#include <chrono>
#include <future>
#include <utility>

namespace r4service {
enum class Phase { StartPending, Running, StopPending, Stopped };
struct Status {
    Phase phase;
    unsigned checkpoint;
    int result;
};
inline constexpr int WorkerFailure=7, StatusFailure=8;
class Control {
    std::atomic<bool> stop_{false}, ready_{false};
public:
    void requestStop() noexcept { stop_.store(true); }
    bool stopping() const noexcept { return stop_.load(); }
    void markReady() noexcept { ready_.store(true); }
    bool ready() const noexcept { return ready_.load(); }
};

// Publish is a nonblocking, single-owner status sink; the SCM handler only
// requests stop. Pending checkpoints advance while the worker is draining.
template<class Worker, class Publish>
int run(Control& control, Worker&& worker, Publish&& publish,
        std::chrono::milliseconds pulse=std::chrono::milliseconds(250)) {
    Phase phase=Phase::StartPending;
    unsigned checkpoint=0;
    bool reportingFailed=false;
    const auto report=[&](Phase next,int result=0) {
        if(next!=phase) checkpoint=0;
        phase=next;
        const bool pending=phase==Phase::StartPending||phase==Phase::StopPending;
        if(pending) ++checkpoint;
        bool ok=false;
        try { ok=publish(Status{phase,pending?checkpoint:0,result}); }
        catch(...) {}
        if(!ok){ reportingFailed=true; control.requestStop(); }
        return ok;
    };
    if(!report(Phase::StartPending)){
        report(Phase::Stopped,StatusFailure);
        return StatusFailure;
    }
    std::future<int> work;
    try {
        work=std::async(std::launch::async,[&]{
            try { return worker(control); }
            catch(...) { return WorkerFailure; }
        });
    } catch(...) {
        report(Phase::Stopped,WorkerFailure);
        return WorkerFailure;
    }
    int result=WorkerFailure;
    for(;;){
        const bool done=work.wait_for(pulse)==std::future_status::ready;
        if(done){
            try { result=work.get(); } catch(...) {}
        }
        if(control.stopping()){
            if(phase!=Phase::StopPending||!done) report(Phase::StopPending);
        } else if(control.ready()&&phase==Phase::StartPending&&(!done||result==0)){
            report(Phase::Running);
        } else if(!done&&phase==Phase::StartPending){
            report(Phase::StartPending);
        }
        if(done) break;
    }
    // A worker reporting success without readiness is only valid if it
    // observed an explicit stop before startup completed.
    if(!result&&!control.ready()&&!control.stopping()) result=WorkerFailure;
    if(!result&&reportingFailed) result=StatusFailure;
    if(!report(Phase::Stopped,result)&&!result) result=StatusFailure;
    return result;
}
} // namespace r4service
