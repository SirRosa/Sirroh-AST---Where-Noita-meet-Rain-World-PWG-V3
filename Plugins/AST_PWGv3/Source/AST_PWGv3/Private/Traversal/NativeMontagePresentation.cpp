#include "Traversal/NativeMontagePresentation.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"

namespace pwg::traversal {
struct FNativeMontagePresentation::FImpl {
    TWeakObjectPtr<UAnimInstance> Anim;
    TWeakObjectPtr<UAnimMontage> Asset;
    int32 Id=INDEX_NONE;
    ClipCursor State;
    bool Busy() const {
        const auto* A=Anim.Get();
        const auto* Mesh=A?A->GetSkelMeshComponent():nullptr;
        return Mesh&&Mesh->IsRunningParallelEvaluation();
    }
    FAnimMontageInstance* Instance() const {
        auto* A=Anim.Get();
        auto* I=A&&Id!=INDEX_NONE?A->GetMontageInstanceForID(Id):nullptr;
        return I&&I->Montage==Asset.Get()?I:nullptr;
    }
    void Remove() {
        // This instance never follows/leads another montage, never queues native
        // events, and never enters ActiveMontagesMap. Do not Stop/Terminate by asset:
        // those methods publish gameplay callbacks and may affect a newer action.
        if(auto* I=Instance()) {
            Anim->MontageInstances.RemoveSingle(I);
            delete I;
        }
        Id=INDEX_NONE;Anim.Reset();Asset.Reset();State.hasInstance=false;
    }
};
FNativeMontagePresentation::FNativeMontagePresentation():Impl(MakeUnique<FImpl>()){}
FNativeMontagePresentation::~FNativeMontagePresentation() {
    check(IsInGameThread());
    // Teardown must not leave a paused montage in the mesh. Only finish this
    // mesh's already-running evaluation; normal publication never blocks it.
    if(auto* A=Impl->Anim.Get()) if(auto* M=A->GetSkelMeshComponent())
        M->HandleExistingParallelEvaluationTask(true,false);
    Impl->Remove();
}
const ClipCursor& FNativeMontagePresentation::Cursor() const{return Impl->State;}
int32 FNativeMontagePresentation::InstanceId() const{return Impl->Id;}
bool FNativeMontagePresentation::IsBusy() const{return Impl->Busy();}
bool FNativeMontagePresentation::Release(){
    if(!IsInGameThread()||Impl->Busy())return false;
    Impl->Remove();return true;
}
EClipPublish FNativeMontagePresentation::Publish(UAnimInstance* Anim,UAnimMontage* Asset,
    uint64 Serial,const ClipSample& Sample,SampleKind Kind,float Weight,ClipUpdate& Applied){
    Applied={};
    if(!IsInGameThread()||!FMath::IsFinite(Weight)||Weight<0||Weight>1)return EClipPublish::Invalid;
    auto Update=projectClip(Impl->State,Serial,Sample,Kind);
    if(Update.command==ClipCommand::Ignored)return EClipPublish::Stale;
    if(Update.command==ClipCommand::Invalid)return EClipPublish::Invalid;
    if(Impl->Busy())return EClipPublish::Busy;
    if(Update.command==ClipCommand::StopOwned){
        Impl->Remove();Impl->State=Update.next;Applied=Update;return EClipPublish::Published;
    }
    if(!IsValid(Anim)||!IsValid(Asset)||!Anim->IsInitialized()||!Asset->GetSkeleton()||
       Asset->SlotAnimTracks.IsEmpty()||Weight<=ZERO_ANIMWEIGHT_THRESH||
       !FMath::IsNearlyEqual(double(Asset->GetPlayLength()),Sample.length,1.e-5))return EClipPublish::Invalid;
    auto* Mesh=Anim->GetSkelMeshComponent();
    if(!Mesh||Mesh->IsRunningParallelEvaluation())return EClipPublish::Busy;
    if(Update.command==ClipCommand::CreateAndSeek){
        if(!Mesh->GetSkeletalMeshAsset()||!Asset->GetSkeleton()->IsCompatibleMesh(Mesh->GetSkeletalMeshAsset()))
            return EClipPublish::Invalid;
        TSet<FName> Names;
        for(const auto& Track:Asset->SlotAnimTracks){
            if(Track.SlotName.IsNone()||Names.Contains(Track.SlotName)||
               Asset->GetSkeleton()->GetSlotGroupName(Track.SlotName)!=Asset->GetGroupName())return EClipPublish::Invalid;
            Names.Add(Track.SlotName);
        }
    }
    // Different animation owners require an explicit release/correction.
    if(Impl->State.hasInstance&&Impl->Anim.Get()!=Anim)return EClipPublish::Conflict;
    auto* Current=Impl->Instance();
    if(Impl->State.hasInstance&&!Current)return EClipPublish::InstanceLost;
    if(Update.command!=ClipCommand::CreateAndSeek&&Impl->Asset.Get()!=Asset)return EClipPublish::Invalid;
    // Refuse to interrupt any foreign instance in the same slot group, including
    // a paused one. A montage asset is not an ownership token.
    for(const auto* I:Anim->MontageInstances)
        if(I&&I!=Current&&I->Montage&&I->Montage->GetGroupName()==Asset->GetGroupName())
            return EClipPublish::Conflict;
    if(Update.command==ClipCommand::CreateAndSeek){
        Impl->Remove();
        // Default constructor has no event owner. UAnimInstance still owns the
        // array entry and retains its asset through AddReferencedObjects.
        Current=new FAnimMontageInstance();
        Current->Initialize(Asset);
        Current->bEnableAutoBlendOut=false;
        Current->PushDisableRootMotion();
        Current->SetPlaying(false);
        Anim->MontageInstances.Add(Current);
        Impl->Anim=Anim;Impl->Asset=Asset;Impl->Id=Current->GetInstanceID();
    }
    Current->SetPlaying(false); // rate=0 alone still permits state notify handling
    Current->SetPlayRate(0.f);
    Current->SetPosition(float(Sample.position));
    Current->DeltaTimeRecord.Set(float(Sample.position),0.f);
    Current->SetDesiredWeight(Weight);
    Current->SetWeight(1.f); // alpha of the blend TO Weight; not Weight squared
    Impl->State=Update.next;Applied=Update;
    return EClipPublish::Published;
}
}
