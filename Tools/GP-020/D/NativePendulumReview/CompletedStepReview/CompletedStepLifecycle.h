#pragma once
#include "CompletedStepCapture.h"

namespace gp020::completed_step {
// One bounded diagnostic segment. GT lifecycle calls and phase calls must be
// serialized by the native owner at a proven SingleThread pre-dispatch
// boundary. The sticky invalidation and destructor marker are atomic; this
// is not a scheduler lock or a replacement for native detach evidence.
enum class SegmentPhase : std::uint8_t { Dormant, WaitingInit, Recording, TargetReached, Detaching, Sealed };
enum class Delegate : std::uint8_t { PreBuffer=1, PostAdvance=2, Teardown=4 };

template<std::size_t Capacity=256>
class Segment final {
    Capture<Capacity> capture_;
    const std::size_t target_;
    std::size_t completed_{};
    std::atomic<SegmentPhase> phase_{SegmentPhase::Dormant};
    std::atomic<bool> invalid_{false};
    std::atomic<bool> initialized_{false}, removalRequested_{false}, destroyed_{false};
    std::atomic<unsigned> removed_{0};
    std::atomic_flag writer_=ATOMIC_FLAG_INIT;
    static constexpr unsigned allDelegates=7;
    struct Guard { std::atomic_flag& flag; ~Guard(){flag.clear(std::memory_order_release);} };
    bool enter() noexcept {
        if(writer_.test_and_set(std::memory_order_acquire)){invalidate();return false;}
        return true;
    }
    bool healthy() const noexcept {return !invalid_.load(std::memory_order_acquire)&&capture_.errors()==0;}
public:
    explicit Segment(Binding binding,std::size_t target) noexcept: capture_(binding),target_(target) {
        if(target==0||target>Capacity||!validBinding(binding))invalidate();
    }
    Segment(const Segment&)=delete;
    Segment& operator=(const Segment&)=delete;
    void invalidate() noexcept {invalid_.store(true,std::memory_order_release);capture_.invalidate();}
    [[nodiscard]] SegmentPhase phase() const noexcept{return phase_.load(std::memory_order_acquire);}
    [[nodiscard]] bool failed() const noexcept{return !healthy();}
    [[nodiscard]] bool arm() noexcept {
        if(!enter())return false;
        Guard g{writer_};
        if(!healthy()||phase()!=SegmentPhase::Dormant){invalidate();return false;}
        phase_.store(SegmentPhase::WaitingInit,std::memory_order_release);
        return true;
    }
    // Called only by the actual registered simulation callback's native
    // OnPostInitialize_Internal, not by the registration return value.
    [[nodiscard]] bool initialized() noexcept {
        if(!enter())return false;
        Guard g{writer_};
        if(!healthy()||phase()!=SegmentPhase::WaitingInit||initialized_.exchange(true)){
            invalidate();return false;
        }
        phase_.store(SegmentPhase::Recording,std::memory_order_release);
        return true;
    }
    // Before native initialization, or after exactly the predeclared number
    // of whole updates, a phase may be outside the observation window.
    // After detach begins, ANY phase is unexpected and invalidates export.
    [[nodiscard]] bool observe(const Event& e) noexcept {
        if(!enter())return false;
        Guard g{writer_};
        if(!healthy())return false;
        const auto p=phase();
        if(p==SegmentPhase::WaitingInit){
            // Solver delegates can run before the queued callback is installed.
            if(e.phase==Phase::PreBuffer||e.phase==Phase::PostAdvance)return true;
            invalidate();return false;
        }
        if(p==SegmentPhase::TargetReached)return true;
        if(p!=SegmentPhase::Recording){invalidate();return false;}
        if(!capture_.record(e)){invalidate();return false;}
        if(e.phase==Phase::PostAdvance&&++completed_==target_)
            phase_.store(SegmentPhase::TargetReached,std::memory_order_release);
        return true;
    }
    // No implicit prefix success. Abort still enters detach so the native
    // owner can clean up its resources, but can never publish data.
    [[nodiscard]] bool beginDetach(bool abort=false) noexcept {
        if(!enter())return false;
        Guard g{writer_};
        const auto p=phase();
        if(p!=SegmentPhase::WaitingInit&&p!=SegmentPhase::Recording&&p!=SegmentPhase::TargetReached){
            invalidate();return false;
        }
        if(abort||p!=SegmentPhase::TargetReached||!healthy())invalidate();
        phase_.store(SegmentPhase::Detaching,std::memory_order_release);
        return true;
    }
    // Record actual return values from the three individual native Remove*
    // calls. A false result or a duplicate acknowledgement is not proof.
    [[nodiscard]] bool delegateRemoved(Delegate d,bool success) noexcept {
        if(!enter())return false;
        Guard g{writer_};
        const unsigned bit=static_cast<unsigned>(d);
        if(phase()!=SegmentPhase::Detaching||!success||(bit!=1&&bit!=2&&bit!=4)||
           (removed_.load(std::memory_order_acquire)&bit)){
            invalidate();return false;
        }
        removed_.fetch_or(bit,std::memory_order_release);
        return true;
    }
    // Must run before calling native UnregisterAndFree. That API queues the
    // removal; it does not prove removal/destruction.
    [[nodiscard]] bool removalRequested() noexcept {
        if(!enter())return false;
        Guard g{writer_};
        if(phase()!=SegmentPhase::Detaching||removalRequested_.exchange(true)){
            invalidate();return false;
        }
        return true;
    }
    void destroyed() noexcept {
        if(!removalRequested_.load(std::memory_order_acquire)||
           phase()!=SegmentPhase::Detaching||destroyed_.exchange(true,std::memory_order_acq_rel))
            invalidate();
    }
    // Called at a later actual natural GT pre-dispatch boundary, AFTER the
    // destructor has returned and scheduler quiescence independently checked.
    // A pending marker is not a failure; polling is nonblocking.
    [[nodiscard]] bool trySeal(bool laterQuiescentBoundary) noexcept {
        if(!enter())return false;
        Guard g{writer_};
        if(!healthy()||phase()!=SegmentPhase::Detaching||!laterQuiescentBoundary||
           !initialized_.load(std::memory_order_acquire)||completed_!=target_||
           removed_.load(std::memory_order_acquire)!=allDelegates||
           !removalRequested_.load(std::memory_order_acquire)||!destroyed_.load(std::memory_order_acquire))
            return false;
        if(!capture_.seal(true,true)){invalidate();return false;}
        phase_.store(SegmentPhase::Sealed,std::memory_order_release);
        return true;
    }
    [[nodiscard]] std::span<const Update> snapshot() const noexcept {
        if(!healthy()||phase()!=SegmentPhase::Sealed)return {};
        return capture_.snapshot();
    }
};
}
