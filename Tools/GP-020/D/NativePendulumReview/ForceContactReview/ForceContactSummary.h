#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace gp020::force_contact {
// One native post-solve allocator view, NOT a full-step absence proof.
// CCD and ordinary lists are separate; an entry can occur in both.
enum class Role:std::uint8_t {Foreign,Rod,Payload,Unknown};
enum class Phase:std::uint8_t {PreIntegrate,PostIntegrate,PostSolve};
using Vec=std::array<double,3>;
inline bool finite(const Vec& v) noexcept {return std::isfinite(v[0])&&std::isfinite(v[1])&&std::isfinite(v[2]);}
struct IntegrationInput {
    bool valid{};
    Phase phase{};
    std::uint64_t token{};
    int frame{-1};
    Vec v{},w{},savedV{},savedW{},acceleration{},angularAcceleration{},linearImpulseVelocity{},angularImpulseVelocity{};
    double linearDrag{},angularDrag{},maxLinearSpeedSq{},maxAngularSpeedSq{};
    bool gravity{},gyro{};
};
struct Pair {
    Role a{Role::Unknown},b{Role::Unknown};
    bool distinct{},shapesPresent{},enabled{},ccd{};
    unsigned points{},activePoints{};
    Vec accumulatedRaw{}; // native mixes impulse with pushout / dt
};
struct ListSummary {
    static constexpr unsigned maxSlots=4096,maxPoints=64;
    unsigned expected{},visited{},nullSlots{},invalidSlots{};
    unsigned rodForeign{},payloadForeign{},rodPayload{},other{};
    unsigned enabledTargetEntries{},activeTargetPoints{};
    double maxTargetRawComponent{};
    bool overflow{};
    void begin(unsigned slots) noexcept {expected=slots;if(slots>maxSlots)overflow=true;}
    void nullSlot() noexcept {if(visited>=expected||visited>=maxSlots){overflow=true;return;}++visited;++nullSlots;}
    void add(const Pair& p) noexcept {
        if(visited>=expected||visited>=maxSlots){overflow=true;return;}
        ++visited;
        if(!p.distinct||!p.shapesPresent||p.a==Role::Unknown||p.b==Role::Unknown||
           p.points>maxPoints||p.activePoints>p.points||(!p.enabled&&p.activePoints)||!finite(p.accumulatedRaw)){
            ++invalidSlots;return;
        }
        const bool aRod=p.a==Role::Rod,bRod=p.b==Role::Rod,aBob=p.a==Role::Payload,bBob=p.b==Role::Payload;
        if((aRod&&bRod)||(aBob&&bBob)){++invalidSlots;return;}
        if((aRod&&bBob)||(bRod&&aBob))++rodPayload;
        else if(aRod||bRod)++rodForeign;
        else if(aBob||bBob)++payloadForeign;
        else {++other;return;}
        if(p.enabled)++enabledTargetEntries;
        activeTargetPoints+=p.activePoints;
        for(double x:p.accumulatedRaw)if(std::abs(x)>maxTargetRawComponent)maxTargetRawComponent=std::abs(x);
    }
    [[nodiscard]] bool completeView() const noexcept {
        return !overflow&&expected==visited&&nullSlots==0&&invalidSlots==0;
    }
    [[nodiscard]] unsigned targetEntries() const noexcept {return rodForeign+payloadForeign+rodPayload;}
};
struct PostSolveSnapshot {
    bool originalPinsVerified{};
    int frame{-1};
    int allocatorEpoch{-1};
    ListSummary ordinary{},ccd{};
    [[nodiscard]] bool completeViews() const noexcept {
        return originalPinsVerified&&frame>=0&&allocatorEpoch>=0&&ordinary.completeView()&&ccd.completeView();
    }
    // A positive candidate is useful for rejecting isolation; even two
    // complete empty views cannot establish absence earlier in the step.
    [[nodiscard]] bool observedTargetCandidate() const noexcept {
        return ordinary.targetEntries()!=0||ccd.targetEntries()!=0;
    }
    static constexpr bool isolationProven=false;
};
}
