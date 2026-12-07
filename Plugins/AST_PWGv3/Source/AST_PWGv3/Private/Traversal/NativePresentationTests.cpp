#include "Traversal/NativeMontagePresentation.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040OwnedPoseTest,"PWGv3.GP040.OwnedPoseLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040OwnedPoseTest::RunTest(const FString&){
    using namespace pwg::traversal;
    TStrongObjectPtr<USkeleton> Skeleton(NewObject<USkeleton>());
    TStrongObjectPtr<USkeletalMesh> MeshAsset(NewObject<USkeletalMesh>());
    MeshAsset->SetSkeleton(Skeleton.Get());
    {
        FReferenceSkeletonModifier Bones(MeshAsset->GetRefSkeleton(),Skeleton.Get());
        Bones.Add(FMeshBoneInfo(TEXT("root"),TEXT("root"),INDEX_NONE),FTransform::Identity);
    }
    if(!TestTrue(TEXT("Synthetic compatible skeleton"),Skeleton->MergeAllBonesToBoneTree(MeshAsset.Get(),false)))return false;
    TStrongObjectPtr<USkeletalMeshComponent> Mesh(NewObject<USkeletalMeshComponent>());
    Mesh->SetSkeletalMesh(MeshAsset.Get(),false);
    TStrongObjectPtr<UAnimInstance> Anim(NewObject<UAnimInstance>(Mesh.Get()));
    Anim->InitializeAnimation();
    if(!TestTrue(TEXT("Native AnimInstance initialized"),Anim->IsInitialized()))return false;
    // Synthetic cooked-length fixture: editor data-model recomputation would
    // replace an empty-track montage length with zero. No package is saved.
    auto* Package=CreatePackage(TEXT("/Temp/GP040OwnedPoseTest"));
    Package->SetPackageFlags(PKG_Cooked);
    TStrongObjectPtr<UAnimMontage> Asset(NewObject<UAnimMontage>(Package,NAME_None,RF_Transient));
    Asset->SetSkeleton(Skeleton.Get());Asset->SetCompositeLength(2.f);
    Asset->SlotAnimTracks.Reset(); // UAnimMontage constructor already adds DefaultSlot
    FSlotAnimationTrack Slot;Slot.SlotName=TEXT("DefaultSlot");Asset->SlotAnimTracks.Add(Slot);
    if(!TestEqual(TEXT("Synthetic montage duration"),Asset->GetPlayLength(),2.f))return false;
    if(!TestTrue(TEXT("Mesh compatibility"),Skeleton->IsCompatibleMesh(MeshAsset.Get())))return false;
    ClipSample Sample;Sample.scope={1,2,3,4};Sample.action=Sample.asset=Sample.assetRevision=Sample.section=1;
    Sample.length=2;Sample.position=.2;Sample.simTick=10;
    FNativeMontagePresentation Consumer;ClipUpdate Update;
    auto Published=Consumer.Publish(Anim.Get(),Asset.Get(),1,Sample,SampleKind::Forward,1.f,Update);
    AddInfo(FString::Printf(TEXT("Initial publication status=%d"),int32(Published)));
    if(!TestTrue(TEXT("Owned instance created"),Published==EClipPublish::Published))return false;
    const int32 FirstId=Consumer.InstanceId();
    auto* Instance=Anim->GetMontageInstanceForID(FirstId);
    if(!TestNotNull(TEXT("Instance registered for evaluation"),Instance))return false;
    bool Ended=false;Instance->OnMontageEnded.BindLambda([&](UAnimMontage*,bool){Ended=true;});
    TestFalse(TEXT("No independent animation clock"),Instance->IsPlaying());
    TestTrue(TEXT("Visual root motion disabled"),Instance->IsRootMotionDisabled());
    Instance->Advance(.5f,nullptr,false);
    TestEqual(TEXT("Advance does not change captured position"),Instance->GetPosition(),.2f);
    Sample.position=.6;Sample.simTick=11;
    TestTrue(TEXT("Forward publication"),Consumer.Publish(Anim.Get(),Asset.Get(),2,Sample,SampleKind::Forward,.5f,Update)==EClipPublish::Published);
    TestTrue(TEXT("Cosmetic range retained as data"),Update.command==ClipCommand::AdvanceCosmeticRange&&Update.from==.2&&Update.to==.6);
    TestEqual(TEXT("Explicit weight is not squared"),Instance->GetWeight(),.5f);
    Instance->UpdateWeight(.5f);
    TestEqual(TEXT("Weight remains snapshot-controlled"),Instance->GetWeight(),.5f);
    Sample.position=.1;Sample.simTick=10;
    TestTrue(TEXT("Correction publication"),Consumer.Publish(Anim.Get(),Asset.Get(),3,Sample,SampleKind::Correction,1.f,Update)==EClipPublish::Published);
    TestTrue(TEXT("Correction produces no event range"),Update.command==ClipCommand::Seek&&Update.from==Update.to);
    TestEqual(TEXT("Correction retains exact instance"),Consumer.InstanceId(),FirstId);
    TestTrue(TEXT("Owned release"),Consumer.Release());
    TestFalse(TEXT("No gameplay montage-end callback"),Ended);
    TestEqual(TEXT("No leaked array entry"),Anim->MontageInstances.Num(),0);
    TestTrue(TEXT("Resurrection creates new generation"),Consumer.Publish(Anim.Get(),Asset.Get(),4,Sample,SampleKind::Correction,1.f,Update)==EClipPublish::Published);
    TestTrue(TEXT("Resurrection uses new instance ID"),Consumer.InstanceId()!=FirstId);
    auto* Foreign=new FAnimMontageInstance();Foreign->Initialize(Asset.Get());Anim->MontageInstances.Add(Foreign);
    const int32 ForeignId=Foreign->GetInstanceID();
    TestTrue(TEXT("Foreign slot conflict"),Consumer.Publish(Anim.Get(),Asset.Get(),5,Sample,SampleKind::Correction,1.f,Update)==EClipPublish::Conflict);
    TestTrue(TEXT("Release own instance beside foreign one"),Consumer.Release());
    TestTrue(TEXT("Foreign instance survives"),Anim->GetMontageInstanceForID(ForeignId)==Foreign);
    Anim->MontageInstances.RemoveSingle(Foreign);delete Foreign;
    TestTrue(TEXT("Recreate after conflict"),Consumer.Publish(Anim.Get(),Asset.Get(),6,Sample,SampleKind::Correction,1.f,Update)==EClipPublish::Published);
    Anim->UninitializeAnimation();
    TestTrue(TEXT("Release after external animation teardown"),Consumer.Release());
    return true;
}
#endif
