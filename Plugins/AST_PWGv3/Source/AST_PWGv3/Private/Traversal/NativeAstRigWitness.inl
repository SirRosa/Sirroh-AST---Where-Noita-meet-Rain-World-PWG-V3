// Opt-in observation of the original evaluated rig, not a second IK writer.
// Included inside NativeAstBlueprintBridge.cpp's anonymous namespace.
// The exact UE 5.8 reflected schema avoids a new ControlRig module dependency.
constexpr TCHAR OriginalRigClass[]=TEXT("/AST_ParkourSystem/Character/Animation/Rigs/CR_ParkourIK.CR_ParkourIK_C");
constexpr TCHAR OriginalRigNode[]=TEXT("/Script/ControlRig.AnimNode_ControlRig");
constexpr TCHAR RigHierarchyClass[]=TEXT("/Script/ControlRig.RigHierarchy");
constexpr TCHAR RigElementKeyType[]=TEXT("/Script/ControlRig.RigElementKey");
const FStructProperty* OriginalRigNodeField(const UClass* Class){
    const FStructProperty* Found=nullptr;
    for(TFieldIterator<FStructProperty> It(Class);It;++It){
        const auto* P=*It;
        if(!P->Struct||P->Struct->GetPathName()!=OriginalRigNode)continue;
        if(Found||P->ArrayDim!=1)return nullptr;
        Found=P;
    }
    return Found;
}
const UFunction* NativeGetter(const UClass* Class,const TCHAR* Name,int32 NumParms){
    const auto* F=Class?Class->FindFunctionByName(Name):nullptr;
    return F&&F->NumParms==NumParms&&F->HasAnyFunctionFlags(FUNC_Native)&&
        !F->HasAnyFunctionFlags(FUNC_Net)?F:nullptr;
}
struct FRigWitnessSchema {
    const UFunction* Index=nullptr;
    const UFunction* Transform=nullptr;
    const FStructProperty* Key=nullptr;
    const FNameProperty* KeyName=nullptr;
    const FProperty* KeyKind=nullptr;
    const FIntProperty* IndexOut=nullptr;
    const FIntProperty* TransformIndex=nullptr;
    const FBoolProperty* Initial=nullptr;
    const FStructProperty* TransformOut=nullptr;
    bool Read(const UClass* Class){
        if(!Class||Class->GetPathName()!=RigHierarchyClass)return false;
        Index=NativeGetter(Class,TEXT("GetIndex_ForBlueprint"),2);
        Transform=NativeGetter(Class,TEXT("GetGlobalTransformByIndex"),3);
        if(!Index||!Transform)return false;
        Key=FindFProperty<FStructProperty>(Index,TEXT("InKey"));
        IndexOut=CastField<FIntProperty>(Index->GetReturnProperty());
        TransformIndex=FindFProperty<FIntProperty>(Transform,TEXT("InElementIndex"));
        Initial=FindFProperty<FBoolProperty>(Transform,TEXT("bInitial"));
        TransformOut=CastField<FStructProperty>(Transform->GetReturnProperty());
        if(!Key||!Key->Struct||Key->Struct->GetPathName()!=RigElementKeyType||!IndexOut||
           !TransformIndex||!Initial||!TransformOut||TransformOut->Struct!=TBaseStructure<FTransform>::Get())return false;
        KeyName=FindFProperty<FNameProperty>(Key->Struct,TEXT("Name"));
        KeyKind=FindFProperty<FProperty>(Key->Struct,TEXT("Type"));
        return KeyName&&EnumNamed(const_cast<FProperty*>(KeyKind),TEXT("Control"))==4&&
            EnumNamed(const_cast<FProperty*>(KeyKind),TEXT("Bone"))==1;
    }
    bool Get(UObject& Hierarchy,FName Name,uint8 Kind,FTransform& Out)const{
        FStructOnScope IndexArgs(Index);
        void* Data=Key->ContainerPtrToValuePtr<void>(IndexArgs.GetStructMemory());
        KeyName->SetPropertyValue_InContainer(Data,Name);
        if(const auto* E=CastField<FEnumProperty>(KeyKind))
            E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Data),uint64(Kind));
        else if(const auto* B=CastField<FByteProperty>(KeyKind))B->SetPropertyValue_InContainer(Data,Kind);
        else return false;
        Hierarchy.ProcessEvent(const_cast<UFunction*>(Index),IndexArgs.GetStructMemory());
        const int32 Id=IndexOut->GetPropertyValue_InContainer(IndexArgs.GetStructMemory());
        if(Id<0)return false; // absent element never becomes identity evidence
        FStructOnScope TransformArgs(Transform);
        TransformIndex->SetPropertyValue_InContainer(TransformArgs.GetStructMemory(),Id);
        Initial->SetPropertyValue_InContainer(TransformArgs.GetStructMemory(),false);
        Hierarchy.ProcessEvent(const_cast<UFunction*>(Transform),TransformArgs.GetStructMemory());
        Out=*TransformOut->ContainerPtrToValuePtr<FTransform>(TransformArgs.GetStructMemory());
        return !Out.ContainsNaN()&&Out.GetRotation().IsNormalized();
    }
};
bool ReadRigScalar(const UStruct* Type,const void* Container,const TCHAR* Name,double& Value){
    const auto* P=FindFProperty<FNumericProperty>(Type,Name);
    if(!P||!P->IsFloatingPoint())return false;
    Value=P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Container));
    return FMath::IsFinite(Value);
}
bool ReadRigVector(const UObject& Rig,const TCHAR* Name,FVector& Value){
    const auto* P=FindFProperty<FStructProperty>(Rig.GetClass(),Name);
    if(!P||P->Struct!=TBaseStructure<FVector>::Get())return false;
    Value=*P->ContainerPtrToValuePtr<FVector>(&Rig);return !Value.ContainsNaN();
}
bool ObserveOriginalRig(UAnimInstance& Anim,const FPWGv3AstVisual& Visual){
    const auto* Mesh=Anim.GetSkelMeshComponent();
    if(!IsInGameThread()||!Mesh||Mesh->IsRunningParallelEvaluation()||!Anim.IsInitialized()||
       !Mesh->GetLinkedAnimInstances().Contains(&Anim)||!Visual.bAttached||Visual.IKWeight!=1.f)return false;
    const auto* Node=OriginalRigNodeField(Anim.GetClass());
    if(!Node)return false;
    const auto* Object=FindFProperty<FObjectPropertyBase>(Node->Struct,TEXT("ControlRig"));
    const void* NodeData=Node->ContainerPtrToValuePtr<void>(&Anim);
    auto* Rig=Object?Object->GetObjectPropertyValue_InContainer(NodeData):nullptr;
    if(!IsValid(Rig)||Rig->GetClass()->GetPathName()!=OriginalRigClass)return false;
    // Exact world transform consumed by the original rig must match the
    // unchanged accepted anchor before comparing previous evaluated pose.
    const auto* Root=FindFProperty<FStructProperty>(Rig->GetClass(),TEXT("Climb Point Transform"));
    if(!Root||Root->Struct!=TBaseStructure<FTransform>::Get()||
       !Root->ContainerPtrToValuePtr<FTransform>(Rig)->Equals(Visual.ClimbPoint,.01))return false;
    const auto* Get=NativeGetter(Rig->GetClass(),TEXT("GetHierarchy"),1);
    const auto* Ret=Get?CastField<FObjectPropertyBase>(Get->GetReturnProperty()):nullptr;
    if(!Ret||!Ret->PropertyClass||Ret->PropertyClass->GetPathName()!=RigHierarchyClass)return false;
    FStructOnScope Args(Get);Rig->ProcessEvent(const_cast<UFunction*>(Get),Args.GetStructMemory());
    auto* Hierarchy=Ret->GetObjectPropertyValue_InContainer(Args.GetStructMemory());
    FRigWitnessSchema Schema;
    if(!IsValid(Hierarchy)||!Schema.Read(Hierarchy->GetClass()))return false;
    double NodeAlpha=-1.;
    const bool bAlpha=ReadRigScalar(Node->Struct,NodeData,TEXT("Alpha"),NodeAlpha);
    const auto MeshWorld=Mesh->GetComponentTransform();
    struct FLimb {const TCHAR* Bone;const TCHAR* Control;const TCHAR* Target;const TCHAR* Curve;};
    const FLimb Limbs[]{
        {TEXT("hand_l"),TEXT("hand_l_ctrl"),TEXT("Left Hand Target Point"),TEXT("LeftHandCurve")},
        {TEXT("hand_r"),TEXT("hand_r_ctrl"),TEXT("Right Hand Target Point"),TEXT("RightHandCurve")},
        {TEXT("foot_l"),TEXT("foot_l_ctrl"),TEXT("Left Foot Target Point"),TEXT("LeftFootCurve")},
        {TEXT("foot_r"),TEXT("foot_r_ctrl"),TEXT("Right Foot Target Point"),TEXT("RightFootCurve")}
    };
    bool bHandsComplete=true;
    for(const auto& Limb:Limbs){
        FTransform Control,Bone;
        if(Mesh->GetBoneIndex(Limb.Bone)==INDEX_NONE||
           !Schema.Get(*Hierarchy,Limb.Control,4,Control)||!Schema.Get(*Hierarchy,Limb.Bone,1,Bone)){
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_LIMB_UNAVAILABLE pawn=%s frame=%llu limb=%s"),
                *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,Limb.Bone);
            if(FString(Limb.Bone).StartsWith(TEXT("hand_")))bHandsComplete=false;
            continue;
        }
        FVector Target=FVector::ZeroVector;double Curve=-1.;
        const bool bTarget=ReadRigVector(*Rig,Limb.Target,Target);
        const bool bCurve=ReadRigScalar(Rig->GetClass(),Rig,Limb.Curve,Curve);
        const auto MeshBone=Mesh->GetSocketTransform(Limb.Bone,RTS_Component);
        const auto ControlWorld=MeshWorld.TransformPosition(Control.GetLocation());
        const auto BoneWorld=MeshWorld.TransformPosition(Bone.GetLocation());
        const auto TargetWorld=bTarget?MeshWorld.TransformPosition(Target):FVector::ZeroVector;
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_CONTACT pawn=%s frame=%llu limb=%s anchor=%s alpha_valid=%d alpha=%.6f curve_valid=%d curve=%.6f target_valid=%d target_cs=%s target_world=%s control_cs=%s control_world=%s rig_bone_world=%s mesh_bone_cs=%s target_control_cm=%.6f solve_cm=%.6f output_cm=%.6f solve_deg=%.6f output_deg=%.6f"),
            *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,Limb.Bone,*Visual.ClimbPoint.GetLocation().ToString(),
            int32(bAlpha),NodeAlpha,int32(bCurve),Curve,int32(bTarget),*Target.ToString(),*TargetWorld.ToString(),*Control.GetLocation().ToString(),
            *ControlWorld.ToString(),*BoneWorld.ToString(),*MeshBone.GetLocation().ToString(),
            bTarget?FVector::Dist(Target,Control.GetLocation()):-1.,
            FVector::Dist(Control.GetLocation(),Bone.GetLocation()),FVector::Dist(Bone.GetLocation(),MeshBone.GetLocation()),
            FMath::RadiansToDegrees(Control.GetRotation().AngularDistance(Bone.GetRotation())),
            FMath::RadiansToDegrees(Bone.GetRotation().AngularDistance(MeshBone.GetRotation())));
    }
    return bHandsComplete;
}
