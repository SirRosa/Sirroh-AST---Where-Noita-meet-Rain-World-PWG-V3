#pragma once
// Portable single-producer capture core for a future read-only native observer.
// NOT a Chaos adapter. External registration, actual body/solver binding,
// scheduling and detach/quiescence must be independently proved by integration.
// Never allocate, wait, serialize, log or access UObject on the callback path.
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>

namespace gp020::completed_step {
enum class Phase : std::uint8_t { PreSimulate, PreIntegrate, PostIntegrate, PostSolve, PreBuffer, PostAdvance };
enum class Threading : std::uint8_t { Unknown, SingleThread, TaskGraph };
enum class State : std::uint8_t { Unknown, Dynamic, Sleeping, Kinematic, Static };
enum class Error : std::uint32_t {
    None=0, InvalidBinding=1, WrongPhase=2, InvalidClock=4, Drift=8, InvalidBody=16,
    Overflow=32, ConcurrentWriter=64, Invalidated=128, UnsafeSeal=256, LateEvent=512
};
using Vec3=std::array<double,3>;
struct Settings {
    double minDt{},maxDt{};
    std::int32_t maxSubsteps{};
    Threading threading{Threading::Unknown};
    bool asyncResults{true};
    friend bool operator==(const Settings&,const Settings&)=default;
};
struct Binding {
    // Opaque receipt-local incarnation IDs assigned only by an independently
    // validated native binding. Never use raw pointer values as tokens.
    std::uint64_t solver{},rod{},payload{};
    friend bool operator==(const Binding&,const Binding&)=default;
};
struct Body {
    std::uint64_t token{};
    State state{State::Unknown};
    bool valid{},ownerVerified{},sameSolver{},disabled{true};
    Vec3 v{},w{};
    friend bool operator==(const Body&,const Body&)=default;
};
struct Event {
    Phase phase{Phase::PreSimulate};
    std::uint64_t solver{};
    std::int32_t frame{-1};
    double time{},outerDt{};
    Settings settings{};
    bool resim{true};
    // Fixed role order: rod then payload. Required only in final two phases.
    std::array<Body,2> bodies{};
};
struct Update {
    std::uint32_t sequence{};
    std::array<Event,6> events{};
};
static_assert(std::is_trivially_copyable_v<Event> && std::is_trivially_copyable_v<Update>);
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);
inline bool finiteVec(const Vec3& x) noexcept {
    return std::isfinite(x[0])&&std::isfinite(x[1])&&std::isfinite(x[2]);
}
inline bool validBinding(const Binding& b) noexcept {
    return b.solver&&b.rod&&b.payload&&b.rod!=b.payload;
}
inline bool validSettings(const Settings& s) noexcept {
    return std::isfinite(s.minDt)&&s.minDt>=0&&std::isfinite(s.maxDt)&&s.maxSubsteps>=1&&
        !s.asyncResults&&(s.threading==Threading::SingleThread||s.threading==Threading::TaskGraph);
}
inline bool near(double a,double b) noexcept {
    if(!std::isfinite(a)||!std::isfinite(b))return false;
    const auto ulp=[](double x) noexcept {
        x=std::abs(x);
        const double n=std::nextafter(x,std::numeric_limits<double>::infinity());
        return std::isfinite(n)?n-x:x-std::nextafter(x,0.0);
    };
    double tol=1e-12;
    const double ua=8*ulp(a),ub=8*ulp(b);
    if(ua>tol)tol=ua;
    if(ub>tol)tol=ub;
    return std::abs(a-b)<=tol;
}
inline bool validBody(const Body& b,std::uint64_t token) noexcept {
    return b.token==token&&b.valid&&b.ownerVerified&&b.sameSolver&&
        !b.disabled&&b.state==State::Dynamic&&finiteVec(b.v)&&finiteVec(b.w);
}
// Allocate this object and backing array on a controlled external thread
// BEFORE registration. Never stack-allocate Capture<4096> on a callback stack.
// No reset/rearm, reuse or live streaming. One bounded immutable segment only.
template<std::size_t Capacity=4096>
class Capture final {
    static_assert(Capacity>0&&Capacity<=4096);
    Binding binding_;
    std::array<Update,Capacity> updates_{};
    std::size_t complete_{};
    std::size_t phase_{};
    Settings stable_{};
    std::atomic<std::uint32_t> errors_{0};
    std::atomic<bool> sealed_{false};
    std::atomic_flag writer_=ATOMIC_FLAG_INIT;
    void fail(Error e) noexcept { errors_.fetch_or(static_cast<std::uint32_t>(e),std::memory_order_release); }
    struct Guard {
        std::atomic_flag& flag;
        ~Guard(){flag.clear(std::memory_order_release);}
    };
public:
    explicit Capture(Binding b) noexcept:binding_(b) {
        if(!validBinding(b))fail(Error::InvalidBinding);
    }
    Capture(const Capture&)=delete;
    Capture& operator=(const Capture&)=delete;
    // Invalidation can come from an unregister/teardown watcher even when
    // no capture event is running. Sticky; cannot be cleared or rearmed.
    void invalidate() noexcept {fail(Error::Invalidated);}
    [[nodiscard]] std::uint32_t errors() const noexcept {
        return errors_.load(std::memory_order_acquire);
    }
    [[nodiscard]] bool record(const Event& e) noexcept {
        if(writer_.test_and_set(std::memory_order_acquire)){
            fail(Error::ConcurrentWriter);return false;
        }
        Guard guard{writer_};
        if(sealed_.load(std::memory_order_acquire)){fail(Error::LateEvent);return false;}
        if(errors())return false;
        if(complete_>=Capacity){fail(Error::Overflow);return false;}
        if(static_cast<std::size_t>(e.phase)!=phase_){fail(Error::WrongPhase);return false;}
        if(e.solver!=binding_.solver||e.resim){fail(Error::InvalidBinding);return false;}
        if(!validSettings(e.settings)||!std::isfinite(e.time)||e.time<0||
           !std::isfinite(e.outerDt)||e.outerDt<=0||e.frame<0){
            fail(Error::InvalidClock);return false;
        }
        auto& current=updates_[complete_];
        if(phase_==0){
            if(e.frame==std::numeric_limits<std::int32_t>::max()||
               !(e.outerDt>e.settings.minDt)||
               (e.settings.maxDt>0&&e.outerDt>e.settings.maxDt)){
                fail(Error::InvalidClock);return false;
            }
            if(complete_){
                const auto& last=updates_[complete_-1].events[5];
                if(last.frame!=e.frame||!near(last.time,e.time)||!(stable_==e.settings)){
                    fail(Error::Drift);return false;
                }
            }else stable_=e.settings;
            current.sequence=static_cast<std::uint32_t>(complete_);
        }else{
            const auto& start=current.events[0];
            const bool finalPhase=phase_>=4;
            const double end=start.time+start.outerDt;
            if(!std::isfinite(end)||end<=start.time||
               e.frame!=start.frame+(finalPhase?1:0)||
               !near(e.time,finalPhase?end:start.time)||
               (finalPhase&&e.time<=start.time)||e.outerDt!=start.outerDt||
               !(stable_==e.settings)){
                fail(Error::Drift);return false;
            }
            if(finalPhase&&(!validBody(e.bodies[0],binding_.rod)||!validBody(e.bodies[1],binding_.payload))){
                fail(Error::InvalidBody);return false;
            }
            if(phase_==5&&!(e.bodies==current.events[4].bodies)){
                fail(Error::InvalidBody);return false;
            }
        }
        current.events[phase_]=e;
        ++phase_;
        if(phase_==6){phase_=0;++complete_;}
        return errors()==0;
    }
    // Call only AFTER all delegates/callbacks have been removed and native
    // scheduling is proven quiescent. The booleans are external requirements,
    // NOT a lock or native proof; caller must never lie to make capture pass.
    // No implicit prefix success, even for an incomplete final update.
    [[nodiscard]] bool seal(bool callbacksDetached,bool schedulerQuiescent) noexcept {
        if(writer_.test_and_set(std::memory_order_acquire)){
            fail(Error::ConcurrentWriter);return false;
        }
        Guard guard{writer_};
        if(sealed_.load(std::memory_order_acquire)||!callbacksDetached||
           !schedulerQuiescent||phase_!=0||complete_==0){
            fail(Error::UnsafeSeal);return false;
        }
        if(errors())return false;
        sealed_.store(true,std::memory_order_release);
        return true;
    }
    // Returned view is valid only for the lifetime of this detached capture.
    // No access while live; any detected late event/teardown invalidates it.
    [[nodiscard]] std::span<const Update> snapshot() const noexcept {
        if(!sealed_.load(std::memory_order_acquire)||errors())return {};
        return {updates_.data(),complete_};
    }
};
}
