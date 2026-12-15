#include "R4ServiceLifecycle.h"
#include "WorldField/Persistence/F5RotationSupervisorWin32.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>
using namespace r4service;
using namespace std::chrono_literals;
struct Trace {
    std::vector<Status> status;
    bool operator()(Status s){status.push_back(s);return true;}
    bool has(Phase p)const{return std::any_of(status.begin(),status.end(),[&](Status s){return s.phase==p;});}
    void check(int result)const{
        assert(!status.empty()&&status.front().phase==Phase::StartPending);
        assert(status.back().phase==Phase::Stopped&&status.back().result==result);
        unsigned previous=0;
        Phase phase=Phase::Stopped;
        for(auto s:status){
            if(s.phase!=phase){previous=0;phase=s.phase;}
            if(phase==Phase::StartPending||phase==Phase::StopPending) assert(s.checkpoint==++previous);
            else assert(s.checkpoint==0);
        }
    }
};
int main(){
    {
        Control c;Trace t;
        // Hold one inert in-flight operation through STOP_PENDING. Its
        // completion, not termination, permits STOPPED.
        std::atomic<bool> drained=false;
        auto began=std::chrono::steady_clock::now();
        auto rc=run(c,[&](Control& w){
            w.markReady();
            while(!w.stopping()) std::this_thread::sleep_for(1ms);
            std::this_thread::sleep_for(60ms);
            drained=true;return 0;
        },[&](Status s){
            if(s.phase==Phase::Running)c.requestStop();
            if(s.phase==Phase::Stopped)assert(drained.load());
            return t(s);
        },5ms);
        assert(rc==0&&t.has(Phase::Running)&&t.has(Phase::StopPending));
        assert(std::count_if(t.status.begin(),t.status.end(),[](Status s){return s.phase==Phase::StopPending;})>=2);
        assert(std::chrono::steady_clock::now()-began<2s);t.check(0);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control&){return 5;},std::ref(t),5ms);
        assert(rc==5&&!t.has(Phase::Running));t.check(5);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control&)->int{throw std::runtime_error("inert");},std::ref(t),5ms);
        assert(rc==WorkerFailure&&!t.has(Phase::Running));t.check(WorkerFailure);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control& w){w.markReady();return 0;},std::ref(t),5ms);
        assert(rc==0&&t.has(Phase::Running));t.check(0);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control&){return 0;},std::ref(t),5ms);
        assert(rc==WorkerFailure&&!t.has(Phase::Running));t.check(WorkerFailure);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control& w){
            w.markReady();while(!w.stopping())std::this_thread::sleep_for(1ms);return 6;
        },[&](Status s){if(s.phase==Phase::Running)c.requestStop();return t(s);},5ms);
        assert(rc==6&&t.has(Phase::StopPending));t.check(6);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control& w){
            while(!w.stopping())std::this_thread::sleep_for(1ms);return 0;
        },[&](Status s){if(s.phase==Phase::StartPending&&s.checkpoint==2)c.requestStop();return t(s);},5ms);
        assert(rc==0&&!t.has(Phase::Running)&&t.has(Phase::StopPending));t.check(0);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control& w){
            w.markReady();while(!w.stopping())std::this_thread::sleep_for(1ms);return 0;
        },[&](Status s){t(s);return s.phase!=Phase::Running;},5ms);
        assert(rc==StatusFailure&&c.stopping()&&t.has(Phase::StopPending));t.check(StatusFailure);
    }
    {
        Control c;Trace t;bool invoked=false;
        auto rc=run(c,[&](Control&){invoked=true;return 0;},
            [&](Status s){t(s);return s.phase!=Phase::StartPending;},5ms);
        assert(rc==StatusFailure&&!invoked);t.check(StatusFailure);
    }
    {
        Control c;Trace t;
        auto rc=run(c,[](Control& w){
            w.markReady();std::this_thread::sleep_for(40ms);return 6;
        },std::ref(t),5ms);
        assert(rc==6&&t.has(Phase::Running));t.check(6);
    }
    {
        using pwg::field::a2::f5::supervisorwin::authorityConnectRetryable;
        assert(authorityConnectRetryable(ERROR_TIMEOUT));
        assert(authorityConnectRetryable(ERROR_NO_DATA));
        assert(authorityConnectRetryable(ERROR_BROKEN_PIPE));
        assert(authorityConnectRetryable(ERROR_PIPE_NOT_CONNECTED));
        assert(!authorityConnectRetryable(ERROR_INVALID_HANDLE));
        assert(!authorityConnectRetryable(ERROR_ACCESS_DENIED));
        assert(!authorityConnectRetryable(ERROR_NOT_ENOUGH_MEMORY));
        assert(!authorityConnectRetryable(ERROR_GEN_FAILURE));
    }
    std::cout<<"R4_SERVICE_LIFECYCLE_PASS cases=10 connection_classification=8 inert_worker=1 actual_SCM=NOT_RUN\n";
}
