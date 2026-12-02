#pragma once
// Source-conditioned equation review only. Not a native measurement,
// admission, gameplay adapter, force-free witness or calibration result.
#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace gp020::drag_transfer {
enum class Status { FiniteMatch, ChaosClampedToZero, Invalid, BoxFloatUnrepresentable };
struct Match {
    Status status{Status::Invalid};
    double multiplier{};
    double boxCoefficient{};
};
// UE 5.8.1 CL56057345 PBDRigidsEvolutionGBF.cpp:928-934.
// A nonnegative override is a multiplier decrement, not a rate per second.
// Reject a positive override as a transfer of an original body property:
// actual CVar attestation is an independent native requirement.
inline Match finiteMatch(double chaosCoefficient, std::span<const double> chaosSteps,
                         double boxOuterDt,unsigned boxSubsteps,double overrideValue=-1.0) noexcept {
    Match m{};
    if(!std::isfinite(chaosCoefficient)||chaosCoefficient<0||
       !std::isfinite(overrideValue)||overrideValue>=0||
       chaosSteps.empty()||chaosSteps.size()>64||!std::isfinite(boxOuterDt)||
       boxOuterDt<=0||boxSubsteps==0||boxSubsteps>64) return m;
    double elapsed=0,logFactor=0;
    bool clamped=false;
    for(double dt:chaosSteps) {
        if(!std::isfinite(dt)||dt<=0)return m;
        elapsed+=dt;
        const double decrement=chaosCoefficient*dt;
        if(!std::isfinite(decrement))return m;
        if(decrement>=1)clamped=true;
        else logFactor+=std::log1p(-decrement);
    }
    // Same physical elapsed horizon. No mapping between arbitrary wall/GT
    // deltas. Tolerance only covers representational accumulation.
    const double tol=8*std::numeric_limits<double>::epsilon()*std::max(elapsed,boxOuterDt);
    if(!std::isfinite(elapsed)||std::abs(elapsed-boxOuterDt)>tol)return m;
    if(clamped) {m.status=Status::ChaosClampedToZero;return m;}
    const double boxH=boxOuterDt/double(boxSubsteps);
    if(!std::isfinite(boxH)||boxH<=0)return m;
    m.multiplier=std::exp(logFactor);
    m.boxCoefficient=std::expm1(-logFactor/double(boxSubsteps))/boxH;
    // The pinned integration uses float damping, even where an input double
    // could represent a finite mathematical solution.
    if(!std::isfinite(m.boxCoefficient)||m.boxCoefficient>std::numeric_limits<float>::max()||
       (m.boxCoefficient>0&&static_cast<float>(m.boxCoefficient)==0)||
       !std::isfinite(static_cast<float>(boxH))||static_cast<float>(boxH)==0||
       !std::isfinite(static_cast<float>(m.boxCoefficient)*static_cast<float>(boxH))||
       m.multiplier==0||!std::isfinite(m.multiplier)) {
        m.status=Status::BoxFloatUnrepresentable;return m;
    }
    m.status=Status::FiniteMatch;
    return m;
}
}
