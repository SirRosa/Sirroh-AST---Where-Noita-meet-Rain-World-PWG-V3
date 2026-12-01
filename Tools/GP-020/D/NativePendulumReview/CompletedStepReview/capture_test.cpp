#include "CompletedStepCapture.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <new>
#include <string_view>
#include <thread>

using namespace gp020::completed_step;
static constexpr Binding binding{7,11,12};
static std::atomic<unsigned> allocations{0};
void* operator new(std::size_t n) {
    allocations.fetch_add(1,std::memory_order_relaxed);
    if(auto p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
static unsigned passed=0,failed=0;
void check(bool yes,const char* name){
    std::cout<<(yes?"PASS ":"FAIL ")<<name<<'\n';
    yes?++passed:++failed;
}
Update fixture(int frame=10,double start=.25,double dt=1./60.,double max=.016667){
    Update u{};
    for(std::size_t i=0;i<6;++i){
        auto& e=u.events[i];
        e.phase=static_cast<Phase>(i);e.solver=binding.solver;
        e.frame=frame+(i>=4?1:0);e.time=start+(i>=4?dt:0);
        e.outerDt=dt;e.settings={1e-6,max,16,Threading::TaskGraph,false};e.resim=false;
        if(i>=4){
            e.bodies[0]={binding.rod,State::Dynamic,true,true,true,false,{100.,0.,0.},{0.,.3,0.}};
            e.bodies[1]={binding.payload,State::Dynamic,true,true,true,false,{-50.,0.,0.},{0.,-.15,0.}};
        }
    }
    return u;
}
template<std::size_t N> bool feed(Capture<N>& c,const Update& u){
    for(auto& e:u.events)if(!c.record(e))return false;
    return true;
}
template<std::size_t N> bool rejected(Capture<N>& c,Error error){
    return (c.errors()&static_cast<std::uint32_t>(error))&&c.snapshot().empty()&&!c.seal(true,true);
}
// GT-only test exporter. No UE/physics. The actual production serializer
// must preserve this schema and independently attest native source/lifetime.
const char* phaseName(Phase p){
    constexpr const char* names[]={"PRE_SIMULATE","PRE_INTEGRATE","POST_INTEGRATE","POST_SOLVE","PRE_BUFFER","POST_ADVANCE"};
    return names[static_cast<std::size_t>(p)];
}
const char* threadName(Threading t){return t==Threading::SingleThread?"SingleThread":"TaskGraph";}
const char* truth(bool b){return b?"true":"false";}
void vectorJson(std::ostream& f,const Vec3& v){f<<'['<<v[0]<<','<<v[1]<<','<<v[2]<<']';}
bool exportPacket(std::span<const Update> updates,const char* path){
    std::ofstream f(path,std::ios::binary);
    f.imbue(std::locale::classic());
    f<<std::setprecision(std::numeric_limits<double>::max_digits10);
    f<<R"({"schema":"GP020.CompletedStepReview.v1","engine_cl":56057345,"solver_source_sha256":"fd4babbb48126a16336de46900845f70f8530acc3afa210117f658252e765525","evolution_source_sha256":"c4095c6681f4480a1141de4e05a692a3977b5445e64608d9d7eb0bf3d301e42a","world":"/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference","role":"authority_sp","run":"cpp-synthetic","nonce":"cpp-nonce","solver_token":"s7","body_tokens":{"rod":"b11","payload":"b12"},"observation_only":true,"source_phase":"PT_POST_ADVANCE_BUFFERED","force_free_proven":false,"admission":false,"dropped_events":0,"overflow":false,"teardown_invalidated":false,"settings_change_observed":false,"async_results":false,"updates":[)";
    bool first=true;
    for(const auto& u:updates){
        if(!first)f<<',';
        first=false;
        f<<R"({"sequence":)"<<u.sequence<<R"(,"events":[)";
        for(std::size_t i=0;i<6;++i){
            auto& e=u.events[i];
            if(i)f<<',';
            f<<R"({"phase":")"<<phaseName(e.phase)<<R"(","solver_token":"s)"<<e.solver
             <<R"(","frame":)"<<e.frame<<R"(,"time_s":)"<<e.time<<R"(,"outer_dt_s":)"<<e.outerDt
             <<R"(,"min_dt_s":)"<<e.settings.minDt<<R"(,"max_dt_s":)"<<e.settings.maxDt
             <<R"(,"max_substeps":)"<<e.settings.maxSubsteps<<R"(,"async_results":)"<<truth(e.settings.asyncResults)
             <<R"(,"threading_mode":")"<<threadName(e.settings.threading)<<R"(","resim":)"<<truth(e.resim);
            if(i>=4){
                f<<R"(,"bodies":[)";
                for(std::size_t j=0;j<2;++j){
                    if(j)f<<',';
                    const auto& b=e.bodies[j];
                    f<<R"({"role":")"<<(j?"payload":"rod")<<R"(","body_token":"b)"<<b.token
                     <<R"(","state":"DYNAMIC","valid":)"<<truth(b.valid)<<R"(,"original_owner_verified":)"<<truth(b.ownerVerified)
                     <<R"(,"same_solver_verified":)"<<truth(b.sameSolver)<<R"(,"disabled":)"<<truth(b.disabled)
                     <<R"(,"v_cm_s":)";vectorJson(f,b.v);f<<R"(,"w_rad_s":)";vectorJson(f,b.w);f<<'}';
                }
                f<<']';
            }
            f<<'}';
        }
        f<<"]}";
    }
    f<<"]}";f.flush();return f.good();
}
int main(int argc,char** argv){
    const auto u=fixture();
    {
        Capture<3> c(binding);
        check(c.snapshot().empty(),"no live export");
        auto v=fixture(11,.25+1./60.,.0125);auto w=fixture(12,.25+1./60.+.0125,.01);
        const auto before=allocations.load();
        const bool ok=feed(c,u)&&feed(c,v)&&feed(c,w)&&c.seal(true,true);
        const auto after=allocations.load();
        check(ok&&c.snapshot().size()==3&&c.snapshot()[2].sequence==2,"three contiguous variable dt updates");
        check(before==after,"no ordinary heap allocation on producer/seal path");
        check(argc==2&&exportPacket(c.snapshot(),argv[1]),"export C++ actual synthetic event bytes for Python validator");
    }
    {Capture<1> c({7,11,11});check(rejected(c,Error::InvalidBinding),"alias binding denied");}
    {Capture<1> c(binding);check(!c.record(u.events[1])&&rejected(c,Error::WrongPhase),"wrong initial phase denied");}
    {Capture<1> c(binding);auto v=u;v.events[1].phase=Phase::PreSimulate;check(!feed(c,v)&&rejected(c,Error::WrongPhase),"duplicate phase denied");}
    {Capture<1> c(binding);check(c.record(u.events[0])&&c.record(u.events[1])&&c.record(u.events[2])&&c.record(u.events[3])&&!c.record(u.events[1])&&rejected(c,Error::WrongPhase),"second inner integration denied");}
    {Capture<1> c(binding);check(!feed(c,fixture(10,.25,.01666700000001))&&rejected(c,Error::InvalidClock),"clipped remainder denied");}
    {Capture<1> c(binding);check(!feed(c,fixture(10,.25,1e-6))&&rejected(c,Error::InvalidClock),"minimum equality no step denied");}
    {Capture<1> c(binding);check(feed(c,fixture(10,.25,.016667))&&c.seal(true,true),"max equality full step");}
    {Capture<1> c(binding);check(feed(c,fixture(10,.25,.025,0))&&c.seal(true,true),"nonpositive max source branch");}
    {Capture<1> c(binding);auto v=u;v.events[0].outerDt=std::numeric_limits<double>::infinity();check(!feed(c,v)&&rejected(c,Error::InvalidClock),"nonfinite dt");}
    {Capture<1> c(binding);auto v=u;v.events[0].settings.asyncResults=true;check(!feed(c,v)&&rejected(c,Error::InvalidClock),"async denied");}
    {Capture<1> c(binding);auto v=u;v.events[0].settings.threading=Threading::Unknown;check(!feed(c,v)&&rejected(c,Error::InvalidClock),"unknown scheduler denied");}
    {Capture<1> c(binding);auto v=u;v.events[2].settings.threading=Threading::SingleThread;check(!feed(c,v)&&rejected(c,Error::Drift),"scheduler drift");}
    {Capture<1> c(binding);auto v=u;v.events[3].settings.maxDt=.02;check(!feed(c,v)&&rejected(c,Error::Drift),"settings drift");}
    {Capture<1> c(binding);auto v=u;v.events[5].frame=10;check(!feed(c,v)&&rejected(c,Error::Drift),"end frame drift");}
    {Capture<1> c(binding);auto v=u;v.events[4].time+=.01;check(!feed(c,v)&&rejected(c,Error::Drift),"time phase drift");}
    {Capture<1> c(binding);auto v=u;v.events[2].resim=true;check(!feed(c,v)&&rejected(c,Error::InvalidBinding),"resim denied");}
    {Capture<1> c(binding);auto v=u;v.events[4].solver=8;check(!feed(c,v)&&rejected(c,Error::InvalidBinding),"wrong solver");}
    {Capture<1> c(binding);auto v=u;v.events[4].bodies[0].ownerVerified=false;check(!feed(c,v)&&rejected(c,Error::InvalidBody),"unproved owner");}
    {Capture<1> c(binding);auto v=u;v.events[4].bodies[0].token=12;check(!feed(c,v)&&rejected(c,Error::InvalidBody),"actual body alias");}
    {Capture<1> c(binding);auto v=u;v.events[5].bodies[1].state=State::Sleeping;check(!feed(c,v)&&rejected(c,Error::InvalidBody),"sleep invalidates segment");}
    {Capture<1> c(binding);auto v=u;v.events[4].bodies[0].w[0]=std::numeric_limits<double>::quiet_NaN();check(!feed(c,v)&&rejected(c,Error::InvalidBody),"nonfinite body data");}
    {Capture<1> c(binding);auto v=u;v.events[5].bodies[0].v[0]=99.;check(!feed(c,v)&&rejected(c,Error::InvalidBody),"buffering velocity drift");}
    {Capture<2> c(binding);check(feed(c,u)&&!feed(c,fixture(12,.25+1./60.))&&rejected(c,Error::Drift),"frame skip denies whole segment");}
    {Capture<2> c(binding);check(feed(c,u)&&!feed(c,fixture(11,.25+1./60.+.001))&&rejected(c,Error::Drift),"time gap denies whole segment");}
    {Capture<1> c(binding);check(feed(c,u)&&!c.record(fixture(11,.25+1./60.).events[0])&&rejected(c,Error::Overflow),"overflow no prefix success");}
    {Capture<2> c(binding);check(feed(c,u)&&c.record(fixture(11,.25+1./60.).events[0])&&!c.seal(true,true)&&rejected(c,Error::UnsafeSeal),"incomplete final update no prefix success");}
    {Capture<1> c(binding);check(feed(c,u)&&!c.seal(false,true)&&rejected(c,Error::UnsafeSeal),"detach required");}
    {Capture<1> c(binding);check(feed(c,u)&&!c.seal(true,false)&&rejected(c,Error::UnsafeSeal),"quiescence required");}
    {Capture<1> c(binding);check(!c.seal(true,true)&&rejected(c,Error::UnsafeSeal),"empty capture denied");}
    {Capture<1> c(binding);check(feed(c,u),"teardown precondition");c.invalidate();check(rejected(c,Error::Invalidated),"teardown invalidates complete prefix");}
    {Capture<1> c(binding);check(feed(c,u)&&c.seal(true,true)&&!c.record(u.events[0])&&rejected(c,Error::LateEvent),"late callback invalidates sealed capture");}
    {Capture<1> c(binding);check(feed(c,u)&&c.seal(true,true),"sealed capture precondition");c.invalidate();check(c.snapshot().empty(),"late invalidation prevents new export");}
    {Capture<1> c(binding);std::thread t([&](){(void)feed(c,u);});t.join();check(c.seal(true,true)&&c.snapshot().size()==1,"quiesced producer to external consumer handoff");}
    // Controlled cross-thread invalidation, no concurrent reads of live storage.
    {Capture<1> c(binding);std::thread t([&](){c.invalidate();});t.join();check(!feed(c,u)&&rejected(c,Error::Invalidated),"cross-thread invalidation sticky");}
    std::cout<<"CAPTURE_RESULT "<<passed<<"/"<<passed+failed<<" PASS\n";
    return failed?1:0;
}
