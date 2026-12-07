#include "Traversal/NativeWarpTargets.h"
#include "MotionWarpingComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/StrongObjectPtr.h"

namespace pwg::traversal {
struct FNativeWarpTargets::FImpl {
    struct FAnchor { FName Name; TStrongObjectPtr<USceneComponent> Component; };
    TWeakObjectPtr<UMotionWarpingComponent> Warp;
    TArray<FAnchor> Anchors;
    FWarpLease Lease;
    uint64 Generation=0,Serial=0;
    bool Matches(const FWarpLease& L) const {
        return L.IsValid() && Lease.IsValid() && L.ScopeId==Lease.ScopeId &&
            L.Sequence==Lease.Sequence && L.Generation==Lease.Generation;
    }
    void Clear() {
        // Compare actual component identity: a later native action may have overwritten the same name.
        for(auto& A:Anchors) {
            if(auto* W=Warp.Get()) {
                const auto* T=W->FindWarpTarget(A.Name);
                if(T && T->Component.Get()==A.Component.Get()) W->RemoveWarpTarget(A.Name);
            }
            if(A.Component.IsValid()) {
                if(auto* Owner=A.Component->GetOwner()) Owner->RemoveInstanceComponent(A.Component.Get());
                A.Component->DestroyComponent();
            }
        }
        Anchors.Empty();
    }
    bool Owns(FName Name,const USceneComponent* Component) const {
        for(const auto& A:Anchors) if(A.Name==Name && A.Component.Get()==Component) return true;
        return false;
    }
};
FNativeWarpTargets::FNativeWarpTargets():Impl(MakeUnique<FImpl>()) {}
FNativeWarpTargets::~FNativeWarpTargets() { check(IsInGameThread()); Impl->Clear(); }
FWarpLease FNativeWarpTargets::Acquire(UMotionWarpingComponent* Warp,const Scope& ScopeId,uint64 Sequence) {
    check(IsInGameThread());
    if(Impl->Lease.IsValid() || !IsValid(Warp) || !IsValid(Warp->GetOwner()) ||
       !Warp->GetWorld() || !ScopeId.valid() || !Sequence || Impl->Generation==MAX_uint64) return {};
    Impl->Warp=Warp; Impl->Serial=0;
    Impl->Lease={ScopeId,Sequence,++Impl->Generation}; return Impl->Lease;
}
EWarpPublish FNativeWarpTargets::Publish(const FWarpLease& L,uint64 Serial,const Decision& D,const View& V,
                                        const FVector& Origin,TConstArrayView<FWarpBinding> Bindings) {
    check(IsInGameThread());
    if(!Impl->Matches(L) || !Serial || Serial<=Impl->Serial) return EWarpPublish::Stale;
    Impl->Serial=Serial;
    auto Fail=[this](EWarpPublish Why){ Impl->Clear(); return Why; };
    auto* W=Impl->Warp.Get();
    if(!IsValid(W) || !IsValid(W->GetOwner())) return Fail(EWarpPublish::Invalid);
    // AwaitView/Abort/Complete expose no usable targets, even if an old frame remains visually plausible.
    if(D.outcome==Outcome::AwaitView || D.outcome==Outcome::Abort || D.outcome==Outcome::Complete)
        return Fail(EWarpPublish::Suspended);
    if(D.outcome!=Outcome::Proceed || !D.next.active || !D.next.plan.valid() ||
       !(D.next.plan.scope==L.ScopeId) || D.next.plan.sequence!=L.Sequence ||
       !(V.scope==L.ScopeId) || !V.coherent || !V.receipt || D.next.lastTick!=V.tick ||
       D.next.plan.profile!=V.profile || Origin.ContainsNaN() ||
       Bindings.Num()>int32(RoleCount) || (D.resolved&0xf0))
        return Fail(EWarpPublish::Invalid);
    TArray<FTransform,TInlineAllocator<RoleCount>> Transforms;
    // Validate the ENTIRE publication and ownership before mutating any target.
    for(int32 I=0;I<Bindings.Num();++I) {
        const auto& B=Bindings[I]; const auto R=unsigned(B.SourceRole);
        if(B.Name.IsNone() || R>=RoleCount || !(D.resolved&(1u<<R)) ||
           !D.anchors[R].valid() || B.Offset.ContainsNaN() || B.Offset.Y!=0 ||
           B.Rotation.ContainsNaN() || !B.Rotation.IsNormalized())
            return Fail(EWarpPublish::Invalid);
        for(int32 J=0;J<I;++J) if(Bindings[J].Name==B.Name) return Fail(EWarpPublish::Invalid);
        if(const auto* T=W->FindWarpTarget(B.Name))
            if(!Impl->Owns(B.Name,T->Component.Get())) return Fail(EWarpPublish::Conflict);
        const auto& A=D.anchors[R];
        const FVector Position=Origin+FVector(A.x,0,A.z)+B.Offset;
        if(Position.ContainsNaN()) return Fail(EWarpPublish::Invalid);
        Transforms.Emplace(B.Rotation,Position);
    }
    // No latent calls/delegates/ticks in this operation. Components are bounded by RoleCount.
    // Reuse anchors within the lease, but never recycle one into a later lease.
    for(int32 I=Impl->Anchors.Num()-1;I>=0;--I) {
        auto& A=Impl->Anchors[I]; bool Keep=false;
        for(const auto& B:Bindings) if(B.Name==A.Name) { Keep=true; break; }
        if(!Keep) {
            if(const auto* T=W->FindWarpTarget(A.Name); T && T->Component.Get()==A.Component.Get())
                W->RemoveWarpTarget(A.Name);
            if(A.Component.IsValid()) { W->GetOwner()->RemoveInstanceComponent(A.Component.Get()); A.Component->DestroyComponent(); }
            Impl->Anchors.RemoveAt(I);
        }
    }
    for(int32 I=0;I<Bindings.Num();++I) {
        const auto& B=Bindings[I];
        auto* A=Impl->Anchors.FindByPredicate([&B](const FImpl::FAnchor& X){return X.Name==B.Name;});
        if(!A) {
            auto* C=NewObject<USceneComponent>(W->GetOwner(),NAME_None,RF_Transient);
            W->GetOwner()->AddInstanceComponent(C);
            C->SetMobility(EComponentMobility::Movable);
            C->RegisterComponent();
            Impl->Anchors.Add({B.Name,TStrongObjectPtr<USceneComponent>(C)});
            A=&Impl->Anchors.Last();
        }
        // Unattached immutable-in-this-tick frame, not the live transform of a moving support.
        A->Component->SetWorldTransform(Transforms[I]);
        W->AddOrUpdateWarpTargetFromComponent(B.Name,A->Component.Get(),NAME_None,true,
            EWarpTargetLocationOffsetDirection::TargetsForwardVector);
    }
    return EWarpPublish::Published;
}
bool FNativeWarpTargets::Release(const FWarpLease& L,uint64 Serial) {
    check(IsInGameThread());
    if(!Impl->Matches(L) || !Serial || Serial<=Impl->Serial) return false;
    Impl->Serial=Serial; Impl->Clear(); Impl->Lease={}; Impl->Warp.Reset(); return true;
}
uint32 FNativeWarpTargets::OwnedAnchorCount() const { return uint32(Impl->Anchors.Num()); }
bool FNativeWarpTargets::ResetOwned(const FWarpLease& L) {
    check(IsInGameThread());
    if(!Impl->Matches(L))return false;
    Impl->Clear();Impl->Lease={};Impl->Warp.Reset();return true;
}
} // namespace pwg::traversal
